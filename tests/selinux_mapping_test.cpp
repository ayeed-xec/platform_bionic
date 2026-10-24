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

// The SELinux names of bionic-freebsd: the xattr "security.selinux" and
// SO_PEERSEC are the mac(3) label of mac_sebsd(4).  The tests need a jail
// in the scope of the module with Android's policy loaded, and multilabel
// mounts at /tmp and /data/local/tmp.  Else they skip.

#include <errno.h>
#include <fcntl.h>
#include <security/mac_sebsd/mac_sebsd.h>
#include <string.h>
#include <sys/mac.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/xattr.h>
#include <unistd.h>

#include <algorithm>
#include <string>

#include <android-base/file.h>
#include <android-base/unique_fd.h>
#include <gtest/gtest.h>
#include <system_properties/prop_area.h>

using android::base::unique_fd;

static constexpr char kAppData[] = "u:object_r:app_data_file:s0:c512,c768";

static std::string ContextOf(const char* buf) {
  std::string con(buf);
  std::replace(con.begin(), con.end(), '+', ',');
  return con;
}

// The context of an initial SID of the loaded policy, or "".
static std::string Initial(const char* name) {
  char buf[SEBSD_CONTEXT_MAX];
  struct sebsd_initial_args a = {};
  a.si_name.sb_ptr = reinterpret_cast<uintptr_t>(name);
  a.si_name.sb_len = strlen(name);
  a.si_result.sb_ptr = reinterpret_cast<uintptr_t>(buf);
  a.si_result.sb_len = sizeof(buf);
  return mac_syscall(SEBSD_POLICY_NAME, SEBSD_INITIAL, &a) == 0 ? buf : "";
}

// The context of a socket, from SO_LABEL.
static std::string SocketContext(int fd) {
  char buf[sizeof(SEBSD_POLICY_NAME "/") + SEBSD_CONTEXT_MAX] = SEBSD_POLICY_NAME;
  struct mac label = {sizeof(buf), buf};
  socklen_t len = sizeof(label);
  if (getsockopt(fd, SOL_SOCKET, SO_LABEL, &label, &len) != 0) return "";
  return ContextOf(buf + sizeof(SEBSD_POLICY_NAME "/") - 1);
}

static std::string Xattr(const char* path) {
  char buf[SEBSD_CONTEXT_MAX];
  ssize_t len = getxattr(path, XATTR_NAME_SELINUX, buf, sizeof(buf));
  return len > 0 ? std::string(buf, len) : "";
}

class selinux_mapping : public testing::Test {
 protected:
  void SetUp() override {
    // kAppData is valid in Android's policy.
    char buf[SEBSD_CONTEXT_MAX];
    struct sebsd_context_args a = {};
    a.sc_context.sb_ptr = reinterpret_cast<uintptr_t>(kAppData);
    a.sc_context.sb_len = strlen(kAppData);
    a.sc_result.sb_ptr = reinterpret_cast<uintptr_t>(buf);
    a.sc_result.sb_len = sizeof(buf);
    if (mac_syscall(SEBSD_POLICY_NAME, SEBSD_CONTEXT, &a) != 0) {
      GTEST_SKIP() << "needs Android's policy in a jail with mac.sebsd";
    }
  }
};

// The root of /data/local/tmp, a new multilabel UFS, has no stored label.
TEST_F(selinux_mapping, getxattr_unlabeled) {
  std::string file = Initial("file");
  ASSERT_NE("", file);
  EXPECT_EQ(static_cast<ssize_t>(file.size() + 1),
            getxattr("/data/local/tmp", XATTR_NAME_SELINUX, nullptr, 0));
  EXPECT_EQ(file + '\0', Xattr("/data/local/tmp"));
}

TEST_F(selinux_mapping, getxattr_lengths) {
  TemporaryFile tf;
  ssize_t len = getxattr(tf.path, XATTR_NAME_SELINUX, nullptr, 0);
  ASSERT_GT(len, 1) << strerror(errno);
  std::string con = Xattr(tf.path);
  EXPECT_EQ(static_cast<size_t>(len), con.size());
  EXPECT_EQ('\0', con.back());
  char buf[8];
  errno = 0;
  EXPECT_EQ(-1, getxattr(tf.path, XATTR_NAME_SELINUX, buf, sizeof(buf)));
  EXPECT_EQ(ERANGE, errno);
}

TEST_F(selinux_mapping, setxattr_getxattr) {
  TemporaryFile tf;
  ASSERT_EQ(0, setxattr(tf.path, XATTR_NAME_SELINUX, kAppData, strlen(kAppData) + 1, 0))
      << strerror(errno);
  EXPECT_EQ(std::string(kAppData) + '\0', Xattr(tf.path));
  // Without its NUL too.
  ASSERT_EQ(0, lsetxattr(tf.path, XATTR_NAME_SELINUX, "u:object_r:shell_data_file:s0",
                         strlen("u:object_r:shell_data_file:s0"), 0));
  EXPECT_EQ(std::string("u:object_r:shell_data_file:s0") + '\0', Xattr(tf.path));
}

TEST_F(selinux_mapping, setxattr_errors) {
  TemporaryFile tf;
  static const char plus[] = "u:object_r:app_data_file:s0:c512+c768";
  errno = 0;
  EXPECT_EQ(-1, setxattr(tf.path, XATTR_NAME_SELINUX, plus, sizeof(plus), 0));
  EXPECT_EQ(EINVAL, errno);
  errno = 0;
  EXPECT_EQ(-1, setxattr(tf.path, XATTR_NAME_SELINUX, "u:r:no_such_type:s0",
                         strlen("u:r:no_such_type:s0") + 1, 0));
  EXPECT_EQ(EINVAL, errno);
  errno = 0;
  EXPECT_EQ(-1, setxattr(tf.path, XATTR_NAME_SELINUX, kAppData, sizeof(kAppData), XATTR_CREATE));
  EXPECT_EQ(ENOTSUP, errno);
}

// The kernel keeps the label, so it cannot be removed.
TEST_F(selinux_mapping, removexattr) {
  TemporaryFile tf;
  errno = 0;
  EXPECT_EQ(-1, removexattr(tf.path, XATTR_NAME_SELINUX));
  EXPECT_EQ(EACCES, errno);
  errno = 0;
  EXPECT_EQ(-1, lremovexattr(tf.path, XATTR_NAME_SELINUX));
  EXPECT_EQ(EACCES, errno);
  errno = 0;
  EXPECT_EQ(-1, fremovexattr(tf.fd, XATTR_NAME_SELINUX));
  EXPECT_EQ(EACCES, errno);
}

TEST_F(selinux_mapping, fxattr_o_path) {
  TemporaryFile tf;
  unique_fd fd(open(tf.path, O_PATH | O_CLOEXEC));
  ASSERT_NE(-1, fd.get());
  ASSERT_EQ(0, fsetxattr(fd.get(), XATTR_NAME_SELINUX, kAppData, sizeof(kAppData), 0))
      << strerror(errno);
  char buf[SEBSD_CONTEXT_MAX];
  ASSERT_EQ(static_cast<ssize_t>(sizeof(kAppData)),
            fgetxattr(fd.get(), XATTR_NAME_SELINUX, buf, sizeof(buf)));
  EXPECT_STREQ(kAppData, buf);
}

// init makes each property area with map_prop_area_rw(), which labels it
// with fsetxattr(), and aborts if that fails.
TEST_F(selinux_mapping, property_areas) {
  TemporaryDir dir;
  for (const char* con : {"u:object_r:properties_serial:s0", "u:object_r:debug_prop:s0"}) {
    SCOPED_TRACE(con);
    std::string path = std::string(dir.path) + "/" + con;
    bool fsetxattr_failed = false;
    prop_area* pa = prop_area::map_prop_area_rw(path.c_str(), con, &fsetxattr_failed);
    ASSERT_NE(nullptr, pa);
    EXPECT_FALSE(fsetxattr_failed);
    EXPECT_EQ(std::string(con) + '\0', Xattr(path.c_str()));
    prop_area::unmap_prop_area(&pa);
  }
}

TEST_F(selinux_mapping, so_peersec_socketpair) {
  int fds[2];
  ASSERT_EQ(0, socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, fds));
  unique_fd a(fds[0]), b(fds[1]);
  char buf[SEBSD_CONTEXT_MAX];
  socklen_t len = sizeof(buf);
  ASSERT_EQ(0, getsockopt(a.get(), SOL_SOCKET, SO_PEERSEC, buf, &len)) << strerror(errno);
  EXPECT_EQ(SocketContext(b.get()), std::string(buf));
  EXPECT_EQ(strlen(buf) + 1, len);
}

class selinux_mapping_stream : public selinux_mapping {
 protected:
  void SetUp() override {
    selinux_mapping::SetUp();
    if (IsSkipped()) return;
    struct sockaddr_un addr = {.sun_family = AF_UNIX};
    strlcpy(addr.sun_path, (std::string(dir_.path) + "/s").c_str(), sizeof(addr.sun_path));
    server_.reset(socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0));
    ASSERT_EQ(0, bind(server_.get(), reinterpret_cast<sockaddr*>(&addr), sizeof(addr)));
    ASSERT_EQ(0, listen(server_.get(), 1));
    client_.reset(socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0));
    ASSERT_EQ(0, connect(client_.get(), reinterpret_cast<sockaddr*>(&addr), sizeof(addr)));
    accepted_.reset(accept4(server_.get(), nullptr, nullptr, SOCK_CLOEXEC));
    ASSERT_NE(-1, accepted_.get());
  }

  TemporaryDir dir_;
  unique_fd server_, client_, accepted_;
};

TEST_F(selinux_mapping_stream, so_peersec_connected) {
  char buf[SEBSD_CONTEXT_MAX];
  socklen_t len = sizeof(buf);
  ASSERT_EQ(0, getsockopt(accepted_.get(), SOL_SOCKET, SO_PEERSEC, buf, &len)) << strerror(errno);
  EXPECT_EQ(SocketContext(client_.get()), std::string(buf));
  len = sizeof(buf);
  ASSERT_EQ(0, getsockopt(client_.get(), SOL_SOCKET, SO_PEERSEC, buf, &len)) << strerror(errno);
  EXPECT_EQ(SocketContext(accepted_.get()), std::string(buf));
}

TEST_F(selinux_mapping_stream, so_peersec_short_length) {
  std::string con = SocketContext(client_.get());
  ASSERT_NE("", con);
  char buf[4];
  socklen_t len = sizeof(buf);
  errno = 0;
  EXPECT_EQ(-1, getsockopt(accepted_.get(), SOL_SOCKET, SO_PEERSEC, buf, &len));
  EXPECT_EQ(ERANGE, errno);
  EXPECT_EQ(con.size() + 1, len);
}

// A listening socket has no peer: EINVAL.
TEST_F(selinux_mapping_stream, so_peersec_listening) {
  char buf[SEBSD_CONTEXT_MAX];
  socklen_t len = sizeof(buf);
  errno = 0;
  EXPECT_EQ(-1, getsockopt(server_.get(), SOL_SOCKET, SO_PEERSEC, buf, &len));
  EXPECT_EQ(EINVAL, errno);
}

// A socket that is not connected has the unlabeled peer, as on Android.
TEST_F(selinux_mapping, so_peersec_unconnected) {
  std::string unlabeled = Initial("unlabeled");
  ASSERT_NE("", unlabeled);
  unique_fd s(socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0));
  char buf[SEBSD_CONTEXT_MAX];
  socklen_t len = sizeof(buf);
  ASSERT_EQ(0, getsockopt(s.get(), SOL_SOCKET, SO_PEERSEC, buf, &len)) << strerror(errno);
  EXPECT_EQ(unlabeled, std::string(buf));
  EXPECT_EQ(unlabeled.size() + 1, len);
}
