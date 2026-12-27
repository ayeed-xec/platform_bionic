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
 * capget(2), capset(2) and the capability options of prctl(2) for
 * bionic-freebsd.  With mac_privsets(4), each call is one mac_syscall(2)
 * call with the sets in another format.  FreeBSD keeps one set of
 * credentials for a process, so a change is for all its threads, and not
 * for the calling thread only as on Linux.
 *
 * Without the module, FreeBSD has no capability sets: a process with
 * effective uid 0 has all the privileges, and another process has none.
 * capget() then gives that state, capset() accepts only the requests that
 * keep it, and a pid other than the caller gives EPERM.
 */

#include <sys/types.h>
#include <sys/capability.h>
#include <sys/prctl.h>

#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>

/* <security/mac_privsets/mac_privsets.h> of the freebsd-src fork. */
#define	PRIVSETS_CAP_LAST		40
#define	PRIVSETS_CAP_ALL		((1ULL << (PRIVSETS_CAP_LAST + 1)) - 1)
#define	PRIVSETS_GET			1
#define	PRIVSETS_SET			2
#define	PRIVSETS_BOUND_DROP		3
#define	PRIVSETS_AMBIENT		4
#define	PRIVSETS_SECUREBITS		5
#define	PRIVSETS_SECBIT_KEEP_CAPS	0x10
#define	PRIVSETS_SECBIT_ALL		0xff

struct privsets {
	uint64_t	ps_effective;
	uint64_t	ps_permitted;
	uint64_t	ps_inheritable;
	uint64_t	ps_bounding;
	uint64_t	ps_ambient;
	uint32_t	ps_securebits;
	uint32_t	ps_spare;
};

struct privsets_args {
	pid_t		pa_pid;
	int		pa_cap;
	struct privsets	pa_sets;
};

int	__freebsd_prctl_cap(int, unsigned long, unsigned long);
int	__mac_syscall(const char *, int, void *);

/* A pid is the process or, as on Linux, the calling thread. */
static bool
is_self(pid_t pid)
{
	return (pid == 0 || pid == getpid() || pid == gettid());
}

/* One call of the policy; ENOSYS when the module is not loaded. */
static int
privsets_call(int call, struct privsets_args *pa)
{
	return (__mac_syscall("mac_privsets", call, pa));
}

static int
cap_words(cap_user_header_t hdr)
{
	switch (hdr->version) {
	case _LINUX_CAPABILITY_VERSION_1:
		return (_LINUX_CAPABILITY_U32S_1);
	case _LINUX_CAPABILITY_VERSION_2:
	case _LINUX_CAPABILITY_VERSION_3:
		return (_LINUX_CAPABILITY_U32S_3);
	}
	/* The caller learns the version that this libc prefers. */
	hdr->version = _LINUX_CAPABILITY_VERSION_3;
	return (0);
}

static int
cap_check(cap_user_header_t hdr, int *nwords)
{
	if (hdr == NULL) {
		errno = EFAULT;
		return (-1);
	}
	*nwords = cap_words(hdr);
	if (*nwords == 0) {
		errno = EINVAL;
		return (-1);
	}
	return (0);
}

/* Word i of a 64-bit set. */
static uint32_t
cap_word(uint64_t set, int i)
{
	return ((uint32_t)(set >> (32 * i)));
}

/* The sets of uid 0 or of another uid, for a system without the module. */
static void
cap_uid_rule(uid_t euid, struct privsets *ps)
{
	memset(ps, 0, sizeof(*ps));
	if (euid == 0) {
		ps->ps_effective = PRIVSETS_CAP_ALL;
		ps->ps_permitted = PRIVSETS_CAP_ALL;
	}
}

int
capget(cap_user_header_t hdr, cap_user_data_t data)
{
	struct privsets_args pa;
	int i, n;

	if (cap_check(hdr, &n) != 0)
		return (-1);
	if (data == NULL)
		return (0);
	memset(&pa, 0, sizeof(pa));
	pa.pa_pid = is_self(hdr->pid) ? 0 : hdr->pid;
	if (privsets_call(PRIVSETS_GET, &pa) != 0) {
		if (errno != ENOSYS)
			return (-1);
		if (!is_self(hdr->pid)) {
			errno = EPERM;
			return (-1);
		}
		cap_uid_rule(geteuid(), &pa.pa_sets);
	}
	for (i = 0; i < n; i++) {
		data[i].effective = cap_word(pa.pa_sets.ps_effective, i);
		data[i].permitted = cap_word(pa.pa_sets.ps_permitted, i);
		data[i].inheritable = cap_word(pa.pa_sets.ps_inheritable, i);
	}
	return (0);
}

int
capset(cap_user_header_t hdr, const cap_user_data_t data)
{
	struct privsets_args pa;
	struct privsets now;
	uint64_t mask;
	int i, n;

	if (cap_check(hdr, &n) != 0)
		return (-1);
	if (data == NULL) {
		errno = EFAULT;
		return (-1);
	}
	if (!is_self(hdr->pid)) {
		errno = EPERM;
		return (-1);
	}
	memset(&pa, 0, sizeof(pa));
	for (i = 0; i < n; i++) {
		pa.pa_sets.ps_effective |= (uint64_t)data[i].effective <<
		    (32 * i);
		pa.pa_sets.ps_permitted |= (uint64_t)data[i].permitted <<
		    (32 * i);
		pa.pa_sets.ps_inheritable |= (uint64_t)data[i].inheritable <<
		    (32 * i);
	}
	if (privsets_call(PRIVSETS_SET, &pa) == 0)
		return (0);
	if (errno != ENOSYS)
		return (-1);
	/* The words that the version has. */
	mask = n == 1 ? UINT32_MAX : UINT64_MAX;
	cap_uid_rule(geteuid(), &now);
	if (pa.pa_sets.ps_effective != (now.ps_effective & mask) ||
	    pa.pa_sets.ps_permitted != (now.ps_permitted & mask) ||
	    pa.pa_sets.ps_inheritable != 0) {
		errno = EPERM;
		return (-1);
	}
	return (0);
}

/*
 * The capability options on mac_privsets(4).  Without the module they fail
 * with EINVAL, as before.
 */
static int
caps_call(int call, struct privsets_args *pa)
{
	if (privsets_call(call, pa) == 0)
		return (0);
	if (errno == ENOSYS)
		errno = EINVAL;
	return (-1);
}

static int
caps_get(struct privsets_args *pa)
{
	memset(pa, 0, sizeof(*pa));
	return (caps_call(PRIVSETS_GET, pa));
}

static int
capbset(int op, unsigned long cap)
{
	struct privsets_args pa;

	if (cap > PRIVSETS_CAP_LAST) {
		errno = EINVAL;
		return (-1);
	}
	if (op == PR_CAPBSET_READ) {
		if (caps_get(&pa) != 0)
			return (-1);
		return ((pa.pa_sets.ps_bounding >> cap) & 1);
	}
	memset(&pa, 0, sizeof(pa));
	pa.pa_cap = cap;
	return (caps_call(PRIVSETS_BOUND_DROP, &pa));
}

/* A change of the ambient set reads the set first: two calls. */
static int
cap_ambient(unsigned long op, unsigned long cap)
{
	struct privsets_args pa;
	uint64_t bit;

	if (cap > (op == PR_CAP_AMBIENT_CLEAR_ALL ? 0 : PRIVSETS_CAP_LAST)) {
		errno = EINVAL;
		return (-1);
	}
	if (caps_get(&pa) != 0)
		return (-1);
	bit = op == PR_CAP_AMBIENT_CLEAR_ALL ? 0 : 1ULL << cap;
	switch (op) {
	case PR_CAP_AMBIENT_IS_SET:
		return ((pa.pa_sets.ps_ambient & bit) != 0);
	case PR_CAP_AMBIENT_RAISE:
		pa.pa_sets.ps_ambient |= bit;
		break;
	case PR_CAP_AMBIENT_LOWER:
		pa.pa_sets.ps_ambient &= ~bit;
		break;
	case PR_CAP_AMBIENT_CLEAR_ALL:
		pa.pa_sets.ps_ambient = 0;
		break;
	default:
		errno = EINVAL;
		return (-1);
	}
	return (caps_call(PRIVSETS_AMBIENT, &pa));
}

static int
securebits(int op, unsigned long arg)
{
	struct privsets_args pa;

	if (caps_get(&pa) != 0)
		return (-1);
	switch (op) {
	case PR_GET_SECUREBITS:
		return (pa.pa_sets.ps_securebits);
	case PR_GET_KEEPCAPS:
		return ((pa.pa_sets.ps_securebits &
		    PRIVSETS_SECBIT_KEEP_CAPS) != 0);
	case PR_SET_KEEPCAPS:
		if (arg > 1) {
			errno = EINVAL;
			return (-1);
		}
		if (arg != 0)
			pa.pa_sets.ps_securebits |= PRIVSETS_SECBIT_KEEP_CAPS;
		else
			pa.pa_sets.ps_securebits &= ~PRIVSETS_SECBIT_KEEP_CAPS;
		break;
	default:
		if (arg > PRIVSETS_SECBIT_ALL) {
			errno = EINVAL;
			return (-1);
		}
		pa.pa_sets.ps_securebits = arg;
		break;
	}
	return (caps_call(PRIVSETS_SECUREBITS, &pa));
}

/* The capability options of prctl(2), for prctl.c. */
int
__freebsd_prctl_cap(int op, unsigned long arg, unsigned long arg3)
{
	switch (op) {
	case PR_CAPBSET_READ:
	case PR_CAPBSET_DROP:
		return (capbset(op, arg));
	case PR_CAP_AMBIENT:
		return (cap_ambient(arg, arg3));
	default:
		return (securebits(op, arg));
	}
}
