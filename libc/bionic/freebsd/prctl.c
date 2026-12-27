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
 * prctl(2) for bionic-freebsd.  FreeBSD has no prctl(2), so libc emulates
 * each option on native system calls.  The other options fail with EINVAL,
 * as on a Linux kernel that does not have the option.
 *
 * PR_SET_NAME	thr_set_name(2) on the calling thread.  The name is cut to
 *		15 bytes, as on Linux.
 * PR_GET_NAME	thr_get_name(2) on the calling thread, cut to 15 bytes.
 *		pthread_getname_np(3) uses the same code for the other
 *		threads of the process.
 * PR_GET_DUMPABLE, PR_SET_DUMPABLE
 *		procctl(2) PROC_DUMPABLE_STATUS and PROC_DUMPABLE_CTL on the
 *		calling process.  The attribute controls both core dumps and
 *		new ptrace(2) attaches, and a change of credentials resets it.
 * PR_CAPBSET_READ, PR_CAPBSET_DROP, PR_CAP_AMBIENT, PR_GET_SECUREBITS,
 * PR_SET_SECUREBITS, PR_GET_KEEPCAPS, PR_SET_KEEPCAPS
 *		mac_privsets(4) through mac_syscall(2).  A change of the
 *		ambient set or of the keep-capabilities bit reads the sets
 *		first (two calls).  Without the module: EINVAL.
 * PR_SET_VMA	PR_SET_VMA_ANON_NAME is mname(2) on the range.  Linux gives
 *		EINVAL for an address that is not mapped; mname(2) gives
 *		ENOMEM.
 */

#include <errno.h>
#include <stdarg.h>
#include <string.h>
#include <sys/prctl.h>
#include <unistd.h>

/* FreeBSD <sys/wait.h> idtype_t and <sys/procctl.h> values. */
#define	FREEBSD_P_PID			0
#define	PROC_DUMPABLE_CTL		25
#define	PROC_DUMPABLE_STATUS		26
#define	PROC_DUMPABLE_ENABLE		1
#define	PROC_DUMPABLE_DISABLE		2

/* FreeBSD <sys/param.h>: the kernel keeps 19 bytes of a thread name. */
#define	FREEBSD_MAXCOMLEN		19

/* Linux keeps 16 bytes of a thread name, with the terminating NUL. */
#define	TASK_COMM_LEN			16

int	__freebsd_get_thread_name(pid_t, char *);
int	__mname(void *, size_t, const char *);
int	__procctl(int, id_t, int, void *);
int	__thr_get_name(long, char *, size_t);
int	__thr_set_name(long, const char *);
int	__freebsd_prctl_cap(int, unsigned long, unsigned long);

/*
 * Copy the name of thread tid of this process to buf, which has room for
 * TASK_COMM_LEN bytes.  Linux keeps 15 bytes of a name, so a longer FreeBSD
 * name is cut to that.
 */
int
__freebsd_get_thread_name(pid_t tid, char *buf)
{
	char name[FREEBSD_MAXCOMLEN + 1];

	if (__thr_get_name(tid, name, sizeof(name)) != 0)
		return (-1);
	strlcpy(buf, name, TASK_COMM_LEN);
	return (0);
}

static int
get_name(char *name)
{
	if (name == NULL) {
		errno = EFAULT;
		return (-1);
	}
	return (__freebsd_get_thread_name(gettid(), name));
}

static int
set_name(const char *name)
{
	char buf[TASK_COMM_LEN];

	if (name == NULL) {
		errno = EFAULT;
		return (-1);
	}
	strlcpy(buf, name, sizeof(buf));
	return (__thr_set_name(gettid(), buf));
}

static int
get_dumpable(void)
{
	int status;

	if (__procctl(FREEBSD_P_PID, 0, PROC_DUMPABLE_STATUS, &status) != 0)
		return (-1);
	return (status == PROC_DUMPABLE_ENABLE ? 1 : 0);
}

static int
set_dumpable(unsigned long arg)
{
	int ctl;

	switch (arg) {
	case 0:
		ctl = PROC_DUMPABLE_DISABLE;
		break;
	case 1:
		ctl = PROC_DUMPABLE_ENABLE;
		break;
	default:
		errno = EINVAL;
		return (-1);
	}
	return (__procctl(FREEBSD_P_PID, 0, PROC_DUMPABLE_CTL, &ctl));
}

static int
set_vma(unsigned long attr, void *addr, size_t len, const char *name)
{

	if (attr != PR_SET_VMA_ANON_NAME) {
		errno = EINVAL;
		return (-1);
	}
	if (__mname(addr, len, name) == 0)
		return (0);
	if (errno == ENOMEM)
		errno = EINVAL;
	return (-1);
}

int
prctl(int op, ...)
{
	va_list ap;
	unsigned long arg, arg3, arg4, arg5;

	va_start(ap, op);
	arg = va_arg(ap, unsigned long);
	arg3 = va_arg(ap, unsigned long);
	arg4 = arg5 = 0;
	if (op == PR_SET_VMA) {
		arg4 = va_arg(ap, unsigned long);
		arg5 = va_arg(ap, unsigned long);
	}
	va_end(ap);

	switch (op) {
	case PR_SET_NAME:
		return (set_name((const char *)arg));
	case PR_GET_NAME:
		return (get_name((char *)arg));
	case PR_GET_DUMPABLE:
		return (get_dumpable());
	case PR_SET_DUMPABLE:
		return (set_dumpable(arg));
	case PR_CAPBSET_READ:
	case PR_CAPBSET_DROP:
	case PR_CAP_AMBIENT:
	case PR_GET_SECUREBITS:
	case PR_SET_SECUREBITS:
	case PR_GET_KEEPCAPS:
	case PR_SET_KEEPCAPS:
		return (__freebsd_prctl_cap(op, arg, arg3));
	case PR_SET_VMA:
		return (set_vma(arg, (void *)arg3, (size_t)arg4,
		    (const char *)arg5));
	default:
		errno = EINVAL;
		return (-1);
	}
}
