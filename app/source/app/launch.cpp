#include "app/launch.h"

#include <SDL3/SDL.h>

#include <cerrno>

#include <fcntl.h>
#include <sys/wait.h>
#include <unistd.h>

namespace NC::Winland::App {

bool Launch(const std::vector<std::string> &args,
            const std::string &directory) {
  if (args.empty()) {
    return false;
  }
  SDL_Log("starting %s", args.front().c_str());

  // Made before the fork: after it, only simple system calls are safe.
  std::vector<char *> argv;
  for (const std::string &arg : args) {
    argv.push_back(const_cast<char *>(arg.c_str())); // exec doesn't write there
  }
  argv.push_back(nullptr);
  // Closes by itself when the program starts; otherwise something comes.
  int failed[2];
  if (pipe2(failed, O_CLOEXEC) != 0) {
    return false;
  }

  // Twice, so the program is a child of init and never a zombie of ours.
  const pid_t child = fork();
  if (child == 0) {
    setsid();
    const pid_t program = fork();
    if (program == 0) {
      // Staying where we are is no reason to fail.
      if (!directory.empty() && chdir(directory.c_str()) != 0) {
      }
      execvp(argv[0], argv.data());
    }
    if (program <= 0) { // the exec or the fork failed
      const char byte = 1;
      if (write(failed[1], &byte, 1) != 1) {
      }
      _exit(127);
    }
    _exit(0);
  }
  close(failed[1]);
  bool started = child > 0;
  if (started) {
    waitpid(child, nullptr, 0); // the middle process exits right away
    char byte;
    ssize_t count;
    do {
      count = read(failed[0], &byte, 1);
    } while (count < 0 && errno == EINTR);
    started = count == 0;
  }
  close(failed[0]);
  if (!started) {
    SDL_Log("failed to start %s", args.front().c_str());
  }
  return started;
}

} // namespace NC::Winland::App
