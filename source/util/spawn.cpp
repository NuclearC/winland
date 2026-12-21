#include "spawn.h"

#include <csignal>
#include <print>

#include <sys/wait.h>
#include <unistd.h>

namespace NC::Winland::Util {

// Never wait for a client from the compositor (as system() does): it waits for
// us in turn, and both hang. The double fork leaves the command a child of
// init, so it never becomes a zombie of ours.
void Spawn(const std::string &command) {
  std::println("starting: {}", command);
  const char *line = command.c_str(); // before the fork
  const pid_t child = fork();
  if (child < 0) {
    std::println("fork failed");
    return;
  }
  if (child == 0) {
    setsid();
    // Don't pass on the compositor's signal state.
    sigset_t none;
    sigemptyset(&none);
    sigprocmask(SIG_SETMASK, &none, nullptr);
    if (fork() == 0) {
      execl("/bin/sh", "/bin/sh", "-c", line, static_cast<char *>(nullptr));
      _exit(127);
    }
    _exit(0);
  }
  waitpid(child, nullptr, 0); // the middle process exits right away
}

} // namespace NC::Winland::Util
