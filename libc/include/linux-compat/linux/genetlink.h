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
 * Generic netlink for <linux/genetlink.h>, from FreeBSD genetlink(4) and
 * <netlink/netlink_generic.h>: the message header and the controller
 * family, which gives the dynamic ID of a family and of its multicast
 * groups.  FreeBSD uses the Linux values.
 */

#pragma once

#include <stdint.h>

#include <linux/netlink.h>

struct genlmsghdr {
	uint8_t		cmd;
	uint8_t		version;
	uint16_t	reserved;
};

#define	GENL_HDRLEN		NL_ITEM_ALIGN(sizeof(struct genlmsghdr))
#define	GENL_NAMSIZ		16

/* The controller family. */
#define	GENL_ID_CTRL		NLMSG_MIN_TYPE

#define	CTRL_CMD_GETFAMILY	3

#define	CTRL_ATTR_FAMILY_ID	1
#define	CTRL_ATTR_FAMILY_NAME	2
#define	CTRL_ATTR_MCAST_GROUPS	7

#define	CTRL_ATTR_MCAST_GRP_NAME	1
#define	CTRL_ATTR_MCAST_GRP_ID		2
