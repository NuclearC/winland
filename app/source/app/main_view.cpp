#include "app/main_view.h"

#include <algorithm>
#include <utility>

namespace NC::Winland::App {

namespace Controls = Draw::Controls;

MainView::MainView(Window &window, std::shared_ptr<Draw::Text::Font> font)
    : window_(window) {
  menu_bar_.SetOnOpenWindowMenu(
      std::bind_front(&Window::ShowSystemMenu, &window));
  SetFont(std::move(font));
}

// ---- Menus -----------------------------------------------------------------

Controls::Menu &MainView::AddMenu(std::string title) {
  Controls::Menu &menu = menu_bar_.AddMenu(std::move(title));
  if (!menu_bar_.GetParent()) {
    menu_bar_.SetParent(this);
    window_.SetHasMenuBar(true);
    Layout();
  }
  return menu;
}

Controls::MenuItem &MainView::AddItem(Controls::Menu &menu, std::string text,
                                      const Shortcut &shortcut,
                                      std::function<void()> on_click) {
  Controls::MenuItem &item = menu.AddItem(std::move(text), std::move(on_click));
  item.SetShortcutText(shortcut.GetText());
  shortcuts_.push_back({.shortcut = shortcut, .item = &item});
  return item;
}

bool MainView::OnKey(const Controls::Input &input) {
  const auto it = std::ranges::find_if(shortcuts_, [&](const ItemShortcut &s) {
    return s.shortcut.Matches(input);
  });
  if (it != shortcuts_.end()) {
    it->item->Click(); // does nothing if it is greyed out
    return true;
  }
  return MoveFocusWithKey(input);
}

// ---- Layout ----------------------------------------------------------------

void MainView::SetContent(Controls::Control &content) {
  if (content_ && content_ != &content) {
    content_->SetParent(nullptr);
  }
  content_ = &content;
  content.SetParent(this);
  Layout();
}

Draw::Rectangle MainView::GetContentArea() const {
  const int top = menu_bar_.GetParent() ? menu_bar_.GetPreferredHeight() : 0;
  return Controls::MakeRect(0, top, GetSize().width, GetSize().height - top);
}

void MainView::LayoutContent(Draw::Rectangle const &area) {
  if (content_) {
    content_->SetBounds(area);
  }
}

void MainView::Layout() {
  const Draw::Rectangle area = GetContentArea();
  menu_bar_.SetBounds(Controls::MakeRect(0, 0, area.width, area.y));
  LayoutContent(area);
}

void MainView::OnFontChanged() {
  menu_bar_.SetFont(GetFont()); // its height depends on it
  Layout();
}

} // namespace NC::Winland::App
