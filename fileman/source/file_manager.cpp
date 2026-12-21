#include "file_manager.h"

#include "app/about_dialog.h"
#include "app/icons.h"
#include "app/launch.h"
#include "draw/theme.h"
#include "name_dialog.h"
#include "properties_dialog.h"

#include <xkbcommon/xkbcommon-keysyms.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <format>
#include <initializer_list>
#include <memory>
#include <system_error>
#include <utility>

namespace Fileman {

namespace fs = std::filesystem;
namespace App = NC::Winland::App;
namespace Controls = NC::Winland::Draw::Controls;
namespace KeyModifier = Controls::KeyModifier;
using NC::Winland::Draw::Canvas;
using NC::Winland::Draw::Rectangle;
using NC::Winland::Draw::Theme;

namespace {

constexpr int kMargin = 4; // beside the status line

constexpr std::uint32_t kWatchInterval = 1000; // msec
constexpr std::uint32_t kJobInterval = 100;

fs::path GetHome() {
  const char *home = std::getenv("HOME");
  return home && home[0] == '/' ? home : "/";
}

// For a menu, where `&` marks the mnemonic.
std::string EscapeMnemonic(const std::string &text) {
  std::string escaped;
  for (const char c : text) {
    escaped += c == '&' ? std::string("&&") : std::string(1, c);
  }
  return escaped;
}

} // namespace

FileManager::FileManager(App::Application &app, App::Window &window,
                         const fs::path &folder)
    : MainView(window, app.GetFont()), app_(app), window_(window),
      area_(GetMenuBar()),
      job_timer_(std::bind_front(&FileManager::CheckJob, this)),
      watch_timer_([this] {
        for (const auto &open : windows_) {
          open->GetView().CheckForChanges();
        }
      }) {
  area_.SetParent(this);
  area_.SetOnClose(std::bind_front(&FileManager::CloseWindow, this));
  area_.SetOnActiveChanged([this](Frame &, bool) { Update(); });
  status_.SetParent(this);
  BuildMenus();
  BuildContextMenus();

  OpenWindow(folder);
  watch_timer_.Start(kWatchInterval);
  window.SetOnCloseRequested(std::bind_front(&FileManager::Exit, this));
  // The status line's height depends on the control font, which may change
  // alone.
  app.SetOnThemeChanged([this] { OnResized(); });
}

// ---- Menus -----------------------------------------------------------------

void FileManager::BuildMenus() {
  const auto command = [this](void (FileManager::*method)()) {
    return std::bind_front(method, this);
  };

  // For those about the active window.
  const auto view_command = [this](void (FolderView::*method)()) {
    return [this, method] {
      if (FolderView *active = GetActiveView()) {
        (active->*method)();
      }
    };
  };

  Controls::Menu &file = AddMenu("&File");
  // Enter is up to the list.
  MenuItem &open = file.AddItem("&Open", command(&FileManager::OpenSelected));
  open.SetShortcutText("Enter");
  MenuItem &open_window = file.AddItem("Open in New &Window",
                                       command(&FileManager::OpenInNewWindow));
  MenuItem &terminal =
      file.AddItem("Open &Terminal Here", command(&FileManager::OpenTerminal));
  file.AddSeparator();
  MenuItem &new_folder =
      AddItem(file, "&New Folder...", {KeyModifier::kCtrl, XKB_KEY_n},
              command(&FileManager::AskNewFolder));
  MenuItem &rename = AddItem(file, "&Rename...", {0, XKB_KEY_F2},
                             command(&FileManager::AskRename));
  MenuItem &trash = AddItem(file, "&Move to Trash", {0, XKB_KEY_Delete},
                            command(&FileManager::TrashSelected));
  MenuItem &remove = AddItem(file, "&Delete Permanently...",
                             {KeyModifier::kShift, XKB_KEY_Delete},
                             command(&FileManager::AskDelete));
  file.AddSeparator();
  MenuItem &properties =
      AddItem(file, "Propert&ies...", {KeyModifier::kAlt, XKB_KEY_Return},
              command(&FileManager::ShowProperties));
  file.AddSeparator();
  file.AddItem("E&xit", command(&FileManager::Exit));

  Controls::Menu &edit = AddMenu("&Edit");
  MenuItem &cut = AddItem(edit, "Cu&t", {KeyModifier::kCtrl, XKB_KEY_x},
                          [this] { KeepForPaste(true); });
  MenuItem &copy = AddItem(edit, "&Copy", {KeyModifier::kCtrl, XKB_KEY_c},
                           [this] { KeepForPaste(false); });
  MenuItem &paste = AddItem(edit, "&Paste", {KeyModifier::kCtrl, XKB_KEY_v},
                            command(&FileManager::Paste));

  Controls::Menu &view = AddMenu("&View");
  const auto option = [this](auto change) {
    return [this, change] { ChangeOptions(change); };
  };
  const auto sort = [&option](SortBy sort_by) {
    return option([sort_by](ViewOptions &o) { o.sort_by = sort_by; });
  };
  name_item_ = &view.AddItem("Sort by &Name", sort(SortBy::kName));
  size_item_ = &view.AddItem("Sort by &Size", sort(SortBy::kSize));
  date_item_ = &view.AddItem("Sort by &Date", sort(SortBy::kDate));
  view.AddSeparator();
  hidden_item_ =
      &AddItem(view, "&Hidden Files", {KeyModifier::kCtrl, XKB_KEY_h},
               option([](ViewOptions &o) { o.show_hidden = !o.show_hidden; }));
  view.AddSeparator();
  AddItem(view, "&Refresh", {0, XKB_KEY_F5}, [this] { RefreshAll(); });

  Controls::Menu &go = AddMenu("&Go");
  MenuItem &up = AddItem(go, "&Up", {0, XKB_KEY_BackSpace},
                         view_command(&FolderView::GoUp));
  AddItem(go, "&Home", {KeyModifier::kAlt, XKB_KEY_Home},
          [this] { GoTo(GetHome()); });
  go.AddItem("&Trash", command(&FileManager::GoToTrash));
  go.AddSeparator();
  MenuItem &address = AddItem(go, "&Address", {KeyModifier::kCtrl, XKB_KEY_l},
                              view_command(&FolderView::FocusAddress));

  Controls::Menu &window = AddMenu("&Window");
  AddItem(window, "&New Window", {KeyModifier::kCtrl, XKB_KEY_t},
          command(&FileManager::NewWindow));
  window.AddSeparator();
  AddItem(window, "&Cascade", {KeyModifier::kShift, XKB_KEY_F5},
          std::bind_front(&App::MdiArea::Cascade, &area_));
  AddItem(window, "&Tile", {KeyModifier::kShift, XKB_KEY_F4},
          std::bind_front(&App::MdiArea::Tile, &area_));
  // The key is up to the area.
  window.AddItem("Ne&xt", std::bind_front(&App::MdiArea::ShowNext, &area_))
      .SetShortcutText("Ctrl+Tab");
  window_menu_ = &window;
  window_menu_start_ = window.GetItems().size();

  AddMenu("&Help").AddItem("&About File Manager...",
                           command(&FileManager::ShowAbout));

  view_items_ = {&terminal,    name_item_, size_item_, date_item_,
                 hidden_item_, &up,        &address};
  folder_items_ = {&open_window};
  selection_items_ = {&open, &copy, &properties};
  selection_change_items_ = {&rename, &trash, &remove, &cut};
  change_items_ = {&new_folder};
  paste_items_ = {&paste};
}

void FileManager::BuildContextMenus() {
  // For a file, which is selected.
  file_menu_.AddItem("&Open", std::bind_front(&FileManager::OpenSelected, this))
      .SetShortcutText("Enter");
  folder_items_.push_back(&file_menu_.AddItem(
      "Open in New &Window",
      std::bind_front(&FileManager::OpenInNewWindow, this)));
  file_menu_.AddSeparator();
  selection_change_items_.push_back(
      &file_menu_.AddItem("Cu&t", [this] { KeepForPaste(true); }));
  file_menu_.AddItem("&Copy", [this] { KeepForPaste(false); });
  file_menu_.AddSeparator();
  selection_change_items_.push_back(&file_menu_.AddItem(
      "&Rename...", std::bind_front(&FileManager::AskRename, this)));
  selection_change_items_.push_back(&file_menu_.AddItem(
      "&Move to Trash", std::bind_front(&FileManager::TrashSelected, this)));
  file_menu_.AddSeparator();
  file_menu_
      .AddItem("Propert&ies...",
               std::bind_front(&FileManager::ShowProperties, this))
      .SetShortcutText("Alt+Enter");

  change_items_.push_back(&folder_menu_.AddItem(
      "&New Folder...", std::bind_front(&FileManager::AskNewFolder, this)));
  paste_items_.push_back(&folder_menu_.AddItem(
      "&Paste", std::bind_front(&FileManager::Paste, this)));
  folder_menu_.AddSeparator();
  folder_menu_.AddItem("Open &Terminal Here",
                       std::bind_front(&FileManager::OpenTerminal, this));
  folder_menu_.AddItem("R&efresh", [this] { RefreshAll(); });
}

// ---- Layout ----------------------------------------------------------------

void FileManager::LayoutContent(Rectangle const &area) {
  for (Controls::FontControl *control :
       std::initializer_list<Controls::FontControl *>{&area_, &file_menu_,
                                                      &folder_menu_}) {
    control->SetFont(GetFont());
  }
  const auto &status_font = app_.GetControlFont();
  status_.SetFont(status_font);

  const int status_height =
      (status_font ? status_font->GetLineHeight() : 0) + 4;
  status_top_ = area.y + area.height - status_height - 1;
  area_.SetBounds(
      Controls::MakeRect(0, area.y, area.width, status_top_ - area.y));
  status_.SetBounds(Controls::MakeRect(
      kMargin, status_top_ + 1, area.width - 2 * kMargin, status_height));
}

void FileManager::Draw(Canvas &cv) {
  const Theme &theme = Theme::Get();
  const Rectangle bounds = GetAbsoluteBounds();
  const int top = bounds.y + status_top_;
  cv.FillRect(theme.workspace, Controls::MakeRect(bounds.x, bounds.y,
                                                  bounds.width, status_top_));
  cv.FillRect(theme.line, Controls::MakeRect(bounds.x, top, bounds.width, 1));
  cv.FillRect(theme.face, Controls::MakeRect(bounds.x, top + 1, bounds.width,
                                             bounds.height - status_top_ - 1));
}

// ---- Input -----------------------------------------------------------------

bool FileManager::OnKey(const Controls::Input &input) {
  if (input.IsKeyPress()) {
    const auto keysym = input.args.key.keysym;
    const FolderView *active = GetActiveView();
    // Those for files aren't meant while typing a path.
    if (active && active->IsTyping() &&
        input.args.key.modifiers == KeyModifier::kCtrl &&
        (keysym == XKB_KEY_x || keysym == XKB_KEY_c || keysym == XKB_KEY_v)) {
      return false;
    }
  }
  return MainView::OnKey(input);
}

// ---- Windows ---------------------------------------------------------------

void FileManager::OpenWindow(const fs::path &folder) {
  const FolderView *active = GetActiveView();
  const ViewOptions options = active ? active->GetOptions() : ViewOptions();
  auto &window = *windows_.emplace_back(std::make_unique<FolderWindow>(
      app_.GetFont(), app_.GetControlFont(), app_.GetLightFont(), options,
      FolderView::Callbacks{
          .changed = std::bind_front(&FileManager::Update, this),
          .open_file = std::bind_front(&FileManager::OpenFile, this),
          .menu =
              [this](bool on_file, Controls::Point cursor) {
                (on_file ? file_menu_ : folder_menu_).Open(*this, cursor);
              },
          .error = std::bind_front(&FileManager::ShowError, this)}));
  area_.Add(window.GetFrame());
  if (!window.GetView().Navigate(folder)) {
    window.GetView().Navigate("/"); // it has to show something
  }
  Update();
}

void FileManager::NewWindow() {
  const FolderView *active = GetActiveView();
  OpenWindow(active ? active->GetFolder() : GetHome());
}

void FileManager::OpenInNewWindow() {
  const Entry *selected = GetSelected();
  if (selected && selected->is_folder) {
    OpenWindow(selected->path);
  }
}

void FileManager::CloseWindow(Frame &frame) {
  // It is in the middle of handling input.
  app_.CallLater([this, &frame] {
    const auto it = std::ranges::find_if(windows_, [&](const auto &window) {
      return &window->GetFrame() == &frame;
    });
    if (it != windows_.end()) { // else it was closed twice
      area_.Remove(frame);
      windows_.erase(it);
      Update();
    }
  });
}

FolderView *FileManager::GetActiveView() const {
  const Frame *active = area_.GetActive();
  for (const auto &window : windows_) {
    if (&window->GetFrame() == active) {
      return &window->GetView();
    }
  }
  return nullptr;
}

void FileManager::RefreshAll(const fs::path &select) {
  const FolderView *active = GetActiveView();
  for (const auto &window : windows_) {
    FolderView &view = window->GetView();
    const bool selects =
        &view == active && select.parent_path() == view.GetFolder();
    view.Refresh(selects ? select : fs::path());
  }
  Update();
}

void FileManager::UpdateTitles() {
  bool changed =
      window_menu_->GetItems().size() !=
      window_menu_start_ + (windows_.empty() ? 0 : 1) + windows_.size();
  for (const auto &window : windows_) {
    Frame &frame = window->GetFrame();
    const std::string title = Shorten(window->GetView().GetFolder().string());
    if (frame.GetText() != title) {
      frame.SetText(title);
      area_.UpdateLabel(frame);
      changed = true;
    }
  }
  if (changed) {
    window_menu_->Truncate(window_menu_start_);
    if (!windows_.empty()) {
      window_menu_->AddSeparator();
    }
    for (std::size_t i = 0; i < windows_.size(); ++i) {
      Frame &frame = windows_[i]->GetFrame();
      const std::string number =
          i < 9 ? "&" + std::to_string(i + 1) : std::to_string(i + 1);
      window_menu_->AddItem(
          number + " " + EscapeMnemonic(frame.GetText()),
          std::bind_front(&App::MdiArea::Show, &area_, std::ref(frame)));
    }
  }
  const Frame *active = area_.GetActive();
  for (std::size_t i = 0; i < windows_.size(); ++i) {
    window_menu_->GetItems()[window_menu_start_ + 1 + i]->SetChecked(
        &windows_[i]->GetFrame() == active);
  }

  // "File Manager - [/home]" while that window is maximized.
  const Frame *maximized = area_.GetMaximized();
  std::string title = "File Manager";
  if (maximized) {
    title += " - [" + maximized->GetText() + "]";
  }
  if (title != main_title_) {
    main_title_ = title;
    window_.SetTitle(main_title_);
  }
}

void FileManager::Update() {
  UpdateTitles();

  const FolderView *active = GetActiveView();
  const Entry *selected = active ? active->GetSelected() : nullptr;
  const bool busy = job_.valid();
  if (busy) {
    status_.SetText(job_status_);
  } else if (selected) {
    status_.SetText(Describe(*selected));
  } else if (active) {
    status_.SetText(active->GetCount() == 1
                        ? "1 item"
                        : std::format("{} items", active->GetCount()));
  } else {
    status_.SetText("");
  }

  const auto enable = [](const std::vector<MenuItem *> &items, bool enabled) {
    for (MenuItem *item : items) {
      item->SetEnabled(enabled);
    }
  };
  enable(view_items_, active);
  enable(selection_items_, selected);
  enable(folder_items_, selected && selected->is_folder);
  enable(selection_change_items_, selected && !busy);
  enable(change_items_, active && !busy);
  enable(paste_items_, active && !kept_.empty() && !busy);

  const ViewOptions options = active ? active->GetOptions() : ViewOptions();
  hidden_item_->SetChecked(active && options.show_hidden);
  name_item_->SetChecked(active && options.sort_by == SortBy::kName);
  size_item_->SetChecked(active && options.sort_by == SortBy::kSize);
  date_item_->SetChecked(active && options.sort_by == SortBy::kDate);
}

// ---- Commands --------------------------------------------------------------

void FileManager::GoTo(const fs::path &folder) {
  if (FolderView *active = GetActiveView()) {
    active->Navigate(folder);
  } else {
    OpenWindow(folder);
  }
}

void FileManager::GoToTrash() {
  const fs::path trash = GetTrashFolder();
  std::error_code error; // Navigate will tell
  fs::create_directories(trash, error);
  GoTo(trash);
}

void FileManager::ChangeOptions(
    const std::function<void(ViewOptions &)> &change) {
  if (FolderView *active = GetActiveView()) {
    ViewOptions options = active->GetOptions();
    change(options);
    active->SetOptions(options);
  }
}

void FileManager::OpenSelected() {
  if (FolderView *active = GetActiveView()) {
    active->OpenSelected();
  }
}

void FileManager::ShowError(const std::vector<std::string> &lines) {
  app_.ShowMessage("File Manager", lines);
}

void FileManager::OpenFile(const Entry &entry) {
  const std::string folder = entry.path.parent_path().string();
  if (entry.is_program) {
    if (!App::Launch({entry.path.string()}, folder)) {
      ShowError({"Can't run " + Shorten(entry.name)});
    }
  } else if (!App::Launch({"xdg-open", entry.path.string()}, folder)) {
    ShowError({"Can't open " + Shorten(entry.name),
               "xdg-open is needed for that (package xdg-utils)."});
  }
}

void FileManager::OpenTerminal() {
  const FolderView *active = GetActiveView();
  if (active && !App::Launch({"kitty"}, active->GetFolder().string())) {
    ShowError({"Can't start the terminal, kitty."});
  }
}

const Entry *FileManager::GetSelected() const {
  const FolderView *active = GetActiveView();
  return active ? active->GetSelected() : nullptr;
}

void FileManager::AskNewFolder() {
  const FolderView *active = GetActiveView();
  if (!active) {
    return;
  }
  app_.OpenDialog(std::make_unique<NameDialog>(
      "New Folder", "New Folder", false, app_.GetControlFont(),
      [this, parent = active->GetFolder()](const std::string &name) {
        Finish("Can't make the folder", MakeFolder(parent, name));
      }));
}

void FileManager::AskRename() {
  if (const Entry *selected = GetSelected()) {
    app_.OpenDialog(std::make_unique<NameDialog>(
        "Rename", selected->name, !selected->is_folder,
        app_.GetControlFont(),
        [this, path = selected->path](const std::string &name) {
          Finish("Can't rename " + Shorten(path.filename().string()),
                 Rename(path, name));
        }));
  }
}

void FileManager::TrashSelected() {
  const Entry *selected = GetSelected();
  if (!selected) {
    return;
  }
  if (IsInside(selected->path, GetTrashFolder())) {
    AskDelete(); // it is there already
    return;
  }
  Finish("Can't move " + Shorten(selected->name) + " to the trash",
         Trash(selected->path));
}

void FileManager::AskDelete() {
  if (const Entry *selected = GetSelected()) {
    const std::string name = Shorten(selected->name);
    app_.Confirm("Delete Permanently",
                 {"Delete " + name +
                      (selected->is_folder ? " and everything in it?" : "?"),
                  "This can't be undone."},
                 [this, name, path = selected->path] {
                   StartJob("Deleting " + name + "...", "Can't delete " + name,
                            [path] { return Delete(path); });
                 });
  }
}

void FileManager::ShowProperties() {
  if (const Entry *selected = GetSelected()) {
    app_.OpenDialog(std::make_unique<PropertiesDialog>(selected->path,
                                                       app_.GetControlFont()));
  }
}

void FileManager::KeepForPaste(bool cut) {
  if (const Entry *selected = GetSelected()) {
    kept_ = selected->path;
    kept_is_cut_ = cut;
    Update();
  }
}

void FileManager::Paste() {
  const FolderView *active = GetActiveView();
  if (!active || kept_.empty()) {
    return;
  }
  const std::string name = Shorten(kept_.filename().string());
  if (kept_is_cut_) {
    StartJob("Moving " + name + "...", "Can't move " + name,
             [from = std::exchange(kept_, {}), to = active->GetFolder()] {
               return MoveInto(from, to);
             });
  } else {
    StartJob("Copying " + name + "...", "Can't copy " + name,
             [from = kept_, to = active->GetFolder()] {
               return CopyInto(from, to);
             });
  }
}

void FileManager::ShowAbout() {
  app_.OpenDialog(std::make_unique<App::AboutDialog>(
      "File Manager", "Files and folders of Winland",
      App::GetIcon("WINFI001.PNG"), app_.GetControlFont()));
}

void FileManager::Exit() {
  if (job_.valid()) {
    ShowError({job_status_, "Please wait for that."});
    return;
  }
  app_.Quit();
}

void FileManager::Finish(const std::string &what, const Result &result) {
  // Also if it failed: a part may be done.
  RefreshAll(result ? *result : fs::path());
  if (!result) {
    ShowError({what, result.error()});
  }
}

void FileManager::StartJob(std::string status, std::string what,
                           std::function<Result()> work) {
  if (job_.valid()) {
    return;
  }
  job_status_ = std::move(status);
  job_what_ = std::move(what);
  job_ = std::async(std::launch::async, std::move(work));
  job_timer_.Start(kJobInterval);
  Update();
}

void FileManager::CheckJob() {
  if (!job_.valid() ||
      job_.wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
    return;
  }
  job_timer_.Stop();
  Result result;
  try {
    result = job_.get();
  } catch (const std::exception &error) {
    result = std::unexpected(error.what());
  }
  Finish(job_what_, result);
}

} // namespace Fileman
