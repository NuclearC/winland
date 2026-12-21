#include "file_watch.h"

#include <cstddef>
#include <filesystem>
#include <print>

#include <sys/inotify.h>
#include <unistd.h>

namespace NC::Winland::Util {

FileWatch::FileWatch(const std::string &path) {
  const std::filesystem::path file(path);
  name_ = file.filename();
  const std::filesystem::path directory =
      file.has_parent_path() ? file.parent_path() : ".";

  // The directory: a watch on the file itself would stay with the old one
  // when it is replaced.
  fd_ = inotify_init1(IN_NONBLOCK | IN_CLOEXEC);
  if (fd_ >= 0 && inotify_add_watch(fd_, directory.c_str(),
                                    IN_CLOSE_WRITE | IN_MOVED_TO) < 0) {
    close(fd_);
    fd_ = -1;
  }
  if (fd_ < 0) {
    std::println(stderr, "can't watch {} for changes", path);
  }
}

FileWatch::~FileWatch() {
  if (fd_ >= 0) {
    close(fd_);
  }
}

bool FileWatch::ReadChanges() {
  bool changed = false;
  alignas(inotify_event) char buffer[4096];
  ssize_t length;
  while ((length = read(fd_, buffer, sizeof(buffer))) > 0) {
    for (std::size_t at = 0; at < static_cast<std::size_t>(length);) {
      const auto *event = reinterpret_cast<const inotify_event *>(buffer + at);
      // The name is padded with zeros.
      if (event->len > 0 && name_ == event->name) {
        changed = true;
      }
      at += sizeof(inotify_event) + event->len;
    }
  }
  return changed;
}

} // namespace NC::Winland::Util
