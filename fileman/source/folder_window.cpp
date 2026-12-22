#include "folder_window.h"

#include "draw/controls/keys.h"
#include "draw/controls/small_icons.h"
#include "draw/theme.h"

#include <xkbcommon/xkbcommon-keysyms.h>

#include <algorithm>
#include <cstdlib>
#include <initializer_list>
#include <memory>
#include <system_error>
#include <utility>

namespace Fileman {

namespace fs = std::filesystem;
namespace Controls = NC::Winland::Draw::Controls;
using NC::Winland::Draw::Canvas;
using NC::Winland::Draw::Rectangle;
using NC::Winland::Draw::Theme;

namespace {

constexpr int kGap = 4; // around the controls in the bar at the top
constexpr int kUpWidth = 48;

// The list's columns, in this order.
enum Column : std::size_t { kNameColumn, kSizeColumn, kDateColumn };

// Without "..", double slashes, or one at the end.
fs::path Normalize(const fs::path &path) {
  const fs::path normal = path.lexically_normal();
  return normal.has_filename() || normal == normal.root_path()
             ? normal
             : normal.parent_path();
}

} // namespace

// ---- FolderView ------------------------------------------------------------

FolderView::FolderView(
    std::shared_ptr<NC::Winland::Draw::Text::Font> font,
    std::shared_ptr<NC::Winland::Draw::Text::Font> list_font,
    const ViewOptions &options, Callbacks callbacks)
    : callbacks_(std::move(callbacks)), options_(options), folder_("/") {
  up_.SetText("Up");
  up_.SetOnClick(std::bind_front(&FolderView::GoUp, this));
  address_.SetOnSubmit(std::bind_front(&FolderView::GoToAddress, this));

  list_.SetFont(std::move(list_font)); // the theme's updates replace it
  list_.SetOutlined(false);
  list_.SetColumns({
      {.title = "Name"},
      {.title = "Size", .align = Controls::CellAlign::kRight},
      {.title = "Modified"},
  });
  list_.SetOnColumnClick([this](std::size_t column) { SortByColumn(column); });
  list_.SetOnSelect([this](std::size_t) { callbacks_.changed(); });
  list_.SetOnOpen([this](std::size_t) { OpenSelected(); });
  list_.SetOnMenu(
      [this](Controls::Point cursor) { callbacks_.menu(true, cursor); });

  for (Control *control :
       std::initializer_list<Control *>{&up_, &address_, &list_}) {
    control->SetParent(this);
  }
  SetFont(std::move(font));
}

void FolderView::Layout() {
  for (FontControl *control :
       std::initializer_list<FontControl *>{&up_, &address_}) {
    control->SetFont(GetFont());
  }
  const int height =
      std::max<int>(address_.GetPreferredSize({}).height, GetLineHeight() + 8);
  const int address_x = kGap + kUpWidth + kGap;
  const auto size = GetSize();
  bar_height_ = height + 2 * kGap;
  up_.SetBounds(Controls::MakeRect(kGap, kGap, kUpWidth, height));
  address_.SetBounds(Controls::MakeRect(address_x, kGap,
                                        size.width - address_x - kGap, height));
  const Rectangle files = Controls::MakeRect(0, bar_height_ + 1, size.width,
                                             size.height - bar_height_ - 1);
  list_.SetBounds(files);
}

void FolderView::Draw(Canvas &cv) {
  const Theme &theme = Theme::Get();
  const Rectangle bounds = GetAbsoluteBounds();
  cv.FillRect(theme.window, bounds);
  cv.FillRect(theme.face, Controls::MakeRect(bounds.x, bounds.y, bounds.width,
                                             bar_height_));
  cv.FillRect(theme.line, Controls::MakeRect(bounds.x, bounds.y + bar_height_,
                                             bounds.width, 1));
}

// ---- Input -----------------------------------------------------------------

bool FolderView::OnButton(const Controls::Input &input) {
  if (!input.IsPress() || !input.IsRightButton() ||
      ToLocal(input.cursor).y <= bar_height_) {
    return false;
  }
  callbacks_.menu(false, input.cursor);
  return true;
}

bool FolderView::OnKey(const Controls::Input &input) {
  if (!IsTyping() || !input.IsKeyPress() ||
      input.args.key.keysym != XKB_KEY_Escape) {
    return false;
  }
  address_.SetText(folder_.string());
  FocusFiles();
  return true;
}

void FolderView::FocusFiles() { list_.Focus(); }

void FolderView::FocusAddress() {
  address_.SelectAll();
  address_.Focus();
}

// ---- The folder ------------------------------------------------------------

bool FolderView::Navigate(const fs::path &folder) {
  const fs::path to = Normalize(folder);
  auto entries = ReadFolder(to, options_.show_hidden, options_.sort_by);
  if (!entries) {
    callbacks_.error({"Can't open " + Shorten(to.string()), entries.error()});
    return false;
  }
  const fs::path from = std::exchange(folder_, to);
  entries_ = *std::move(entries);
  NoteFolderTime();
  address_.SetText(folder_.string());
  // Going up, the folder we were in.
  ShowEntries(from.parent_path() == folder_ || entries_.empty()
                  ? from
                  : entries_.front().path);
  FocusFiles();
  return true;
}

void FolderView::GoToAddress() {
  const std::string &text = address_.GetText();
  const char *home = std::getenv("HOME");
  if (home && (text == "~" || text.starts_with("~/"))) {
    Navigate(home + text.substr(1));
  } else if (!text.empty()) {
    Navigate(folder_ / text); // which is `text` if that is absolute
  }
}

void FolderView::GoUp() {
  if (folder_ != folder_.root_path()) {
    Navigate(folder_.parent_path());
  }
}

void FolderView::Refresh(const fs::path &select) {
  auto entries = ReadFolder(folder_, options_.show_hidden, options_.sort_by);
  if (!entries) {
    // It may have been deleted: go to what is left of the way to it. At worst
    // that is the root.
    std::error_code error;
    if (!fs::is_directory(folder_, error) && folder_ != folder_.root_path()) {
      fs::path parent = folder_.parent_path();
      while (!fs::is_directory(parent, error) && parent != parent.root_path()) {
        parent = parent.parent_path();
      }
      NoteFolderTime(); // so it isn't tried again every time if it fails
      Navigate(parent);
      return;
    }
    entries.emplace(); // not ours to read any more
  }
  NoteFolderTime();
  if (*entries == entries_ && select.empty()) {
    return;
  }
  const Entry *selected = GetSelected();
  const fs::path stay = selected ? selected->path : fs::path();
  entries_ = *std::move(entries);
  ShowEntries(select.empty() ? stay : select);
}

void FolderView::CheckForChanges() {
  std::error_code error;
  if (fs::last_write_time(folder_, error) != folder_time_) {
    Refresh();
  }
}

void FolderView::NoteFolderTime() {
  std::error_code error;
  folder_time_ = fs::last_write_time(folder_, error);
}

// ---- The files -------------------------------------------------------------

void FolderView::ShowEntries(const fs::path &select) {
  namespace SmallIcons = Controls::SmallIcons;
  std::vector<Controls::ListRow> rows;
  rows.reserve(entries_.size());
  for (const Entry &entry : entries_) {
    auto icon = entry.is_folder    ? SmallIcons::Folder()
                : entry.is_program ? SmallIcons::Program()
                                   : SmallIcons::Document();
    rows.push_back({
        std::make_shared<Controls::IconTextCell>(std::move(icon), entry.name),
        Controls::MakeTextCell(entry.is_folder ? "" : FormatSize(entry.size)),
        Controls::MakeTextCell(entry.modified ? FormatTime(entry.modified)
                                              : ""),
    });
  }
  list_.SetRows(std::move(rows));

  const auto it = std::ranges::find(entries_, select, &Entry::path);
  if (it != entries_.end()) {
    list_.SetSelected(static_cast<std::size_t>(it - entries_.begin()));
  }
  callbacks_.changed();
}

const Entry *FolderView::GetSelected() const {
  const auto selected = list_.GetSelected();
  return selected && *selected < entries_.size() ? &entries_[*selected]
                                                 : nullptr;
}

void FolderView::OpenSelected() {
  if (const Entry *selected = GetSelected()) {
    const Entry entry = *selected; // Navigate replaces them
    if (entry.is_folder) {
      Navigate(entry.path);
    } else {
      callbacks_.open_file(entry);
    }
  }
}

void FolderView::SortByColumn(std::size_t column) {
  ViewOptions options = options_;
  switch (column) {
  case kNameColumn:
    options.sort_by = SortBy::kName;
    break;
  case kSizeColumn:
    options.sort_by = SortBy::kSize;
    break;
  case kDateColumn:
    options.sort_by = SortBy::kDate;
    break;
  default:
    return;
  }
  SetOptions(options);
}

void FolderView::SetOptions(const ViewOptions &options) {
  const Entry *selected = GetSelected();
  const fs::path stay = selected ? selected->path : fs::path();
  options_ = options;
  if (auto entries =
          ReadFolder(folder_, options_.show_hidden, options_.sort_by)) {
    entries_ = *std::move(entries);
  }
  ShowEntries(stay);
  FocusFiles();
}

// ---- FolderWindow ----------------------------------------------------------

FolderWindow::FolderWindow(
    std::shared_ptr<NC::Winland::Draw::Text::Font> font,
    std::shared_ptr<NC::Winland::Draw::Text::Font> control_font,
    std::shared_ptr<NC::Winland::Draw::Text::Font> list_font,
    const ViewOptions &options,
                           FolderView::Callbacks callbacks)
    // No minimizing: windows are open, or gone.
    : frame_(Controls::FrameFlags(Controls::FrameFlag::kResizable) |
             Controls::FrameFlag::kMenu | Controls::FrameFlag::kMaximizeBox |
             Controls::FrameFlag::kMovable | Controls::FrameFlag::kChild),
      view_(std::move(control_font), std::move(list_font), options,
            callbacks) {
  frame_.SetFont(std::move(font));
  view_.SetParent(&frame_);
  frame_.SetOnLayoutChanged([this, changed = std::move(callbacks.changed)] {
    view_.SetBounds(
        Controls::MakeRect(frame_.GetClientOffset(), frame_.GetClientSize()));
    changed(); // it may have been maximized or restored
  });
}

} // namespace Fileman
