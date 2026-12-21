#include "properties_dialog.h"

#include "draw/theme.h"
#include "folder.h"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cstdint>
#include <cstring>
#include <format>
#include <functional>
#include <system_error>
#include <utility>

#include <grp.h>
#include <pwd.h>
#include <sys/stat.h>

namespace Fileman {

namespace fs = std::filesystem;
namespace Controls = NC::Winland::Draw::Controls;

namespace {

constexpr int kSpace = 12;     // around the rows
constexpr int kNameGap = 10;   // between a name and its value
constexpr int kMinWidth = 200; // of the values

// E.g. "1,234,567".
std::string GroupDigits(std::uintmax_t number) {
  std::string digits = std::to_string(number);
  for (std::size_t i = digits.size(); i > 3; i -= 3) {
    digits.insert(i - 3, ",");
  }
  return digits;
}

// What the stat says the file is, e.g. "Folder" or "TXT File".
std::string DescribeType(const fs::path &path, const struct stat &info) {
  if (S_ISDIR(info.st_mode)) {
    return "Folder";
  }
  if (S_ISFIFO(info.st_mode)) {
    return "Named Pipe";
  }
  if (S_ISSOCK(info.st_mode)) {
    return "Socket";
  }
  if (S_ISCHR(info.st_mode) || S_ISBLK(info.st_mode)) {
    return "Device";
  }
  if (info.st_mode & 0111) {
    return "Program";
  }
  std::string extension = path.extension().string();
  if (extension.size() <= 1) {
    return "File";
  }
  extension.erase(0, 1); // the dot
  std::ranges::transform(extension, extension.begin(), [](unsigned char c) {
    return static_cast<char>(std::toupper(c));
  });
  return Shorten(extension) + " File";
}

// E.g. "rw-r--r-- (644)".
std::string DescribePermissions(mode_t mode) {
  std::string text;
  constexpr const char *kLetters = "rwx";
  for (int bit = 8; bit >= 0; --bit) {
    text += (mode & (1u << bit)) ? kLetters[(8 - bit) % 3] : '-';
  }
  return std::format("{} ({:03o})", text, mode & 0777);
}

std::string GetUserName(uid_t uid) {
  const passwd *user = getpwuid(uid);
  return user ? user->pw_name : std::to_string(uid);
}

std::string GetGroupName(gid_t gid) {
  const group *found = getgrgid(gid);
  return found ? found->gr_name : std::to_string(gid);
}

// E.g. "3 folders, 12 files"; what is hidden counts too.
std::string DescribeContents(const fs::path &folder) {
  std::error_code error;
  std::uintmax_t folders = 0, files = 0;
  for (fs::directory_iterator it(folder, error), end; !error && it != end;
       it.increment(error)) {
    ++(it->is_directory(error) ? folders : files);
  }
  if (error) {
    return "Can't be read";
  }
  const auto count = [](std::uintmax_t n, const char *one, const char *many) {
    return std::format("{} {}", GroupDigits(n), n == 1 ? one : many);
  };
  return count(folders, "folder", "folders") + ", " +
         count(files, "file", "files");
}

} // namespace

PropertiesDialog::PropertiesDialog(
    const fs::path &path, std::shared_ptr<NC::Winland::Draw::Text::Font> font)
    : Dialog(Shorten(path.filename().string()) + " Properties",
             std::move(font)) {
  AddRow("Name:", Shorten(path.filename().string()));

  struct stat link_info;
  if (lstat(path.c_str(), &link_info) != 0) {
    const int error = errno;
    AddRow("Location:", Shorten(path.parent_path().string()));
    AddLine();
    AddRow("Error:", std::strerror(error));
  } else {
    // A link is described by what it leads to, unless that is gone.
    const bool is_link = S_ISLNK(link_info.st_mode);
    struct stat info = link_info;
    const bool broken = is_link && stat(path.c_str(), &info) != 0;
    if (broken) {
      info = link_info;
    }
    std::string type = DescribeType(path, info);
    if (is_link) {
      type = broken ? "Link (broken)" : "Link to " + type;
    }
    AddRow("Type:", std::move(type));
    AddRow("Location:", Shorten(path.parent_path().string()));
    if (is_link) {
      std::error_code read_error;
      const fs::path target = fs::read_symlink(path, read_error);
      AddRow("Target:", read_error ? "Can't be read" : Shorten(target.string()));
    }
    if (S_ISDIR(info.st_mode)) {
      AddRow("Contains:", DescribeContents(path));
    } else if (S_ISREG(info.st_mode)) {
      const auto size = static_cast<std::uintmax_t>(info.st_size);
      AddRow("Size:", size < 1024 ? FormatSize(size)
                                  : std::format("{} ({} bytes)",
                                                FormatSize(size),
                                                GroupDigits(size)));
    }
    AddLine();
    AddRow("Modified:", FormatTime(info.st_mtime));
    AddRow("Accessed:", FormatTime(info.st_atime));
    AddLine();
    AddRow("Owner:", GetUserName(info.st_uid));
    AddRow("Group:", GetGroupName(info.st_gid));
    AddRow("Permissions:", DescribePermissions(info.st_mode));
  }

  Layout();
  ok_.SetText("OK");
  ok_.SetOnClick(std::bind_front(&PropertiesDialog::Close, this));
  SetDefaultButton(ok_);
}

void PropertiesDialog::AddRow(std::string name, std::string value) {
  rows_.push_back({.name = std::make_unique<Label>(std::move(name)),
                   .value = std::make_unique<Label>(std::move(value))});
}

void PropertiesDialog::AddLine() {
  auto line = std::make_unique<Label>(); // empty: a line
  line->SetBackground(&NC::Winland::Draw::Theme::line);
  rows_.push_back({.line = std::move(line)});
}

void PropertiesDialog::Layout() {
  // The names in a column as wide as the widest, and the values after them.
  int name_width = 0;
  int value_width = kMinWidth;
  for (const Row &row : rows_) {
    if (row.name) {
      row.name->SetFont(GetFont());
      row.name->SizeToText();
      row.value->SetFont(GetFont());
      row.value->SizeToText();
      name_width = std::max<int>(name_width, row.name->GetSize().width);
      value_width = std::max<int>(value_width, row.value->GetSize().width);
    }
  }
  const int value_x = kSpace + name_width + kNameGap;
  const int width = value_x + value_width + kSpace;
  const int row_height = GetLineHeight() + 4;

  int y = kSpace;
  for (const Row &row : rows_) {
    if (row.line) {
      y += kGap;
      Add(*row.line,
          Controls::MakeRect(kSpace, y, width - 2 * kSpace, 1));
      y += 1 + kGap;
      continue;
    }
    Add(*row.name, Controls::MakeRect(kSpace, y, name_width, row_height));
    Add(*row.value, Controls::MakeRect(value_x, y, value_width, row_height));
    y += row_height;
  }
  y += kSpace;
  Add(ok_, Controls::MakeRect(width - kSpace - kButtonWidth, y, kButtonWidth,
                              kButtonHeight));
  SetClientSize(Controls::MakeSize(width, y + kButtonHeight + kSpace));
}

} // namespace Fileman
