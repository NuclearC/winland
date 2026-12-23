#ifndef WINLAND_DRAW_THEME_H_
#define WINLAND_DRAW_THEME_H_

#include "draw/canvas.h"
#include "util/resources.h"

#include <string>
#include <string_view>
#include <vector>

namespace NC::Winland::Draw {

// How the desktop's wallpaper covers the screen.
enum class WallpaperMode {
  kCenter,   // once, at its own size
  kTile,     // repeated, from the top-left corner
  kStretch,  // scaled to the screen's size, whatever that does to its shape
  kFill,     // scaled to cover the screen, keeping its shape; cuts edges off
  kFillUncut // scaled to fill the screen either vertically or horizontally
};

// Every colour on screen, the fonts and the wallpaper, in one place, the same
// for the whole program. It can change while the program runs: read colours
// with Get() when drawing rather than keeping them; a ThemeColor says which one
// to use. After changing it, redraw everything (Control::RequestRedrawAll).
//
//   Theme::Load(Util::GetResourcePath("./resources/theme.ini"));
//   cv.FillRect(Theme::Get().face, bounds);
//
// The values here are the defaults, used for whatever the file leaves out.
// A new colour or font needs a member here and its name in theme.cpp.
struct Theme {
  // ---- Desktop -------------------------------------------------------------

  Color desktop = RGB8(0, 0x80, 0x80);
  Color desktop_text = RGB8(0xff, 0xff, 0xff); // labels of the icons on it
  // Path of a picture (PNG, JPEG, ...), drawn over `desktop`; empty for none.
  std::string wallpaper;
  WallpaperMode wallpaper_mode = WallpaperMode::kCenter;

  // ---- Fonts ---------------------------------------------------------------

  // Paths of font files with sizes of their own, such as .fon; the first size
  // is used. Controls::ThemeFonts loads them.
  std::string font = Util::GetResourcePath("./resources/fonts/vgasys.fon");
  std::string light_font = // inside windows, and of icons
      Util::GetResourcePath("./resources/fonts/sserife.fon");

  // ---- Controls ------------------------------------------------------------

  Color line = RGB8(0, 0, 0); // outlines and separators

  // Behind content: client areas, menus, menu bars.
  Color window = RGB8(0xff, 0xff, 0xff);

  // Behind the windows inside a program's window (MDI).
  Color workspace = RGB8(0x80, 0x80, 0x80);

  // Raised parts: buttons, window borders.
  Color face = RGB8(0xc0, 0xc0, 0xc0);
  Color bevel_light = RGB8(0xff, 0xff, 0xff);
  Color bevel_dark = RGB8(0x80, 0x80, 0x80);

  Color scroll_track = RGB8(0xe0, 0xe0, 0xe0); // of a scroll bar

  Color text = RGB8(0, 0, 0);
  Color disabled_text = RGB8(0x80, 0x80, 0x80);

  // Highlighted menu entries, selected icons.
  Color selection = RGB8(0, 0, 0x80);
  Color selection_text = RGB8(0xff, 0xff, 0xff);

  Color active_caption = RGB8(0, 0, 0x80);
  Color active_caption_text = RGB8(0xff, 0xff, 0xff);
  Color inactive_caption = RGB8(0xc0, 0xc0, 0xc0);
  Color inactive_caption_text = RGB8(0, 0, 0);

  Color menu_shadow = RGB8(0, 0, 0);

  // What text is drawn in: `text`, unless it is disabled or selected.
  Color const &GetTextColor(bool enabled, bool selected = false) const {
    return !enabled ? disabled_text : selected ? selection_text : text;
  }

  // ---- Behaviour -----------------------------------------------------------

  // Whether windows are drawn while the user moves or resizes them. If not,
  // only an outline follows the pointer, and the window at the end.
  bool drag_full_windows = true;

  // ---- The program's theme -------------------------------------------------

  static const Theme &Get();
  static void Set(Theme theme);

  // Reads the theme from a file with lines like "face = #c0c0c0", named as
  // the members above (wallpaper_mode is center, tile, stretch, fill or
  // fill_uncut; drag_full_windows is yes or no). Paths are as for
  // Util::GetResourcePath, and kept in full. Lines starting with
  // ';' are comments. Lines that make no sense are reported on stderr and
  // skipped. Returns false if the file can't be read, which leaves the theme
  // as it was.
  static bool Load(const std::string &path);

  // ---- Colours by name -----------------------------------------------------

  struct NamedColor {
    std::string_view name; // as the members above; zero-terminated
    Color color;
  };
  std::vector<NamedColor> GetColors() const;
  // False if there is none of that name.
  bool SetColor(std::string_view name, Color const &color);

  // ---- Fonts by name -------------------------------------------------------

  struct NamedFont {
    std::string_view name; // as the members above; zero-terminated
    std::string path;
  };
  std::vector<NamedFont> GetFonts() const;
  // False if there is none of that name.
  bool SetFont(std::string_view name, std::string path);

  // ---- Options by name -----------------------------------------------------

  struct NamedOption {
    std::string_view name; // as the members above; zero-terminated
    bool enabled;
  };
  std::vector<NamedOption> GetOptions() const;
  // False if there is none of that name.
  bool SetOption(std::string_view name, bool enabled);
};

// One of the theme's colours, e.g. &Theme::text. The colour itself is
// Theme::Get().*color.
using ThemeColor = Color Theme::*;

} // namespace NC::Winland::Draw

#endif
