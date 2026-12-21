#include "programs.h"

#include "app/launch.h"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <set>
#include <string_view>

#include <strings.h>

namespace Progman {
namespace {

namespace fs = std::filesystem;

// ---- Groups ----------------------------------------------------------------

// Which group a program goes in: the first with a category the program has.
// Icons are the same for a whole group until programs can show their own.
struct Category {
  std::string_view name; // as in the file's Categories
  std::string_view group;
  std::string_view icon;
};

constexpr std::string_view kMainGroup = "Main";
constexpr std::string_view kMainIcon = "PROGM002.PNG";

constexpr Category kCategories[] = {
    {"TerminalEmulator", kMainGroup, "PROGM005.PNG"},
    {"Game", "Games", "PROGM003.PNG"},
    {"Development", "Development", "PROGM017.PNG"},
    {"Graphics", "Graphics", "PROGM024.PNG"},
    {"AudioVideo", "Multimedia", "PROGM019.PNG"},
    {"Audio", "Multimedia", "PROGM019.PNG"},
    {"Video", "Multimedia", "PROGM019.PNG"},
    {"Network", "Internet", "PROGM026.PNG"},
    {"Office", "Office", "PROGM031.PNG"},
    {"Utility", "Accessories", "PROGM011.PNG"},
};

// The order of the groups.
constexpr std::string_view kGroups[] = {
    kMainGroup, "Accessories", "Internet", "Multimedia",
    "Graphics", "Office",      "Games",    "Development",
};

// ---- .desktop files --------------------------------------------------------

struct DesktopEntry {
  std::string name, exec, type, categories;
  bool terminal = false; // runs in a terminal
  bool hidden = false;   // not for menus, deleted, or for other desktops only
};

std::string_view Trim(std::string_view s) {
  const auto first = s.find_first_not_of(" \t\r");
  if (first == std::string_view::npos) {
    return {};
  }
  return s.substr(first, s.find_last_not_of(" \t\r") - first + 1);
}

// Resolves the escapes of string values: \s \n \t \r and \\.
std::string Unescape(std::string_view value) {
  std::string out;
  for (std::size_t i = 0; i < value.size(); ++i) {
    if (value[i] != '\\' || i + 1 == value.size()) {
      out += value[i];
      continue;
    }
    switch (value[++i]) {
    case 's':
      out += ' ';
      break;
    case 'n':
      out += '\n';
      break;
    case 't':
      out += '\t';
      break;
    case 'r':
      out += '\r';
      break;
    case '\\':
      out += '\\';
      break;
    default: // unknown: keep it as it is
      out += '\\';
      out += value[i];
      break;
    }
  }
  return out;
}

std::optional<DesktopEntry> ParseDesktopFile(const fs::path &path) {
  std::ifstream file(path);
  if (!file) {
    return std::nullopt;
  }

  DesktopEntry entry;
  bool in_entry = false;
  for (std::string line; std::getline(file, line);) {
    const std::string_view text = Trim(line);
    if (text.starts_with('[')) {
      in_entry = text == "[Desktop Entry]";
      continue;
    }
    const auto equals = text.find('=');
    if (!in_entry || text.starts_with('#') || equals == text.npos) {
      continue;
    }
    // Translations ("Name[de]") are other keys, and so ignored.
    const std::string_view key = Trim(text.substr(0, equals));
    const std::string_view value = Trim(text.substr(equals + 1));

    if (key == "Name") {
      entry.name = Unescape(value);
    } else if (key == "Exec") {
      entry.exec = Unescape(value);
    } else if (key == "Type") {
      entry.type = value;
    } else if (key == "Categories") {
      entry.categories = value;
    } else if (key == "Terminal") {
      entry.terminal = value == "true";
    } else if (key == "NoDisplay" || key == "Hidden") {
      entry.hidden = entry.hidden || value == "true";
    } else if (key == "OnlyShowIn") {
      entry.hidden = entry.hidden || !value.empty();
    }
  }
  return entry;
}

// Takes the field codes (%f, %U, ...: files to open, which we never have)
// out of an Exec value. What is left is fit for a shell: the quoting rules
// of Exec are a subset of its own.
std::string ToCommand(std::string_view exec) {
  std::string out;
  for (std::size_t i = 0; i < exec.size(); ++i) {
    if (exec[i] != '%') {
      out += exec[i];
    } else if (++i < exec.size() && exec[i] == '%') {
      out += '%';
    }
  }
  return std::string(Trim(out));
}

// True if `name` is in the semicolon-separated `list`.
bool HasCategory(std::string_view list, std::string_view name) {
  while (!list.empty()) {
    const auto end = list.find(';');
    if (Trim(list.substr(0, end)) == name) {
      return true;
    }
    if (end == list.npos) {
      break;
    }
    list.remove_prefix(end + 1);
  }
  return false;
}

// Where .desktop files are, most important first.
std::vector<fs::path> ApplicationDirs() {
  const auto env = [](const char *name) {
    const char *value = std::getenv(name);
    return std::string(value ? value : "");
  };

  std::vector<fs::path> dirs;
  if (const std::string data = env("XDG_DATA_HOME"); !data.empty()) {
    dirs.push_back(fs::path(data) / "applications");
  } else if (const std::string home = env("HOME"); !home.empty()) {
    dirs.push_back(fs::path(home) / ".local/share/applications");
  }

  std::string system = env("XDG_DATA_DIRS");
  if (system.empty()) {
    system = "/usr/local/share:/usr/share";
  }
  for (std::size_t start = 0; start <= system.size();) {
    const auto end = std::min(system.find(':', start), system.size());
    if (end > start) {
      dirs.push_back(fs::path(system.substr(start, end - start)) /
                     "applications");
    }
    start = end + 1;
  }
  return dirs;
}

} // namespace

std::vector<ProgramList> LoadInstalledPrograms() {
  std::vector<ProgramList> groups;
  for (const std::string_view title : kGroups) {
    groups.push_back({std::string(title), {}});
  }

  // Files are known by their path inside the directory; one in an earlier
  // directory replaces (or, if hidden, removes) those in later ones.
  std::set<std::string> seen;
  for (const fs::path &dir : ApplicationDirs()) {
    std::error_code error; // e.g. there is no such directory: skip it
    fs::recursive_directory_iterator it(
        dir, fs::directory_options::skip_permission_denied, error);
    for (; !error && it != fs::recursive_directory_iterator();
         it.increment(error)) {
      const fs::path &path = it->path();
      if (path.extension() != ".desktop" ||
          !seen.insert(path.lexically_relative(dir).string()).second) {
        continue;
      }
      const auto entry = ParseDesktopFile(path);
      if (!entry || entry->hidden || entry->type != "Application" ||
          entry->name.empty() || entry->exec.empty()) {
        continue;
      }

      std::string_view group = kMainGroup, icon = kMainIcon;
      for (const Category &category : kCategories) {
        if (HasCategory(entry->categories, category.name)) {
          group = category.group;
          icon = category.icon;
          break;
        }
      }
      std::string command = ToCommand(entry->exec);
      if (entry->terminal) {
        command = "${TERMINAL:-kitty} -e " + command;
      }
      std::ranges::find(groups, group, &ProgramList::title)
          ->programs.push_back(
              {entry->name, std::move(command), std::string(icon)});
    }
  }

  std::erase_if(groups, [](const ProgramList &group) {
    return group.programs.empty() && group.title != kMainGroup;
  });
  for (ProgramList &group : groups) {
    std::ranges::sort(group.programs, [](const Program &a, const Program &b) {
      return strcasecmp(a.name.c_str(), b.name.c_str()) < 0;
    });
  }
  return groups;
}

void Launch(const Program &program) {
  // Not in our own directory.
  const char *home = std::getenv("HOME");
  NC::Winland::App::Launch({"/bin/sh", "-c", program.command},
                           home ? home : "");
}

} // namespace Progman
