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
#include <stdarg.h>
#include <sys/ptrace.h>
#include <sys/syscall.h>
#include <unistd.h>

// FreeBSD ptrace(2) request codes.
#define BF_PT_TRACE_ME 0
#define BF_PT_READ_I 1
#define BF_PT_READ_D 2
#define BF_PT_WRITE_I 4
#define BF_PT_WRITE_D 5
#define BF_PT_CONTINUE 7
#define BF_PT_KILL 8
#define BF_PT_STEP 9
#define BF_PT_ATTACH 10
#define BF_PT_DETACH 11

// Linux ptrace API over the FreeBSD ptrace(2) system call. Requests that have
// no direct FreeBSD counterpart (register-set and options requests) fail with
// EINVAL.
long ptrace(int __request, ...) {
  va_list ap;
  va_start(ap, __request);
  pid_t __pid = va_arg(ap, pid_t);
  void* __addr = va_arg(ap, void*);
  int __data = va_arg(ap, int);
  va_end(ap);

  int native_request;
  switch (__request) {
    case PTRACE_TRACEME: native_request = BF_PT_TRACE_ME; break;
    case PTRACE_PEEKTEXT: native_request = BF_PT_READ_I; break;
    case PTRACE_PEEKDATA: native_request = BF_PT_READ_D; break;
    case PTRACE_POKETEXT: native_request = BF_PT_WRITE_I; break;
    case PTRACE_POKEDATA: native_request = BF_PT_WRITE_D; break;
    case PTRACE_CONT: native_request = BF_PT_CONTINUE; break;
    case PTRACE_KILL: native_request = BF_PT_KILL; break;
    case PTRACE_SINGLESTEP: native_request = BF_PT_STEP; break;
    case PTRACE_ATTACH: native_request = BF_PT_ATTACH; break;
    case PTRACE_DETACH: native_request = BF_PT_DETACH; break;
    default:
      errno = EINVAL;
      return -1;
  }
  return syscall(SYS_ptrace, native_request, __pid, __addr, __data);
}
