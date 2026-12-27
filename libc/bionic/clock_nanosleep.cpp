/*
 * Copyright (C) 2014 The Android Open Source Project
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
 * OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT
 * OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF
 * SUCH DAMAGE.
 */

#include <time.h>

#include "private/ErrnoRestorer.h"

extern "C" int __clock_nanosleep(clockid_t, int, const timespec*, timespec*);
#if defined(__FreeBSD__)
extern "C" __LIBC_HIDDEN__ long __set_errno_from_freebsd(int);
#endif

int clock_nanosleep(clockid_t clock_id, int flags, const timespec* in, timespec* out) {
  if (clock_id == CLOCK_THREAD_CPUTIME_ID) return EINVAL;
#if defined(__FreeBSD__)
  // FreeBSD returns at once for a negative tv_sec; Linux gives EINVAL.
  if (in != nullptr && in->tv_sec < 0) return EINVAL;
  // The system call returns the FreeBSD error number and leaves errno alone.
  int error = __clock_nanosleep(clock_id, flags, in, out);
  if (error == 0) return 0;
  ErrnoRestorer errno_restorer;
  __set_errno_from_freebsd(error);
  return errno;
#else
  ErrnoRestorer errno_restorer;
  return (__clock_nanosleep(clock_id, flags, in, out) == 0) ? 0 : errno;
#endif
}

#if defined(__FreeBSD__)
extern "C" int __nanosleep(const timespec*, timespec*);

int nanosleep(const timespec* in, timespec* out) {
  if (in != nullptr && in->tv_sec < 0) {
    errno = EINVAL;
    return -1;
  }
  return __nanosleep(in, out);
}
#endif
