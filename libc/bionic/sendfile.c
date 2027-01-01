/*
 * Copyright (C) 2026 The Android Open Source Project
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 *  * Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 *  * Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in
 *    the documentation and/or other materials provided with the
 *    distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
 * "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
 * LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS
 * FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE
 * COPYRIGHT OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT,
 * INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING,
 * BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS
 * OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED
 * AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY,
 * OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF
 * THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH
 * DAMAGE.
 */

#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <sys/cdefs.h>
#include <sys/sendfile.h>
#include <sys/types.h>
#include <unistd.h>

// FreeBSD sendfile(2) in its native argument order and semantics:
// sendfile(int fd, int s, off_t offset, size_t nbytes, struct sf_hdtr* hdtr,
//          off_t* sbytes, int flags).
extern int __sendfile_freebsd(int, int, off_t, size_t, void*, off_t*, int);

ssize_t sendfile64(int out_fd, int in_fd, off64_t* offset, size_t count) {
  off_t off;
  bool restore_offset = false;
  if (offset != NULL) {
    off = (off_t)*offset;
  } else {
    off = lseek(in_fd, 0, SEEK_CUR);
    if (off == (off_t)-1) return -1;
    restore_offset = true;
  }

  size_t done = 0;
  while (done < count) {
    off_t sbytes = 0;
    int rc = __sendfile_freebsd(in_fd, out_fd, off + (off_t)done,
                                count - done, NULL, &sbytes, 0);
    if (sbytes > 0) done += (size_t)sbytes;
    if (rc == 0) {
      if (sbytes == 0) break;
    } else if (errno == EINTR) {
      continue;
    } else {
      if (done == 0) return -1;
      break;
    }
  }

  if (offset != NULL) {
    *offset += (off64_t)done;
  } else if (restore_offset) {
    lseek(in_fd, off + (off_t)done, SEEK_SET);
  }
  return (ssize_t)done;
}

ssize_t sendfile(int out_fd, int in_fd, off_t* offset, size_t count) {
#if defined(__LP64__)
  (void)sizeof(off64_t);
  return sendfile64(out_fd, in_fd, (off64_t*)offset, count);
#else
  off64_t off = offset != NULL ? (off64_t)*offset : 0;
  ssize_t result = sendfile64(out_fd, in_fd, offset != NULL ? &off : NULL, count);
  if (result >= 0 && offset != NULL) *offset = (off_t)off;
  return result;
#endif
}
