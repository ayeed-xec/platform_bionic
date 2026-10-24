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
 * The label of mac_sebsd(4) as a Linux SELinux context, for the
 * "security.selinux" xattr and SO_PEERSEC.  A mac(3) label separates its
 * elements with ',', so the kernel writes each ',' of a context as '+'.
 * Linux keeps a context with its NUL.
 */

#pragma once

#include <sys/types.h>

#include <security/mac_sebsd/mac_sebsd.h>

#include <errno.h>
#include <string.h>

#define	SEBSD_LABEL_PREFIX	SEBSD_POLICY_NAME "/"
#define	SEBSD_LABEL_SIZE	(sizeof(SEBSD_LABEL_PREFIX) + SEBSD_CONTEXT_MAX)
/* With no policy that claims the element, the label is empty. */
#define	SEBSD_LABEL_GET		"?" SEBSD_POLICY_NAME

/*
 * Return the context in a label that the kernel wrote for SEBSD_LABEL_GET,
 * or NULL if no policy claimed the element.
 */
static inline char *
sebsd_label_context(char *label)
{
	char *p;

	if (strncmp(label, SEBSD_LABEL_PREFIX,
	    sizeof(SEBSD_LABEL_PREFIX) - 1) != 0)
		return (NULL);
	label += sizeof(SEBSD_LABEL_PREFIX) - 1;
	for (p = label; (p = strchr(p, '+')) != NULL; p++)
		*p = ',';
	return (label);
}

/*
 * Make the label of a context of size bytes, with or without its NUL.  The
 * kernel reads each '+' as ',', so it would accept a context with '+' that
 * Linux refuses.
 */
static inline int
sebsd_label_make(char *label, const void *value, size_t size)
{
	const char *s;
	char *p;

	s = value;
	if (size > 0 && s[size - 1] == '\0')
		size--;
	if (size >= SEBSD_CONTEXT_MAX || memchr(s, '+', size) != NULL ||
	    memchr(s, '\0', size) != NULL) {
		errno = EINVAL;
		return (-1);
	}
	p = label + sizeof(SEBSD_LABEL_PREFIX) - 1;
	memcpy(label, SEBSD_LABEL_PREFIX, sizeof(SEBSD_LABEL_PREFIX) - 1);
	memcpy(p, s, size);
	p[size] = '\0';
	for (; (p = strchr(p, ',')) != NULL; p++)
		*p = '+';
	return (0);
}
