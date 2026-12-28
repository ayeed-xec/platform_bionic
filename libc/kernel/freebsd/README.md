<!--
Copyright (c) 2026 Ayeed Shaikh <Ayeed.AI10@race.reva.edu.in>

SPDX-License-Identifier: BSD-2-Clause

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions
are met:
1. Redistributions of source code must retain the above copyright
   notice, this list of conditions and the following disclaimer.
2. Redistributions in binary form must reproduce the above copyright
   notice, this list of conditions and the following disclaimer in the
   documentation and/or other materials provided with the distribution.

THIS SOFTWARE IS PROVIDED BY THE AUTHOR AND CONTRIBUTORS ``AS IS'' AND
ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
ARE DISCLAIMED.  IN NO EVENT SHALL THE AUTHOR OR CONTRIBUTORS BE LIABLE
FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS
OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION)
HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT
LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY
OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF
SUCH DAMAGE.
-->

# The FreeBSD system call table of bionic-freebsd

`syscalls.master` is the `sys/kern/syscalls.master` of the freebsd-src fork, branch
`android-native-15.1`, with the system calls of the fork at the end. In the kernel these
calls are not in `syscalls.master`: `sys/kern/extra_sysent.c` has them, and
`sys/sys/extra_syscall.h` has their numbers, which start at 1000. Thus a system call that
FreeBSD adds cannot take one of these numbers.

The build makes the system call stubs (`SYSCALLS.FREEBSD.TXT`) and
`libc/include/bits/freebsd/syscall_numbers.h` from this file. When the fork adds a
system call, add it here with the number of `extra_syscall.h`, in the same change as the
row of `SYSCALLS.FREEBSD.TXT`.

# The FreeBSD kernel headers of the ABI check

`include/sys/` holds copies of the `sys/sys/` headers of the same fork branch that have
values or structures that a stock FreeBSD 15.1 `/usr/include` does not have:
`mdioctl.h` (`md_offset`, `MD_OFFSET`) and `mman.h` (the fork advice of `madvise()`).
The tier-0 build compiles `tools/parity/abi_probe.c` with this directory before
`/usr/include`, so `abi_check.c` compares the bionic-freebsd headers with the kernel
that bionic-freebsd runs on. When the fork changes one of these headers, or a header that
`abi_probe.c` reads gets a value that bionic-freebsd uses, copy the header here in the
same change as the bionic-freebsd header.
