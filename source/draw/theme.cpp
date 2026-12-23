#include "theme.h"

#include <charconv>
#include <cstdint>
#include <fstream>
#include <optional>
#include <print>
#include <string_view>
#include <system_error>
#include <utility>

namespace NC::Winland::Draw {
namespace {

struct ColorEntry {
  std::string_view name;
  ThemeColor color;
};

constexpr ColorEntry kColors[] = {
    {"desktop", &Theme::desktop},
    {"desktop_text", &Theme::desktop_text},
    {"line", &Theme::line},
    {"window", &Theme::window},
    {"workspace", &Theme::workspace},
    {"face", &Theme::face},
    {"bevel_light", &Theme::bevel_light},
    {"bevel_dark", &Theme::bevel_dark},
    {"scroll_track", &Theme::scroll_track},
    {"text", &Theme::text},
    {"disabled_text", &Theme::disabled_text},
    {"selection", &Theme::selection},
    {"selection_text", &Theme::selection_text},
    {"active_caption", &Theme::active_caption},
    {"active_caption_text", &Theme::active_caption_text},
    {"inactive_caption", &Theme::inactive_caption},
    {"inactive_caption_text", &Theme::inactive_caption_text},
    {"menu_shadow", &Theme::menu_shadow},
};

struct FontEntry {
  std::string_view name;
  std::string Theme::*path;
};

constexpr FontEntry kFonts[] = {
    {"font", &Theme::font},
    {"light_font", &Theme::light_font},
};

struct OptionEntry {
  std::string_view name;
  bool Theme::*option;
};

constexpr OptionEntry kOptions[] = {
    {"drag_full_windows", &Theme::drag_full_windows},
};

struct ModeEntry {
  std::string_view name;
  WallpaperMode mode;
};

constexpr ModeEntry kModes[] = {{"center", WallpaperMode::kCenter},
                                {"tile", WallpaperMode::kTile},
                                {"stretch", WallpaperMode::kStretch},
                                {"fill", WallpaperMode::kFill},
                                {"fill_uncut", WallpaperMode::kFillUncut}};

Theme &Current() {
  static Theme theme;
  return theme;
}

std::string_view Trim(std::string_view s) {
  constexpr std::string_view kSpace = " \t\r";
  const std::size_t begin = s.find_first_not_of(kSpace);
  if (begin == std::string_view::npos) {
    return {};
  }
  return s.substr(begin, s.find_last_not_of(kSpace) - begin + 1);
}

// "#rrggbb"
std::optional<Color> ParseColor(std::string_view s) {
  if (s.size() != 7 || s.front() != '#') {
    return std::nullopt;
  }
  std::uint32_t rgb = 0;
  const char *end = s.data() + s.size();
  const auto result = std::from_chars(s.data() + 1, end, rgb, 16);
  if (result.ec != std::errc{} || result.ptr != end) {
    return std::nullopt;
  }
  return RGB8(static_cast<std::uint8_t>(rgb >> 16),
              static_cast<std::uint8_t>(rgb >> 8),
              static_cast<std::uint8_t>(rgb));
}

bool ApplyColor(Theme &theme, std::string_view name, std::string_view value) {
  const auto color = ParseColor(value);
  return color && theme.SetColor(name, *color);
}

bool ApplyWallpaperMode(Theme &theme, std::string_view value) {
  for (const ModeEntry &entry : kModes) {
    if (entry.name == value) {
      theme.wallpaper_mode = entry.mode;
      return true;
    }
  }
  return false;
}

bool ApplyOption(Theme &theme, std::string_view name, std::string_view value) {
  return (value == "yes" || value == "no") &&
         theme.SetOption(name, value == "yes");
}

// "name = value". False if it isn't that, there is nothing of that name, or
// the value is wrong for it.
bool ApplyLine(Theme &theme, std::string_view line) {
  const std::size_t equals = line.find('=');
  if (equals == std::string_view::npos) {
    return false;
  }
  const std::string_view name = Trim(line.substr(0, equals));
  const std::string_view value = Trim(line.substr(equals + 1));
  if (name == "wallpaper") {
    theme.wallpaper = Util::GetResourcePath(std::string(value));
    return true;
  }
  if (name == "wallpaper_mode") {
    return ApplyWallpaperMode(theme, value);
  }
  return (!value.empty() &&
          theme.SetFont(name, Util::GetResourcePath(std::string(value)))) ||
         ApplyOption(theme, name, value) || ApplyColor(theme, name, value);
}

} // namespace

const Theme &Theme::Get() { return Current(); }

void Theme::Set(Theme theme) { Current() = std::move(theme); }

std::vector<Theme::NamedColor> Theme::GetColors() const {
  std::vector<NamedColor> colors;
  for (const ColorEntry &entry : kColors) {
    colors.push_back({entry.name, this->*entry.color});
  }
  return colors;
}

bool Theme::SetColor(std::string_view name, Color const &color) {
  for (const ColorEntry &entry : kColors) {
    if (entry.name == name) {
      this->*entry.color = color;
      return true;
    }
  }
  return false;
}

std::vector<Theme::NamedFont> Theme::GetFonts() const {
  std::vector<NamedFont> fonts;
  for (const FontEntry &entry : kFonts) {
    fonts.push_back({entry.name, this->*entry.path});
  }
  return fonts;
}

bool Theme::SetFont(std::string_view name, std::string path) {
  for (const FontEntry &entry : kFonts) {
    if (entry.name == name) {
      this->*entry.path = std::move(path);
      return true;
    }
  }
  return false;
}

std::vector<Theme::NamedOption> Theme::GetOptions() const {
  std::vector<NamedOption> options;
  for (const OptionEntry &entry : kOptions) {
    options.push_back({entry.name, this->*entry.option});
  }
  return options;
}

bool Theme::SetOption(std::string_view name, bool enabled) {
  for (const OptionEntry &entry : kOptions) {
    if (entry.name == name) {
      this->*entry.option = enabled;
      return true;
    }
  }
  return false;
}

bool Theme::Load(const std::string &path) {
  std::ifstream file(path);
  if (!file) {
    std::println(stderr, "can't read theme {}, keeping the current one", path);
    return false;
  }
  Theme theme; // what the file leaves out goes back to the default
  std::string text;
  for (int number = 1; std::getline(file, text); ++number) {
    const std::string_view line = Trim(text);
    if (line.empty() || line.front() == ';') {
      continue;
    }
    if (!ApplyLine(theme, line)) {
      std::println(stderr, "{}:{}: not a theme setting: {}", path, number,
                   line);
    }
  }
  Set(std::move(theme));
  return true;
}

} // namespace NC::Winland::Draw
