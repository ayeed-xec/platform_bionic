/*
 * Copyright (c) 2026 Ayeed Shaikh <Ayeed.AI10@race.reva.edu.in>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY THE AUTHOR AND CONTRIBUTORS ``AS IS'' AND
 * ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
 * ARE DISCLAIMED.  IN NO EVENT SHALL THE AUTHOR OR CONTRIBUTORS BE LIABLE
 * FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
 * DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS
 * OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION)
 * HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT
 * LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY
 * OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF
 * SUCH DAMAGE.
 */

/*
 * The xattr calls of bionic-freebsd on FreeBSD extattr(2).  Each get, set
 * and list is one extattr_*_at(2) call, which has the Linux size rules
 * (ERANGE for a short buffer) and the XATTR_CREATE and XATTR_REPLACE
 * checks.  A Linux name has a name space prefix:
 *
 * "user.N"	the user name space, attribute N
 * "security.N", "trusted.N", "system.N"
 *		the system name space, attribute with the full name, so that
 *		"security.N" and "trusted.N" stay two attributes
 *
 * Another prefix fails with ENOTSUP, as on Linux.  FreeBSD has no ENOATTR in
 * the Android errno numbers; the system call stubs give ENODATA for it.
 *
 * extattr_list_at(2) gives "system.<name>" for a name of the system name
 * space; the list calls remove "system." from a name that then has one of
 * the three prefixes.  They leave out the other system names, for example
 * the "posix1e.acl_access" of an ACL, because no Linux name reaches them.
 * The size query counts the text that is not in the list.
 */

#include <sys/types.h>
#include <sys/xattr.h>

#include <errno.h>
#include <fcntl.h>
#include <string.h>

/* FreeBSD <sys/extattr.h>. */
#define	EXTATTR_NAMESPACE_USER		1
#define	EXTATTR_NAMESPACE_SYSTEM	2
#define	EXTATTR_CREATE			0x0001
#define	EXTATTR_REPLACE			0x0002

ssize_t	__extattr_get_at(int, const char *, int, int, const char *, void *,
	    size_t);
ssize_t	__extattr_set_at(int, const char *, int, int, const char *,
	    const void *, size_t, int);
ssize_t	__extattr_list_at(int, const char *, int, void *, size_t);
int	__extattr_delete_fd(int, int, const char *);
int	__extattr_delete_file(const char *, int, const char *);
int	__extattr_delete_link(const char *, int, const char *);

static int
xattr_system_name(const char *name)
{
	return (strncmp(name, "security.", 9) == 0 ||
	    strncmp(name, "trusted.", 8) == 0 ||
	    strncmp(name, "system.", 7) == 0);
}

/*
 * Split a Linux attribute name into a name space and a FreeBSD name.
 */
static int
xattr_name(const char *name, int *ns, const char **attr)
{
	static const char user[] = "user.";

	if (strncmp(name, user, sizeof(user) - 1) == 0) {
		*ns = EXTATTR_NAMESPACE_USER;
		*attr = name + sizeof(user) - 1;
		return (0);
	}
	if (xattr_system_name(name)) {
		*ns = EXTATTR_NAMESPACE_SYSTEM;
		*attr = name;
		return (0);
	}
	errno = ENOTSUP;
	return (-1);
}

static ssize_t
xattr_get(int fd, const char *path, int flag, const char *name, void *value,
    size_t size)
{
	const char *attr;
	int ns;

	if (xattr_name(name, &ns, &attr) != 0)
		return (-1);
	return (__extattr_get_at(fd, path, flag, ns, attr, value, size));
}

static int
xattr_set(int fd, const char *path, int flag, const char *name,
    const void *value, size_t size, int flags)
{
	const char *attr;
	int ns, options;

	if ((flags & ~(XATTR_CREATE | XATTR_REPLACE)) != 0) {
		errno = EINVAL;
		return (-1);
	}
	if (xattr_name(name, &ns, &attr) != 0)
		return (-1);
	options = ((flags & XATTR_CREATE) != 0 ? EXTATTR_CREATE : 0) |
	    ((flags & XATTR_REPLACE) != 0 ? EXTATTR_REPLACE : 0);
	return (__extattr_set_at(fd, path, flag, ns, attr, value, size,
	    options) == -1 ? -1 : 0);
}

/*
 * Remove "system." in place from each name that has a Linux system prefix
 * after it, and remove the other system names.
 */
static ssize_t
xattr_list(int fd, const char *path, int flag, char *list, size_t size)
{
	static const char sys[] = "system.";
	char *end, *in, *name, *out;
	ssize_t len;
	size_t n;

	len = __extattr_list_at(fd, path, flag, list, size);
	if (len <= 0 || size == 0)
		return (len);
	end = list + len;
	out = list;
	for (in = list; in < end; in += n) {
		n = strnlen(in, end - in) + 1;
		name = in;
		if (strncmp(in, sys, sizeof(sys) - 1) == 0) {
			name += sizeof(sys) - 1;
			if (!xattr_system_name(name))
				continue;
		}
		memmove(out, name, in + n - name);
		out += in + n - name;
	}
	return (out - list);
}

ssize_t
getxattr(const char *path, const char *name, void *value, size_t size)
{
	return (xattr_get(AT_FDCWD, path, 0, name, value, size));
}

ssize_t
lgetxattr(const char *path, const char *name, void *value, size_t size)
{
	return (xattr_get(AT_FDCWD, path, AT_SYMLINK_NOFOLLOW, name, value,
	    size));
}

ssize_t
fgetxattr(int fd, const char *name, void *value, size_t size)
{
	if (fd < 0) {
		errno = EBADF;
		return (-1);
	}
	return (xattr_get(fd, "", AT_EMPTY_PATH, name, value, size));
}

int
setxattr(const char *path, const char *name, const void *value, size_t size,
    int flags)
{
	return (xattr_set(AT_FDCWD, path, 0, name, value, size, flags));
}

int
lsetxattr(const char *path, const char *name, const void *value, size_t size,
    int flags)
{
	return (xattr_set(AT_FDCWD, path, AT_SYMLINK_NOFOLLOW, name, value,
	    size, flags));
}

int
fsetxattr(int fd, const char *name, const void *value, size_t size,
    int flags)
{
	if (fd < 0) {
		errno = EBADF;
		return (-1);
	}
	return (xattr_set(fd, "", AT_EMPTY_PATH, name, value, size, flags));
}

int
removexattr(const char *path, const char *name)
{
	const char *attr;
	int ns;

	if (xattr_name(name, &ns, &attr) != 0)
		return (-1);
	return (__extattr_delete_file(path, ns, attr));
}

int
lremovexattr(const char *path, const char *name)
{
	const char *attr;
	int ns;

	if (xattr_name(name, &ns, &attr) != 0)
		return (-1);
	return (__extattr_delete_link(path, ns, attr));
}

int
fremovexattr(int fd, const char *name)
{
	const char *attr;
	int ns;

	if (xattr_name(name, &ns, &attr) != 0)
		return (-1);
	return (__extattr_delete_fd(fd, ns, attr));
}

ssize_t
listxattr(const char *path, char *list, size_t size)
{
	return (xattr_list(AT_FDCWD, path, 0, list, size));
}

ssize_t
llistxattr(const char *path, char *list, size_t size)
{
	return (xattr_list(AT_FDCWD, path, AT_SYMLINK_NOFOLLOW, list, size));
}

ssize_t
flistxattr(int fd, char *list, size_t size)
{
	if (fd < 0) {
		errno = EBADF;
		return (-1);
	}
	return (xattr_list(fd, "", AT_EMPTY_PATH, list, size));
}
