#ifndef FILEMAN_FOLDER_WINDOW_H_
#define FILEMAN_FOLDER_WINDOW_H_

#include "draw/controls/button.h"
#include "draw/controls/edit_box.h"
#include "draw/controls/frame.h"
#include "draw/controls/list_view.h"
#include "draw/controls/text/font_control.h"
#include "draw/text/font.h"
#include "folder.h"

#include <cstddef>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace Fileman {

// How a window shows its folder.
struct ViewOptions {
  bool show_hidden = false;
  SortBy sort_by = SortBy::kName;
};

// The inside of a window: a bar with the folder's path, and what is in the
// folder. Goes to other folders by itself; what else can be done with the files
// is up to the owner.
class FolderView : public NC::Winland::Draw::Controls::FontControl {
public:
  struct Callbacks {
    // Something was selected, or the folder or the options changed.
    std::function<void()> changed;
    // A file, not a folder, was opened.
    std::function<void(const Entry &)> open_file;
    // A right press on a file, which is selected by then, or beside them.
    std::function<void(bool on_file, NC::Winland::Draw::Controls::Point cursor)>
        menu;
    // To tell the user what went wrong.
    std::function<void(const std::vector<std::string> &lines)> error;
  };

  // `font` is for the controls, `list_font` for the files.
  FolderView(std::shared_ptr<NC::Winland::Draw::Text::Font> font,
             std::shared_ptr<NC::Winland::Draw::Text::Font> list_font,
             const ViewOptions &options, Callbacks callbacks);

  // ---- The folder ----------------------------------------------------------

  const std::filesystem::path &GetFolder() const { return folder_; }
  // Shows another folder. Says so if it can't, and stays; false then.
  bool Navigate(const std::filesystem::path &folder);
  void GoUp();
  // Reads the folder again, and shows it if anything changed. The selection
  // stays on the same file, or moves to the one at `select`.
  void Refresh(const std::filesystem::path &select = {});
  // Call now and then: refreshes if files came or went.
  void CheckForChanges();

  // ---- The files -----------------------------------------------------------

  // Null if none is selected. Valid until the folder is read again.
  const Entry *GetSelected() const;
  void OpenSelected();
  std::size_t GetCount() const { return entries_.size(); }

  const ViewOptions &GetOptions() const { return options_; }
  void SetOptions(const ViewOptions &options);
  // Sorts by what is in the list's column: name, size or date.
  void SortByColumn(std::size_t column);

  // ---- Focus ---------------------------------------------------------------

  void FocusFiles();
  void FocusAddress();
  // The user is typing a path.
  bool IsTyping() const { return address_.HasFocus(); }

protected:
  void Draw(NC::Winland::Draw::Canvas &cv) override;
  void OnResized() override { Layout(); }
  void OnFontChanged() override { Layout(); }
  // A right press beside the files.
  bool OnButton(const NC::Winland::Draw::Controls::Input &input) override;
  // Escape in the address.
  bool OnKey(const NC::Winland::Draw::Controls::Input &input) override;

private:
  void Layout();
  // Goes to the path typed.
  void GoToAddress();
  // Remembers when the folder last changed.
  void NoteFolderTime();
  // Puts entries_ in the list.
  void ShowEntries(const std::filesystem::path &select);

  Callbacks callbacks_;
  ViewOptions options_;

  std::filesystem::path folder_;
  std::filesystem::file_time_type folder_time_;
  std::vector<Entry> entries_; // same order as in the list

  NC::Winland::Draw::Controls::Button up_;
  NC::Winland::Draw::Controls::EditBox address_;
  NC::Winland::Draw::Controls::ListView list_;
  int bar_height_ = 0; // a line goes under it
};

// A window inside File Manager with a folder in it. Put its frame in an
// MdiArea.
class FolderWindow {
public:
  // `font` is for the title and the window's menu, `control_font` for the
  // controls inside, and `list_font` for the files.
  FolderWindow(std::shared_ptr<NC::Winland::Draw::Text::Font> font,
               std::shared_ptr<NC::Winland::Draw::Text::Font> control_font,
               std::shared_ptr<NC::Winland::Draw::Text::Font> list_font,
               const ViewOptions &options, FolderView::Callbacks callbacks);
  FolderWindow(const FolderWindow &) = delete;
  FolderWindow &operator=(const FolderWindow &) = delete;

  NC::Winland::Draw::Controls::Frame &GetFrame() { return frame_; }
  FolderView &GetView() { return view_; }

private:
  NC::Winland::Draw::Controls::Frame frame_;
  FolderView view_; // fills the client area
};

} // namespace Fileman

#endif
