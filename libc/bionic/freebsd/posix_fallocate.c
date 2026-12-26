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
 * posix_fadvise(2) and posix_fallocate(2) for bionic-freebsd.  The FreeBSD
 * system calls return the error number as their value, as POSIX says, so
 * the stubs do not see it.  Map it to the Android number.  bionic's
 * functions on Linux leave errno as it was, so these do too.
 */

#include <errno.h>
#include <fcntl.h>

#include "stubs.h"

static int	map_error(int);

int
posix_fadvise(int fd, off_t offset, off_t len, int advice)
{
	return (map_error(__posix_fadvise(fd, offset, len, advice)));
}
__strong_alias(posix_fadvise64, posix_fadvise);

int
posix_fallocate(int fd, off_t offset, off_t len)
{
	return (map_error(__posix_fallocate(fd, offset, len)));
}
__strong_alias(posix_fallocate64, posix_fallocate);

static int
map_error(int error)
{
	int saved_errno;

	if (error > 0) {
		saved_errno = errno;
		__set_errno_from_freebsd(error);
		error = errno;
		errno = saved_errno;
	}
	return (error);
}
