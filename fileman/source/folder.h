#ifndef FILEMAN_FOLDER_H_
#define FILEMAN_FOLDER_H_

#include <cstdint>
#include <expected>
#include <filesystem>
#include <string>
#include <vector>

namespace Fileman {

// A file or folder in the folder shown.
struct Entry {
  std::filesystem::path path;
  std::string name;
  bool is_folder = false;    // or a link to one
  bool is_program = false;   // may be run, and is something that can be
  std::uintmax_t size = 0;   // bytes; 0 for folders
  std::int64_t modified = 0; // seconds since 1970; 0 if unknown

  bool operator==(const Entry &) const = default;
};

enum class SortBy { kName, kSize, kDate };

// What is in the folder, folders first. Hidden files are those whose names
// start with a dot. Or else why it can't be read.
std::expected<std::vector<Entry>, std::string>
ReadFolder(const std::filesystem::path &folder, bool show_hidden,
           SortBy sort_by);

// E.g. "1.2 MB", or "312 bytes".
std::string FormatSize(std::uintmax_t size);
// Local time, e.g. "2026-12-20 14:03"; empty if it can't be.
std::string FormatTime(std::int64_t seconds);

// E.g. "report.txt    1.2 MB    2026-12-20 14:03".
std::string Describe(const Entry &entry);

// The name cut short, if it is too long for a message.
std::string Shorten(const std::string &name);

} // namespace Fileman

#endif
