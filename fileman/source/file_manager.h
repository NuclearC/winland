#ifndef FILEMAN_FILE_MANAGER_H_
#define FILEMAN_FILE_MANAGER_H_

#include "app/application.h"
#include "app/main_view.h"
#include "app/mdi_area.h"
#include "app/timer.h"
#include "app/window.h"
#include "draw/controls/label.h"
#include "draw/controls/menu.h"
#include "file_operations.h"
#include "folder.h"
#include "folder_window.h"

#include <cstddef>
#include <filesystem>
#include <functional>
#include <future>
#include <memory>
#include <string>
#include <vector>

namespace Fileman {

// Everything in the main window: the menu bar, the windows with folders, and a
// line about what is selected in the active one. The menus are for that one.
class FileManager : public NC::Winland::App::MainView {
public:
  // Both must outlive it. Starts with one window, showing the folder.
  FileManager(NC::Winland::App::Application &app,
              NC::Winland::App::Window &window,
              const std::filesystem::path &folder);

protected:
  void Draw(NC::Winland::Draw::Canvas &cv) override;
  void LayoutContent(NC::Winland::Draw::Rectangle const &area) override;
  bool OnKey(const NC::Winland::Draw::Controls::Input &input) override;

private:
  using Frame = NC::Winland::Draw::Controls::Frame;
  using MenuItem = NC::Winland::Draw::Controls::MenuItem;

  void BuildMenus();
  void BuildContextMenus();

  // ---- Windows -------------------------------------------------------------

  // Opens another window, which looks like the active one.
  void OpenWindow(const std::filesystem::path &folder);
  // One more for the folder of the active one, or else the home folder.
  void NewWindow();
  void OpenInNewWindow();
  // Destroys the window, once that is safe.
  void CloseWindow(Frame &frame);
  // The inside of the active one; null if there is none.
  FolderView *GetActiveView() const;
  // Something in a window changed, or another is active.
  void Update();
  // Puts the folders in the windows' titles, and those in the Window menu and
  // the main window's title.
  void UpdateTitles();
  // Reads every folder shown again. Selects the file at `select`, if it is in
  // the active window's.
  void RefreshAll(const std::filesystem::path &select = {});

  // ---- Commands ------------------------------------------------------------

  // In the active window, or a new one if there is none.
  void GoTo(const std::filesystem::path &folder);
  void GoToTrash();
  // Changes something in the options of the active window.
  void ChangeOptions(const std::function<void(ViewOptions &)> &change);

  // What is selected in the active window; null if nothing.
  const Entry *GetSelected() const;
  void OpenSelected();
  void OpenFile(const Entry &entry);
  void OpenTerminal();
  void AskNewFolder();
  void AskRename();
  void TrashSelected();
  void AskDelete();
  void ShowProperties();
  void KeepForPaste(bool cut);
  void Paste();
  void ShowAbout();
  void Exit();
  void ShowError(const std::vector<std::string> &lines);

  // Says that something went wrong, or shows the folders with the result.
  void Finish(const std::string &what, const Result &result);
  // Runs something that may take long on another thread, one at a time, and
  // then calls Finish. `work` must not use anything of ours.
  void StartJob(std::string status, std::string what,
                std::function<Result()> work);
  void CheckJob();

  NC::Winland::App::Application &app_;
  NC::Winland::App::Window &window_;

  NC::Winland::App::MdiArea area_;
  std::vector<std::unique_ptr<FolderWindow>> windows_; // in area_
  NC::Winland::Draw::Controls::Label status_;
  std::string main_title_;
  int status_top_ = 0; // a line goes there

  // What Paste copies or moves.
  std::filesystem::path kept_;
  bool kept_is_cut_ = false;

  NC::Winland::Draw::Controls::Menu file_menu_;   // for a file
  NC::Winland::Draw::Controls::Menu folder_menu_; // beside them
  NC::Winland::Draw::Controls::Menu *window_menu_ = nullptr;
  std::size_t window_menu_start_ = 0; // where the windows are in it
  // By when they can be used.
  std::vector<MenuItem *> view_items_;             // a window is active
  std::vector<MenuItem *> selection_items_;        // something is selected
  std::vector<MenuItem *> folder_items_;           // and that is a folder
  std::vector<MenuItem *> selection_change_items_; // as before, and no job runs
  std::vector<MenuItem *> change_items_;           // active, and no job runs
  std::vector<MenuItem *> paste_items_;            // and there is what to paste
  MenuItem *hidden_item_ = nullptr;
  MenuItem *name_item_ = nullptr, *size_item_ = nullptr, *date_item_ = nullptr;

  std::future<Result> job_; // valid while one runs
  std::string job_status_, job_what_;
  NC::Winland::App::Timer job_timer_, watch_timer_;
};

} // namespace Fileman

#endif
