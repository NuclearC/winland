#include "file_operations.h"

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <format>
#include <system_error>

#include <fcntl.h>
#include <unistd.h>

namespace Fileman {
namespace {

namespace fs = std::filesystem;

std::unexpected<std::string> Fail(const std::error_code &error) {
  return std::unexpected(error.message());
}

std::error_code LastError() { return {errno, std::generic_category()}; }

// Also true for links to nothing.
bool Exists(const fs::path &path) {
  std::error_code error;
  return fs::exists(fs::symlink_status(path, error));
}

// A rename that fails if `to` exists, rather than replacing it.
std::error_code RenameNoReplace(const fs::path &from, const fs::path &to) {
  if (renameat2(AT_FDCWD, from.c_str(), AT_FDCWD, to.c_str(),
                RENAME_NOREPLACE) == 0) {
    return {};
  }
  if (errno != EINVAL && errno != ENOSYS) {
    return LastError();
  }
  // Some file systems can't do that: look first, which is nearly as good.
  if (Exists(to)) {
    return std::make_error_code(std::errc::file_exists);
  }
  std::error_code error;
  fs::rename(from, to, error);
  return error;
}

// `name` as it is the first time, then "name (2)", and so on. `number` counts
// from 1. The extension stays last.
std::string NumberName(const fs::path &name, int number) {
  if (number == 1) {
    return name.string();
  }
  return std::format("{} ({}){}", name.stem().string(), number,
                     name.extension().string());
}

// Copies to `to`, which must not exist. Stops at the first thing that can't be
// copied. Not fs::copy, so that no error can go unnoticed: what was copied may
// be deleted next.
std::error_code CopyTree(const fs::path &from, const fs::path &to) {
  std::error_code error;
  const fs::file_status status = fs::symlink_status(from, error);
  if (error) {
    return error;
  }
  if (fs::is_symlink(status)) {
    fs::copy_symlink(from, to, error);
    return error;
  }
  if (fs::is_regular_file(status)) {
    fs::copy_file(from, to, fs::copy_options::none, error);
  } else if (fs::is_directory(status)) {
    if (!fs::create_directory(to, error) && !error) {
      return std::make_error_code(std::errc::file_exists);
    }
    for (fs::directory_iterator it(from, error), end; !error && it != end;
         it.increment(error)) {
      if (const auto inner = CopyTree(it->path(), to / it->path().filename())) {
        return inner;
      }
    }
    if (!error) { // last, as it may not allow adding files
      fs::permissions(to, status.permissions(), error);
    }
  } else {
    return std::make_error_code(std::errc::not_supported); // e.g. a device
  }
  if (!error) {
    std::error_code ignored; // nice to have
    fs::last_write_time(to, fs::last_write_time(from, ignored), ignored);
  }
  return error;
}

// The same, but leaves nothing there if it fails.
std::error_code CopyTo(const fs::path &from, const fs::path &to) {
  if (Exists(to)) {
    return std::make_error_code(std::errc::file_exists);
  }
  const std::error_code error = CopyTree(from, to);
  if (error && error != std::errc::file_exists) { // then it isn't ours
    std::error_code ignored;
    fs::remove_all(to, ignored);
  }
  return error;
}

// For the trash's notes: as in a URL.
std::string PercentEncode(const std::string &text) {
  std::string out;
  for (const char c : text) {
    const bool plain = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                       (c >= '0' && c <= '9') || c == '/' || c == '-' ||
                       c == '_' || c == '.' || c == '~';
    out += plain ? std::string(1, c)
                 : std::format("%{:02X}", static_cast<unsigned char>(c));
  }
  return out;
}

// Writes a new file. Fails if it exists.
std::error_code WriteNewFile(const fs::path &path, const std::string &text) {
  const int fd =
      open(path.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
  if (fd < 0) {
    return LastError();
  }
  std::error_code error;
  errno = EIO; // for a write that only did a part
  if (write(fd, text.data(), text.size()) !=
      static_cast<ssize_t>(text.size())) {
    error = LastError();
  }
  close(fd);
  if (error) {
    unlink(path.c_str());
  }
  return error;
}

} // namespace

bool IsInside(const fs::path &path, const fs::path &folder) {
  return std::ranges::mismatch(folder, path).in1 == folder.end();
}

// ---- Names -----------------------------------------------------------------

bool IsFileName(const std::string &name) {
  return !name.empty() && name != "." && name != ".." &&
         name.find('/') == std::string::npos;
}

Result MakeFolder(const fs::path &parent, const std::string &name) {
  const fs::path path = parent / name;
  std::error_code error;
  if (!fs::create_directory(path, error)) {
    return Fail(error ? error : std::make_error_code(std::errc::file_exists));
  }
  return path;
}

Result Rename(const fs::path &path, const std::string &name) {
  const fs::path to = path.parent_path() / name;
  if (to == path) {
    return path;
  }
  if (const auto error = RenameNoReplace(path, to)) {
    return Fail(error);
  }
  return to;
}

// ---- Copying and moving ----------------------------------------------------

Result CopyInto(const fs::path &path, const fs::path &folder) {
  std::error_code error;
  // As they really are: there may be links on the way.
  const fs::path source =
      fs::canonical(path.parent_path(), error) / path.filename();
  const fs::path target = fs::canonical(folder, error);
  if (error) {
    return Fail(error);
  }
  if (IsInside(target, source)) {
    return std::unexpected("A folder can't be copied into itself.");
  }
  fs::path to;
  int number = 1;
  do {
    to = folder / NumberName(path.filename(), number++);
  } while (Exists(to));
  if (const auto copy_error = CopyTo(path, to)) {
    return Fail(copy_error);
  }
  return to;
}

Result MoveInto(const fs::path &path, const fs::path &folder) {
  const fs::path to = folder / path.filename();
  if (to == path) {
    return path;
  }
  if (IsInside(folder, path)) {
    return std::unexpected("A folder can't be moved into itself.");
  }
  std::error_code error = RenameNoReplace(path, to);
  if (error == std::errc::cross_device_link) {
    error = CopyTo(path, to);
    if (!error) {
      fs::remove_all(path, error); // all of it is there now
    }
  }
  if (error) {
    return Fail(error);
  }
  return to;
}

// ---- Deleting --------------------------------------------------------------

fs::path GetTrashFolder() {
  const char *data = std::getenv("XDG_DATA_HOME");
  if (data && data[0] == '/') {
    return fs::path(data) / "Trash" / "files";
  }
  const char *home = std::getenv("HOME");
  return fs::path(home ? home : "/") / ".local/share/Trash/files";
}

Result Trash(const fs::path &path) {
  const fs::path files = GetTrashFolder();
  const fs::path notes = files.parent_path() / "info";
  std::error_code error;
  if (fs::create_directories(files.parent_path(), error)) {
    fs::permissions(files.parent_path(), fs::perms::owner_all, error);
  }
  if (!error) {
    fs::create_directories(files, error);
  }
  if (!error) {
    fs::create_directories(notes, error);
  }
  if (error) {
    return Fail(error);
  }

  const std::time_t now = std::time(nullptr);
  std::tm local{};
  localtime_r(&now, &local);
  char date[32] = "";
  std::strftime(date, sizeof(date), "%Y-%m-%dT%H:%M:%S", &local);
  const std::string note =
      std::format("[Trash Info]\nPath={}\nDeletionDate={}\n",
                  PercentEncode(path.string()), date);

  // The note reserves the name.
  for (int number = 1;; ++number) {
    const std::string name = NumberName(path.filename(), number);
    const fs::path note_path = notes / (name + ".trashinfo");
    error = WriteNewFile(note_path, note);
    if (error == std::errc::file_exists) {
      continue;
    }
    if (error) {
      return Fail(error);
    }
    error = RenameNoReplace(path, files / name);
    if (!error) {
      return files / name;
    }
    unlink(note_path.c_str());
    if (error == std::errc::cross_device_link) {
      return std::unexpected(
          "The trash is on another disk. Use Delete Permanently instead.");
    }
    if (error != std::errc::file_exists) {
      return Fail(error);
    }
  }
}

Result Delete(const fs::path &path) {
  std::error_code error;
  fs::remove_all(path, error);
  if (error) {
    return Fail(error);
  }
  return path;
}

} // namespace Fileman
