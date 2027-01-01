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
 * FreeBSD has no splice(2); this is the Linux call on top of pread(2),
 * read(2), pwrite(2) and write(2).  One side is expected to be a pipe, so
 * the pipe takes part in the ordinary copy instead of the page cache
 * moving references between the file and the pipe.
 */

#define _GNU_SOURCE

#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <sys/types.h>
#include <unistd.h>

ssize_t
splice(int fd_in, off64_t *off_in, int fd_out, off64_t *off_out, size_t len,
    unsigned int flags)
{
	char buf[1024];
	size_t total, done, want;
	ssize_t n, w;

	(void)flags;
	if (len > (size_t)SSIZE_MAX)
		len = (size_t)SSIZE_MAX;
	for (total = 0; total < len;) {
		want = len - total;
		if (want > sizeof(buf))
			want = sizeof(buf);
		if (off_in != NULL)
			n = pread64(fd_in, buf, want, *off_in);
		else
			n = read(fd_in, buf, want);
		if (n < 0) {
			if (errno == EINTR)
				continue;
			return (total > 0 ? (ssize_t)total : -1);
		}
		if (n == 0)
			break;
		if (off_in != NULL)
			*off_in += n;
		for (done = 0; done < (size_t)n;) {
			if (off_out != NULL)
				w = pwrite64(fd_out, buf + done,
				    (size_t)n - done, *off_out);
			else
				w = write(fd_out, buf + done,
				    (size_t)n - done);
			if (w < 0) {
				if (errno == EINTR)
					continue;
				return (total + done > 0 ?
				    (ssize_t)(total + done) : -1);
			}
			if (w == 0)
				break;
			done += (size_t)w;
			if (off_out != NULL)
				*off_out += w;
		}
		total += done;
		if (done < (size_t)n)
			break;
	}
	return ((ssize_t)total);
}
