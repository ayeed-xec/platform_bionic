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

#pragma once

/**
 * @file sys/mac.h
 * @brief FreeBSD's [mac(3)](https://man.freebsd.org/cgi/man.cgi?query=mac&sektion=3)
 * label calls, which read and set the labels of the kernel's MAC policy
 * modules, such as mac_sebsd(4).  It is a FreeBSD-only API, not part of the
 * NDK.
 *
 * A label is text: elements "policy/value", separated by ','.  To read a
 * label, put the element names in the buffer (a '?' before a name makes
 * the element optional); the kernel replaces them with the label.  The
 * calls that allocate a label or read /etc/mac.conf (mac_prepare(),
 * mac_from_text(), mac_to_text(), mac_free()) are not here.
 *
 * Each call returns 0 on success, and returns -1 and sets `errno` on
 * failure.
 */

#include <sys/cdefs.h>
#include <sys/types.h>

#define	MAC_MAX_POLICY_NAME		32
#define	MAC_MAX_LABEL_ELEMENT_NAME	32
#define	MAC_MAX_LABEL_ELEMENT_DATA	4096
#define	MAC_MAX_LABEL_BUF_LEN		8192

/** A label: the buffer and its size. */
struct mac {
	size_t	m_buflen;
	char* _Nullable	m_string;
};
typedef struct mac* mac_t;

__BEGIN_DECLS

/** Reads the label of the object that `__fd` refers to. */
int mac_get_fd(int __fd, mac_t _Nonnull __label);
/** Reads the label of the file at `__path`, following a symbolic link. */
int mac_get_file(const char* _Nonnull __path, mac_t _Nonnull __label);
/** Reads the label of the file at `__path`, not following a symbolic link. */
int mac_get_link(const char* _Nonnull __path, mac_t _Nonnull __label);
/** Reads the label of the peer of the socket `__fd`. */
int mac_get_peer(int __fd, mac_t _Nonnull __label);
/** Reads the label of the process `__pid`. */
int mac_get_pid(pid_t __pid, mac_t _Nonnull __label);
/** Reads the label of the calling process. */
int mac_get_proc(mac_t _Nonnull __label);
/** Sets the label of the object that `__fd` refers to. */
int mac_set_fd(int __fd, const mac_t _Nonnull __label);
/** Sets the label of the file at `__path`, following a symbolic link. */
int mac_set_file(const char* _Nonnull __path, mac_t _Nonnull __label);
/** Sets the label of the file at `__path`, not following a symbolic link. */
int mac_set_link(const char* _Nonnull __path, mac_t _Nonnull __label);
/** Sets the label of the calling process. */
int mac_set_proc(const mac_t _Nonnull __label);
/** Gives the request `__call` and its argument `__arg` to the policy `__policy`. */
int mac_syscall(const char* _Nonnull __policy, int __call, void* _Nullable __arg);

__END_DECLS
