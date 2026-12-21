#include "folder.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <ctime>
#include <format>
#include <fstream>
#include <string_view>
#include <system_error>
#include <utility>

#include <fcntl.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

namespace Fileman {
namespace {

namespace fs = std::filesystem;

// Whether the file starts as programs and scripts do. Many others are marked
// executable too, e.g. everything on some USB sticks.
bool StartsLikeProgram(const fs::path &path) {
  std::ifstream file(path, std::ios::binary);
  std::array<char, 4> start{};
  file.read(start.data(), start.size());
  const std::string_view read(start.data(),
                              static_cast<std::size_t>(file.gcount()));
  return read == "\x7f"
                 "ELF" ||
         read.starts_with("#!");
}

Entry MakeEntry(const fs::path &path) {
  Entry entry{.path = path, .name = path.filename().string()};
  struct stat info;
  if (stat(path.c_str(), &info) != 0 && lstat(path.c_str(), &info) != 0) {
    return entry; // gone already, or unreadable
  }
  entry.is_folder = S_ISDIR(info.st_mode);
  entry.modified = info.st_mtime;
  if (S_ISREG(info.st_mode)) { // reading others, e.g. pipes, may wait forever
    entry.size = static_cast<std::uintmax_t>(info.st_size);
    entry.is_program = (info.st_mode & 0111) &&
                       access(path.c_str(), X_OK) == 0 &&
                       StartsLikeProgram(path);
  }
  return entry;
}

bool IsNameBefore(const Entry &a, const Entry &b) {
  const int order = strcasecmp(a.name.c_str(), b.name.c_str());
  return order != 0 ? order < 0 : a.name < b.name;
}

void Sort(std::vector<Entry> &entries, SortBy sort_by) {
  std::ranges::sort(entries, [sort_by](const Entry &a, const Entry &b) {
    if (a.is_folder != b.is_folder) {
      return a.is_folder;
    }
    // The biggest and the newest first.
    if (sort_by == SortBy::kSize && a.size != b.size) {
      return a.size > b.size;
    }
    if (sort_by == SortBy::kDate && a.modified != b.modified) {
      return a.modified > b.modified;
    }
    return IsNameBefore(a, b);
  });
}

std::string FormatSize(std::uintmax_t size) {
  if (size < 1024) {
    return std::format("{} bytes", size);
  }
  double value = static_cast<double>(size) / 1024;
  std::size_t unit = 0;
  constexpr const char *kUnits[] = {"KB", "MB", "GB", "TB"};
  while (value >= 1024 && unit + 1 < std::size(kUnits)) {
    value /= 1024;
    ++unit;
  }
  return std::format("{:.1f} {}", value, kUnits[unit]);
}

std::string FormatTime(std::int64_t seconds) {
  const std::time_t time = seconds;
  std::tm local;
  char text[32] = "";
  if (localtime_r(&time, &local)) {
    std::strftime(text, sizeof(text), "%Y-%m-%d %H:%M", &local);
  }
  return text;
}

} // namespace

std::expected<std::vector<Entry>, std::string>
ReadFolder(const fs::path &folder, bool show_hidden, SortBy sort_by) {
  std::error_code error;
  std::vector<Entry> entries;
  for (fs::directory_iterator it(folder, error), end; !error && it != end;
       it.increment(error)) {
    if (show_hidden || !it->path().filename().string().starts_with('.')) {
      entries.push_back(MakeEntry(it->path()));
    }
  }
  if (error) {
    return std::unexpected(error.message());
  }
  Sort(entries, sort_by);
  return entries;
}

std::string Describe(const Entry &entry) {
  std::string text = Shorten(entry.name) + "    " +
                     (entry.is_folder ? "Folder" : FormatSize(entry.size));
  if (entry.modified != 0) {
    text += "    " + FormatTime(entry.modified);
  }
  return text;
}

std::string Shorten(const std::string &name) {
  constexpr std::size_t kMaxLength = 48; // bytes
  if (name.size() <= kMaxLength) {
    return name;
  }
  std::size_t end = kMaxLength;
  // Not in the middle of a UTF-8 character.
  while (end > 0 && (static_cast<unsigned char>(name[end]) & 0xc0) == 0x80) {
    --end;
  }
  return name.substr(0, end) + "...";
}

} // namespace Fileman
