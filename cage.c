/**
 * cage - a minimal, zero-dependency Linux sandbox
 *
 * Author       Mehedi Rahman Mahi (mehedirm.mahi@proton.me)
 * Issues       https://github.com/mechobiral/cage/issues
 * Licence      MIT
 */

#define _GNU_SOURCE

#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <unistd.h>
#include <signal.h>
#include <string.h>
#include <fcntl.h>
#include <sched.h>
#include <sys/wait.h>
#include <sys/prctl.h>

static pid_t g_child_pid;

void forward_sig(int sig) {
  if (g_child_pid > 0)
    kill(g_child_pid, sig);
}

void install_sig_forwarder(int sig) {
  struct sigaction sigact;
  memset(&sigact, 0, sizeof(sigact));

  sigact.sa_handler = forward_sig;
  sigemptyset(&sigact.sa_mask);
  sigaction(sig, &sigact, NULL);
}

static int wait_child(pid_t pid) {
  int wstatus = 0;
  while (waitpid(pid, &wstatus, 0) == -1) {
    if (errno != EINTR) {
      return 127;
    }
  }
  return WIFEXITED(wstatus) ? WEXITSTATUS(wstatus) : 128 + WTERMSIG(wstatus);
}

int write_proc(const char* path, const char* buf) {
  int fd = open(path, O_WRONLY | O_CLOEXEC);
  if (fd == -1) {
    perror("fd");
    return -1;
  }

  size_t len = strlen(buf);
  ssize_t n = write(fd, buf, len);

  /**
   * If write() failed, it set errno (e.g. EPERM, EINVAL).
   * close(fd) is another syscall and could overwrite errno.
   * Saving and restoring errno guarantees the caller sees
   * the real error from write(), not whatever close() did.
   */
  int saved_errno = errno;
  close(fd);
  errno = saved_errno;

  return (n == (ssize_t)len) ? 0 : -1;
}

int setup_namespaces(uid_t uid, gid_t gid) {
  int flags = CLONE_NEWUSER | CLONE_NEWPID | CLONE_NEWIPC |
    CLONE_NEWUTS | CLONE_NEWNET;

  if (unshare(flags) != 0)
    return -1;

  /* Unprivileged userns requires writing "deny" to setgroups before gid_map. */
  if (write_proc("/proc/self/setgroups", "deny") != 0 && errno != ENOENT)
    return -1;

  char map[64];
  snprintf(map, sizeof(map), "%u %u 1\n", (unsigned)uid, (unsigned)uid);
  if (write_proc("/proc/self/uid_map", map) != 0) {
    return -1;
  }

  snprintf(map, sizeof(map), "%u %u 1\n", (unsigned)gid, (unsigned)gid);
  if (write_proc("/proc/self/gid_map", map) != 0) {
    return -1;
  }

  return 0;
}

int main(int argc, char* argv[]) {
  if (argc < 2) {
    fprintf(stderr, "cage: Nothing to sandbox.\n");
    exit(EXIT_FAILURE);
  }

  uid_t uid = getuid();
  gid_t gid = getgid();

  if (setup_namespaces(uid, gid) == -1) {
    perror("setup_namespaces");
    _exit(127);
  }

  g_child_pid = fork();
  if (g_child_pid == -1) {
    perror("fork");
    _exit(EXIT_FAILURE);
  }

  install_sig_forwarder(SIGTERM);
  install_sig_forwarder(SIGINT);

  if (g_child_pid == 0) {
    /* Send SIGKILL if parent process dies */
    if (prctl(PR_SET_PDEATHSIG, SIGKILL) != 0) {
      perror("prctl");
      _exit(127);
    }

    pid_t target_pid = fork();
    if (target_pid == -1) {
      perror("fork(target)");
      _exit(127);
    }

    if (target_pid == 0) {
      signal(SIGTERM, SIG_DFL);
      signal(SIGINT, SIG_DFL);

      if (execvp(argv[1], &argv[1]) == -1) {
        perror("execvp");
        _exit(127);
      }
    }

    g_child_pid = target_pid;
    _exit(wait_child(target_pid));
  }

  exit(wait_child(g_child_pid));
}