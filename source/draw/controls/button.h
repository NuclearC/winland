#ifndef WINLAND_DRAW_CONTROLS_BUTTON_H_
#define WINLAND_DRAW_CONTROLS_BUTTON_H_

#include "draw/controls/text/text_control.h"

#include <functional>
#include <utility>

namespace NC::Winland::Draw::Controls {

// A push button: black outline around a face that is raised when idle and
// sunken while pressed.
//
// Pressing the left button on it pushes it in and captures the pointer.
// Dragging off pops it out (and back in when dragged back). Releasing while
// it is pushed in clicks it.
//
// A press also gives it the keyboard focus, shown by a thicker outline and
// dots around the label. Enter and Space then click it. Buttons that are part
// of another control don't take the focus.
class Button : public TextControl {
public:
  Button() = default; // a push button, as in dialogs

  bool IsPressed() const { return pressed_; }
  void SetPressed(bool pressed);

  // Called on each click.
  void SetOnClick(std::function<void()> on_click) {
    on_click_ = std::move(on_click);
  }

  // Clicks it from code, unless it is disabled.
  void PerformClick();

  // Gives it the thicker outline also without the focus, unless another button
  // has that: it is the one Enter clicks. See Dialog::SetDefaultButton.
  void SetDefault(bool is_default) { SetAndRedraw(default_, is_default); }

  bool TakesFocus() const override { return style_ == Style::kPush; }

protected:
  enum class Style {
    kPush, // rounded; takes the focus
    kPart, // square; a small button that is part of something else
  };
  explicit Button(Style style) : style_(style) {}

  void Draw(Canvas &cv) override;
  bool OnMotion(const Input &input) override;
  bool OnButton(const Input &input) override;
  bool OnKey(const Input &input) override;
  void OnFocusChanged(bool /*has_focus*/) override { RequestRedraw(); }

  // Draws what is on the face, inside the outline: in `area` (canvas
  // coordinates, already shifted while pressed), in `color` (greyed when
  // disabled). Draws the text centred by default.
  virtual void DrawLabel(Canvas &cv, Color const &color, Rectangle const &area);
  void OnCaptureLost() override;

  // Whether Enter clicks it while it has the focus.
  virtual bool TakesEnter() const { return style_ == Style::kPush; }

  // It was clicked, with the mouse or a key: calls the callback.
  virtual void Click();

private:
  // Whether it is the button that Enter clicks now.
  bool ShowsAsDefault() const;
  // Dots around the label, while the button has the focus.
  void DrawFocus(Canvas &cv, Rectangle const &bounds) const;

  Style style_ = Style::kPush;
  bool pressed_ = false;
  bool default_ = false;
  std::function<void()> on_click_;
};

} // namespace NC::Winland::Draw::Controls

#endif
