#ifndef WINLAND_UTIL_FILE_WATCH_H_
#define WINLAND_UTIL_FILE_WATCH_H_

#include <string>

namespace NC::Winland::Util {

// Notices when a file is saved, whether it is written in place or replaced by
// another, as many editors do.
//
// Wait for GetFd() to be readable, then ask ReadChanges().
class FileWatch {
public:
  explicit FileWatch(const std::string &path);
  FileWatch(const FileWatch &) = delete;
  FileWatch &operator=(const FileWatch &) = delete;
  ~FileWatch();

  // -1 if the file's directory can't be watched.
  int GetFd() const { return fd_; }

  // Takes in what has happened; true if the file was saved since last time.
  // Doesn't block.
  bool ReadChanges();

private:
  std::string name_; // without the directory
  int fd_ = -1;
};

} // namespace NC::Winland::Util

#endif
