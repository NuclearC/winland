#include "controls_demo.h"

#include "desktop/window_manager.h"
#include "draw/controls/button.h"
#include "draw/controls/check_box.h"
#include "draw/controls/edit_box.h"
#include "draw/controls/icon_view.h"
#include "draw/controls/image.h"
#include "draw/controls/list_view.h"
#include "draw/controls/menu.h"
#include "draw/controls/multiline_label.h"
#include "draw/controls/scroll_bar.h"
#include "draw/controls/scroll_view.h"
#include "draw/controls/small_icons.h"
#include "draw/controls/text/ascii.h"
#include "draw/png_image.h"
#include "draw/theme.h"
#include "util/resources.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace NC::Winland::Desktop {

using namespace Draw::Controls;

using Draw::Rectangle;
using FontPtr = std::shared_ptr<Draw::Text::Font>;
// The normal font for titles and menus, the light one for list and icon
// views, and the light one made bold for the other controls.
struct Fonts {
  FontPtr normal, light, control;
};
// Shows a text in the status line.
using Status = std::function<void(std::string)>;

namespace {

constexpr FrameFlags kPanelFlags = FrameFlag::kResizable | FrameFlag::kMenu |
                                   FrameFlag::kMovable |
                                   FrameFlag::kMaximizeBox | FrameFlag::kChild;

std::shared_ptr<const Draw::Buffer> LoadIcon(const std::string &name) {
  return Draw::LoadPng(
      Util::GetResourcePath("./resources/icons/" + name + ".PNG"));
}

std::filesystem::path GetFontDirectory() {
  return Util::GetResourcePath("./resources/fonts");
}

// The names of the .fon files there, sorted. None if it can't be read.
std::vector<std::string> ListFontFiles() {
  std::vector<std::string> names;
  std::error_code error;
  std::filesystem::directory_iterator it(GetFontDirectory(), error);
  for (; !error && it != std::filesystem::directory_iterator();
       it.increment(error)) {
    const std::string extension = it->path().extension().string();
    if (extension.size() == 4 && StartsWithIgnoringCase(extension, ".fon")) {
      names.push_back(it->path().filename().string());
    }
  }
  std::ranges::sort(names);
  return names;
}

} // namespace

// ---- Panels ----------------------------------------------------------------

// A child frame with some controls in it.
class DemoPanel {
public:
  DemoPanel(FrameFlags flags, std::string title, Point position, Size client,
            Fonts fonts)
      : font_(std::move(fonts.control)), list_font_(std::move(fonts.light)),
        menu_font_(std::move(fonts.normal)), frame_(flags) {
    frame_.SetFont(menu_font_);
    frame_.SetText(std::move(title));
    frame_.SetBounds(position, frame_.GetSizeForClient(client));
  }
  DemoPanel(const DemoPanel &) = delete;
  DemoPanel &operator=(const DemoPanel &) = delete;
  virtual ~DemoPanel() = default;

  Frame &GetFrame() { return frame_; }

protected:
  // Puts a control in the frame; the position is in the client area.
  void Add(Control &control, int x, int y, int width, int height) {
    const Point client = frame_.GetClientOffset();
    control.SetParent(&frame_);
    control.SetBounds(MakePoint(client.x + x, client.y + y),
                      MakeSize(width, height));
  }
  void AddLabel(Label &label, std::string text, int x, int y, int width) {
    label.SetFont(font_);
    label.SetText(std::move(text));
    Add(label, x, y, width, 16);
  }
  void AddButton(Button &button, std::string text, int x, int y, int width,
                 std::function<void()> on_click) {
    button.SetFont(font_);
    button.SetText(std::move(text));
    button.SetOnClick(std::move(on_click));
    Add(button, x, y, width, 24);
  }
  void AddEdit(EditBox &edit, std::string text, int x, int y, int width) {
    edit.SetFont(font_);
    edit.SetText(std::move(text));
    Add(edit, x, y, width, edit.GetPreferredSize({}).height);
  }

  FontPtr font_;      // for the controls
  FontPtr list_font_; // for list and icon views
  FontPtr menu_font_; // for the title and menus
  Frame frame_;       // before what is in it
};

namespace {

// Labels, buttons, edit boxes, an image, and scroll bars on their own.
class BasicsPanel : public DemoPanel {
public:
  BasicsPanel(Fonts fonts, Status status)
      : DemoPanel(kPanelFlags, "Basic controls", {10, 10}, {390, 296},
                  std::move(fonts)),
        status_(std::move(status)), picture_(LoadIcon("PROGM001")) {
    AddLabels();
    AddButtons();
    AddEdits();
    AddCheckBoxes();
    AddScrollBars();
  }

private:
  void AddLabels() {
    AddLabel(left_, "Left", 10, 8, 180);
    AddLabel(center_, "Centred, on grey", 10, 28, 180);
    center_.SetAlign(TextAlign::kCenter);
    center_.SetBackground(Draw::RGB8(0xc0, 0xc0, 0xc0));
    AddLabel(right_, "Right, in red", 10, 48, 180);
    right_.SetAlign(TextAlign::kRight);
    right_.SetColor(Draw::RGB8(0xff, 0, 0));
    AddLabel(disabled_label_, "Disabled label", 10, 68, 180);
    disabled_label_.SetEnabled(false);
  }

  void AddButtons() {
    AddButton(count_, "Clicked 0 times", 210, 8, 140, [this] {
      count_.SetText("Clicked " + std::to_string(++clicks_) + " times");
      status_("Button clicked");
    });
    AddButton(disabled_button_, "Disabled", 210, 36, 140, {});
    disabled_button_.SetEnabled(false);
    AddButton(toggle_picture_, "Hide picture", 210, 64, 140, [this] {
      const bool show = !picture_.IsVisible();
      picture_.SetVisible(show);
      toggle_picture_.SetText(show ? "Hide picture" : "Show picture");
    });
    Add(picture_, 352, 60, 32, 32);
  }

  void AddEdits() {
    AddLabel(edit_label_, "Edit box:", 10, 106, 90);
    AddEdit(edit_, "Type here", 100, 102, 160);
    edit_.SetOnChange([this] { echo_.SetText(edit_.GetText()); });
    edit_.SetOnSubmit([this] { status_("Submitted: " + edit_.GetText()); });
    AddButton(toggle_edit_, "Disable", 270, 100, 80, [this] {
      const bool enable = !edit_.IsEnabled();
      edit_.SetEnabled(enable);
      toggle_edit_.SetText(enable ? "Disable" : "Enable");
    });

    AddLabel(echo_label_, "Its text:", 10, 134, 90);
    AddLabel(echo_, edit_.GetText(), 100, 134, 250);

    AddLabel(short_label_, "8 bytes max:", 10, 162, 90);
    AddEdit(short_edit_, "", 100, 158, 100);
    short_edit_.SetMaxLength(8);
  }

  void AddCheckBoxes() {
    check_.SetFont(font_);
    check_.SetText("Check box");
    check_.SetOnClick([this] {
      status_(check_.IsChecked() ? "Checked" : "Unchecked");
    });
    Add(check_, 210, 160, 140, 16);

    disabled_check_.SetFont(font_);
    disabled_check_.SetText("Disabled");
    disabled_check_.SetChecked(true);
    disabled_check_.SetEnabled(false);
    Add(disabled_check_, 210, 182, 140, 16);
  }

  void AddScrollBars() {
    constexpr int kBar = ScrollBar::kThickness;
    AddLabel(value_, "Scroll bar: 0", 10, 194, 180);
    horizontal_.SetRange(120, 20); // values from 0 to 100
    horizontal_.SetLineStep(1);
    horizontal_.SetOnScroll([this](int value) {
      value_.SetText("Scroll bar: " + std::to_string(value));
    });
    Add(horizontal_, 10, 214, 250, kBar);

    AddLabel(nothing_label_, "Nothing to scroll:", 10, 242, 180);
    nothing_.SetRange(10, 10);
    Add(nothing_, 10, 262, 250, kBar);

    vertical_.SetRange(1000, 100);
    vertical_.SetOnScroll([this](int value) {
      status_("Vertical scroll bar: " + std::to_string(value));
    });
    Add(vertical_, 365, 134, kBar, 145);
  }

  Status status_;
  Label left_, center_, right_, disabled_label_;
  Button count_, disabled_button_, toggle_picture_;
  int clicks_ = 0;
  Image picture_;
  Label edit_label_, echo_label_, echo_, short_label_;
  EditBox edit_, short_edit_;
  Button toggle_edit_;
  CheckBox check_, disabled_check_;
  Label value_, nothing_label_;
  ScrollBar horizontal_{ScrollBar::Orientation::kHorizontal};
  ScrollBar nothing_{ScrollBar::Orientation::kHorizontal};
  ScrollBar vertical_{ScrollBar::Orientation::kVertical};
};

// An icon view in a scroll view, with a context menu on the icons.
class IconsPanel : public DemoPanel {
public:
  IconsPanel(Fonts fonts, Status status)
      : DemoPanel(kPanelFlags, "Icons", {420, 10}, {260, 200},
                  std::move(fonts)),
        status_(std::move(status)) {
    view_.SetFont(list_font_);
    scroll_.SetParent(&frame_);
    scroll_.SetContent(view_);

    menu_.SetFont(menu_font_);
    menu_.AddItem("&Remove", std::bind_front(&IconsPanel::RemoveSelected, this))
        .SetShortcutText("a shortcut");
    menu_.AddSeparator();
    MenuItem &disabled = menu_.AddItem("Disabled, checked");
    disabled.SetEnabled(false);
    disabled.SetChecked(true);

    for (int i = 0; i < 12; ++i) {
      AddIcon();
    }
    view_.SetLabel(1, "A label too long to show in full until it is selected");
    view_.SetLabel(2, "Not movable");
    view_.SetMovable(2, false);
    view_.Focus(); // so the arrow keys work once the frame is active

    frame_.SetOnLayoutChanged(std::bind_front(&IconsPanel::Layout, this));
    Layout();
  }

  void AddIcon() {
    const std::string label = "Icon " + std::to_string(++added_);
    // PROGM001 to PROGM046, over and over.
    const int number = (added_ - 1) % 46 + 1;
    const auto index = view_.AddItem(
        label,
        LoadIcon((number < 10 ? "PROGM00" : "PROGM0") + std::to_string(number)),
        [this, label] { status_("Opened " + label); });
    view_.SetOnMenu(index, [this](Point cursor) { menu_.Open(view_, cursor); });
  }
  void RemoveSelected() {
    if (const auto selected = view_.GetSelected()) {
      status_("Removed " + view_.GetLabel(*selected));
      view_.RemoveItem(*selected);
    }
  }
  void SetLayout(IconView::Layout layout) { view_.SetLayout(layout); }

private:
  void Layout() {
    const Rectangle area = frame_.GetContentArea();
    scroll_.SetBounds(MakePoint(area.x, area.y),
                      MakeSize(area.width, area.height));
  }

  Status status_;
  int added_ = 0;
  ScrollView scroll_;
  IconView view_;
  Menu menu_;
};

// A list, with buttons to change it and one that is disabled.
class ListPanel : public DemoPanel {
public:
  ListPanel(Fonts fonts, Status status)
      : DemoPanel(kPanelFlags, "List", {380, 60}, {310, 232}, std::move(fonts)),
        status_(std::move(status)) {
    list_.SetFont(list_font_);
    list_.SetItems({"Argyle", "Bricks", "Scales", "Stars", "Tartan", "Weave",
                    "Zigzag",
                    "A text too long for the list, so it scrolls sideways"});
    for (int i = 0; i < 12; ++i) {
      AddItem();
    }
    list_.SetOnSelect([this](std::size_t index) {
      status_("Selected " + list_.GetText(index));
    });
    list_.SetOnOpen([this](std::size_t index) {
      status_("Opened " + list_.GetText(index));
    });
    list_.SetOnMenu([this](Point cursor) { menu_.Open(list_, cursor); });
    Add(list_, 10, 10, 190, 150);

    AddButton(add_, "Add", 212, 10, 88, [this] {
      AddItem();
      list_.SetSelected(list_.GetItemCount() - 1);
    });
    AddButton(remove_, "Remove", 212, 42, 88,
              std::bind_front(&ListPanel::RemoveSelected, this));
    AddButton(clear_, "Clear", 212, 74, 88, [this] { list_.Clear(); });

    menu_.SetFont(menu_font_);
    menu_.AddItem("&Remove", std::bind_front(&ListPanel::RemoveSelected, this));

    disabled_.SetFont(list_font_);
    disabled_.SetItems({"Disabled", "list"});
    disabled_.SetEnabled(false);
    Add(disabled_, 10, 172, 190, 50);

    list_.Focus(); // so the arrow keys work once the frame is active
  }

private:
  void AddItem() { list_.AddItem("Item " + std::to_string(++added_)); }
  void RemoveSelected() {
    if (const auto selected = list_.GetSelected()) {
      status_("Removed " + list_.GetText(*selected));
      list_.RemoveItem(*selected);
    }
  }

  Status status_;
  int added_ = 0;
  ListView list_, disabled_;
  Button add_, remove_, clear_;
  Menu menu_;
};

// A cell of its own: a square of colour, then the colour's name.
class SwatchCell : public TextCell {
public:
  SwatchCell(Draw::Color color, std::string name)
      : TextCell(std::move(name)), color_(color) {}

  int GetWidth(const FontPtr &font) const override {
    return kSwatch + kGap + TextCell::GetWidth(font);
  }
  void Draw(CellPaint const &paint) const override {
    const Rectangle &bounds = paint.bounds;
    const Rectangle swatch =
        MakeRect(bounds.x, bounds.y + (bounds.height - kSwatch) / 2, kSwatch,
                 kSwatch);
    paint.cv.FillRect(color_, swatch);
    // Outlined in the text's colour, so it shows on the selection too.
    paint.cv.StrokeRect(paint.text_color, swatch);
    DrawText(paint, bounds.x + kSwatch + kGap);
  }

private:
  static constexpr int kSwatch = 11, kGap = 4;
  Draw::Color color_;
};

// A list with columns: icons, sizes on the right, a cell of its own, and
// sorting by a click on a title.
class ColumnsPanel : public DemoPanel {
public:
  ColumnsPanel(Fonts fonts, Status status)
      : DemoPanel(kPanelFlags, "Columns", {300, 90}, {360, 220},
                  std::move(fonts)),
        status_(std::move(status)) {
    list_.SetFont(list_font_);
    list_.SetColumns({
        {.title = "Name"},
        {.title = "Size", .width = 64, .align = CellAlign::kRight},
        {.title = "Colour"},
    });
    list_.SetOnColumnClick([this](std::size_t column) {
      sort_column_ = column;
      Fill();
      status_("Sorted by " + list_.GetColumns()[column].title);
    });
    list_.SetOnSelect([this](std::size_t index) {
      status_("Selected " + list_.GetText(index));
    });
    list_.SetOnOpen([this](std::size_t index) {
      status_("Opened " + list_.GetText(index));
    });
    Add(list_, 10, 10, 340, 168);

    AddButton(header_, "Hide Header", 10, 186, 110, [this] {
      header_visible_ = !header_visible_;
      list_.SetHeaderVisible(header_visible_);
      header_.SetText(header_visible_ ? "Hide Header" : "Show Header");
    });
    AddButton(fit_, "Fit Columns", 128, 186, 110, [this] {
      for (std::size_t i = 0; i < list_.GetColumns().size(); ++i) {
        list_.SetColumnWidth(i, 0);
      }
    });

    Fill();
    list_.Focus();
  }

private:
  struct File {
    std::string name;
    int size; // KB; negative for folders
    const char *colour;
    Draw::Color color;
  };

  void Fill() {
    std::vector<File> files = {
        {"Documents", -1, "Yellow", Draw::RGB8(0xff, 0xff, 0)},
        {"Pictures", -1, "Teal", Draw::RGB8(0, 0x80, 0x80)},
        {"readme.txt", 2, "White", Draw::RGB8(0xff, 0xff, 0xff)},
        {"report.doc", 148, "Blue", Draw::RGB8(0, 0, 0xff)},
        {"setup.exe", 1024, "Red", Draw::RGB8(0xff, 0, 0)},
        {"notes.txt", 7, "Green", Draw::RGB8(0, 0x80, 0)},
        {"calc.exe", 96, "Grey", Draw::RGB8(0x80, 0x80, 0x80)},
        {"A file with a name too long for its column.txt", 12, "Purple",
         Draw::RGB8(0x80, 0, 0x80)},
    };
    std::ranges::stable_sort(files, [this](const File &a, const File &b) {
      switch (sort_column_) {
      case 1:
        return a.size > b.size;
      case 2:
        return std::string_view(a.colour) < std::string_view(b.colour);
      default:
        return a.name < b.name;
      }
    });

    std::vector<ListRow> rows;
    for (const File &file : files) {
      const bool folder = file.size < 0;
      const bool program = file.name.ends_with(".exe");
      auto icon = folder    ? SmallIcons::Folder()
                  : program ? SmallIcons::Program()
                            : SmallIcons::Document();
      rows.push_back({
          std::make_shared<IconTextCell>(std::move(icon), file.name),
          MakeTextCell(folder ? "" : std::to_string(file.size) + " KB"),
          std::make_shared<SwatchCell>(file.color, file.colour),
      });
    }
    list_.SetRows(std::move(rows));
  }

  Status status_;
  ListView list_;
  Button header_, fit_;
  std::size_t sort_column_ = 0;
  bool header_visible_ = true;
};

// A list of the font files, one of the sizes in the selected file, and a label
// to try them on.
class FontsPanel : public DemoPanel {
public:
  FontsPanel(Fonts fonts, Status status)
      : DemoPanel(kPanelFlags, "Fonts", {180, 120}, {310, 270},
                  std::move(fonts)),
        status_(std::move(status)) {
    files_.SetFont(list_font_);
    files_.SetItems(ListFontFiles());
    files_.SetOnSelect(std::bind_front(&FontsPanel::ShowSizes, this));
    files_.SetOnOpen([this](std::size_t) { LoadSelected(); });
    Add(files_, 10, 10, 190, 170);

    AddButton(load_, "Load", 212, 10, 88,
              std::bind_front(&FontsPanel::LoadSelected, this));

    AddLabel(sizes_label_, "Size:", 212, 44, 88);
    sizes_.SetFont(list_font_);
    sizes_.SetOnOpen([this](std::size_t) { LoadSelected(); });
    Add(sizes_, 212, 62, 88, 118);

    sample_.SetFont(font_);
    sample_.SetText("The quick brown fox 0123456789");
    sample_.SetAlign(TextAlign::kCenter);
    sample_.SetBackground(Draw::RGB8(0xc0, 0xc0, 0xc0));
    Add(sample_, 10, 190, 290, 70);

    files_.Focus(); // so the arrow keys work once the frame is active
  }

private:
  // Lists the sizes in the file and selects the first.
  void ShowSizes(std::size_t file) {
    const std::string path = (GetFontDirectory() / files_.GetText(file)).string();
    fonts_.clear();
    std::vector<std::string> sizes;
    const int count = Draw::Text::Font::CountFaces(path);
    for (int i = 0; i < count; ++i) {
      if (auto font = Draw::Text::Font::Load(path, 0, i)) {
        sizes.push_back(std::to_string(font->GetPixelSize()) + " px");
        fonts_.push_back(std::move(font));
      }
    }
    sizes_.SetItems(std::move(sizes));
    if (!fonts_.empty()) {
      sizes_.SetSelected(0);
    }
  }

  void LoadSelected() {
    const auto file = files_.GetSelected();
    if (!file) {
      status_("Select a font first");
      return;
    }
    const auto size = sizes_.GetSelected();
    if (!size) {
      status_("Can't load " + files_.GetText(*file)); // e.g. a vector font
      return;
    }
    sample_.SetFont(fonts_[*size]);
    status_("Loaded " + files_.GetText(*file) + ", " + sizes_.GetText(*size));
  }

  Status status_;
  ListView files_;
  Button load_;
  Label sizes_label_;
  ListView sizes_;
  std::vector<FontPtr> fonts_; // the selected file's, as in sizes_
  Label sample_;
};

// A scroll area with controls all over, and frames inside this frame.
class ScrollPanel : public DemoPanel {
public:
  ScrollPanel(Fonts fonts, Status status)
      : DemoPanel(kPanelFlags, "Scroll area", {60, 200}, {330, 190},
                  std::move(fonts)) {
    area_.SetParent(&frame_);
    hint_.SetFont(font_);
    hint_.SetText("Drag the frames around, or past the edges");
    hint_.SetParent(&area_);
    hint_.SetPosition({10, 8});
    hint_.SizeToText();

    far_.SetFont(font_);
    far_.SetText("Far away");
    far_.SetOnClick([status] { status("Found the far button"); });
    far_.SetParent(&area_);
    far_.SetBounds({480, 320}, {100, 24});

    int next = 0;
    for (Frame &inner : inner_) {
      inner.SetFont(font_);
      inner.SetText("Inner " + std::to_string(++next));
      inner.SetParent(&area_);
      inner.SetBounds(MakePoint(130 * next - 110, 30 * next),
                      MakeSize(150, 90));
    }
    inner_edit_.SetFont(font_);
    inner_edit_.SetText("Focus me");
    inner_edit_.SetParent(&inner_[0]);
    const Point client = inner_[0].GetClientOffset();
    inner_edit_.SetBounds(
        MakePoint(client.x + 8, client.y + 8),
        MakeSize(110, inner_edit_.GetPreferredSize({}).height));
    inner_[0].Activate();

    frame_.SetOnLayoutChanged(std::bind_front(&ScrollPanel::Layout, this));
    Layout();
  }

private:
  void Layout() {
    const Rectangle area = frame_.GetContentArea();
    area_.SetBounds(MakePoint(area.x, area.y),
                    MakeSize(area.width, area.height));
  }

  ScrollArea area_;
  Label hint_;
  Button far_;
  std::array<Frame, 2> inner_{Frame(kPanelFlags), Frame(kPanelFlags)};
  EditBox inner_edit_;
};

// Text that wraps to the frame's width; resize it to see.
class TextPanel : public DemoPanel {
public:
  explicit TextPanel(Fonts fonts)
      : DemoPanel(kPanelFlags, "Multiline label", {240, 30}, {260, 180},
                  std::move(fonts)) {
    text_.SetFont(font_);
    text_.SetText("This text is wrapped between words to the width of the "
                  "frame. Make the frame narrower or wider to see it "
                  "change.\n\nThis is another paragraph, after an empty line. "
                  "AWordThatIsTooLongForALineIsSplitWhereverTheLineEnds.");
    text_.SetParent(&frame_);
    AddButton(align_, "Left", 10, 8, 100,
              std::bind_front(&TextPanel::NextAlign, this));
    frame_.SetOnLayoutChanged(std::bind_front(&TextPanel::Layout, this));
    Layout();
  }

private:
  void NextAlign() {
    switch (text_.GetAlign()) {
    case TextAlign::kLeft:
      text_.SetAlign(TextAlign::kCenter);
      align_.SetText("Centred");
      break;
    case TextAlign::kCenter:
      text_.SetAlign(TextAlign::kRight);
      align_.SetText("Right");
      break;
    case TextAlign::kRight:
      text_.SetAlign(TextAlign::kLeft);
      align_.SetText("Left");
      break;
    }
  }

  void Layout() {
    const Size size = frame_.GetClientSize();
    constexpr int kTop = 42; // below the button
    Add(text_, 10, kTop, size.width - 20, size.height - kTop - 10);
    Add(align_, 10, 8, 100, 24); // the client area may have moved
  }

  MultilineLabel text_;
  Button align_; // its text is how the label is aligned
};

// A frame that looks like a dialog. It doesn't keep input from the others.
class DialogPanel : public DemoPanel {
public:
  explicit DialogPanel(Fonts fonts)
      : DemoPanel(FrameFlags(FrameFlag::kModal) | FrameFlag::kMenu |
                      FrameFlag::kMovable | FrameFlag::kChild,
                  "Dialog", {430, 250}, {230, 80}, std::move(fonts)) {
    AddLabel(text_, "A frame with the modal border", 10, 12, 210);
    text_.SetAlign(TextAlign::kCenter);
    AddButton(ok_, "OK", 79, 44, 72,
              std::bind_front(&Frame::RequestClose, &frame_));
    ok_.Focus();
  }

private:
  Label text_;
  Button ok_;
};

} // namespace

// ---- The window ------------------------------------------------------------

ControlsDemo::ControlsDemo(Control &root, WindowManager &windows,
                           std::unique_ptr<Draw::Surface> surface, FontPtr font,
                           FontPtr light, FontPtr control)
    : windows_(windows), frame_(SW_NORMAL) {
  frame_.SetVisible(false);
  frame_.SetFont(font);
  frame_.SetText("Controls Demo");
  frame_.SetParent(&root);
  frame_.SetSurface(std::move(surface));
  frame_.SetSize({720, 520});
  frame_.SetPosition(root.GetCentered(&frame_));
  frame_.SetOnMinimize(std::bind_front(&ControlsDemo::OnMinimize, this));
  frame_.SetOnClose(std::bind_front(&ControlsDemo::OnClose, this));
  frame_.SetOnLayoutChanged(std::bind_front(&ControlsDemo::Layout, this));

  menu_bar_.SetFont(font);
  menu_bar_.SetParent(&frame_);
  status_.SetFont(control);
  status_.SetText("Ready");
  status_.SetBackground(Draw::RGB8(0xc0, 0xc0, 0xc0));
  status_.SetParent(&frame_);
  status_line_.SetBackground(&Draw::Theme::line);
  status_line_.SetParent(&frame_);
  workspace_.SetParent(&frame_);
  Layout();

  const Status status = std::bind_front(&ControlsDemo::SetStatus, this);
  const Fonts fonts{font, light, control};
  auto icons = std::make_unique<IconsPanel>(fonts, status);

  Menu &file = menu_bar_.AddMenu("&File");
  file.AddItem("&Close", std::bind_front(&Frame::RequestClose, &frame_))
      .SetShortcutText("Alt+F4");

  Menu &view = menu_bar_.AddMenu("&View");
  status_item_ = &view.AddItem(
      "&Status Line", std::bind_front(&ControlsDemo::ToggleStatusLine, this));
  status_item_->SetChecked(true);

  Menu &icon_menu = menu_bar_.AddMenu("&Icons");
  icon_menu.AddItem("&Add", std::bind_front(&IconsPanel::AddIcon, icons.get()));
  icon_menu.AddItem("Remove &Selected",
                    std::bind_front(&IconsPanel::RemoveSelected, icons.get()));
  icon_menu.AddSeparator();
  using enum IconView::Layout;
  for (const auto &[text, layout] :
       {std::pair{"&Rows", kRows}, std::pair{"Rows from the &Bottom", kRowsUp},
        std::pair{"&Columns", kColumns}, std::pair{"&Free", kFree}}) {
    // One of them is checked at a time.
    MenuItem &item = icon_menu.AddItem(text);
    item.SetOnClick([this, &item, layout, panel = icons.get()] {
      panel->SetLayout(layout);
      for (MenuItem *other : layout_items_) {
        other->SetChecked(other == &item);
      }
    });
    item.SetChecked(layout == kRows); // what it starts with
    layout_items_.push_back(&item);
  }

  Menu &window = menu_bar_.AddMenu("&Window");
  menu_bar_.AddMenu("Disabled");
  menu_bar_.SetMenuEnabled(menu_bar_.GetMenuCount() - 1, false);

  AddPanel(std::move(icons), window);
  AddPanel(std::make_unique<DialogPanel>(fonts), window);
  AddPanel(std::make_unique<ScrollPanel>(fonts, status), window);
  AddPanel(std::make_unique<ListPanel>(fonts, status), window);
  AddPanel(std::make_unique<ColumnsPanel>(fonts, status), window);
  AddPanel(std::make_unique<TextPanel>(fonts), window);
  AddPanel(std::make_unique<FontsPanel>(fonts, status), window);
  AddPanel(std::make_unique<BasicsPanel>(fonts, status), window);
  ShowPanel(*panels_.back());
}

ControlsDemo::~ControlsDemo() = default;

void ControlsDemo::Open() {
  windows_.Unminimize(frame_); // does nothing if it isn't minimized
  frame_.SetVisible(true);
  frame_.Activate();
}

void ControlsDemo::OnMinimize() { windows_.Minimize(frame_); }

void ControlsDemo::OnClose() { windows_.Hide(frame_); }

void ControlsDemo::Layout() {
  const Point client = frame_.GetClientOffset();
  const Size size = frame_.GetClientSize();
  const int bar = menu_bar_.GetPreferredHeight();
  constexpr int kStatusHeight = 20;
  const int below = status_.IsVisible() ? kStatusHeight + 1 : 0;
  menu_bar_.SetBounds(client, MakeSize(size.width, bar));
  workspace_.SetBounds(MakePoint(client.x, client.y + bar),
                       MakeSize(size.width, size.height - bar - below));
  status_line_.SetBounds(
      MakePoint(client.x, client.y + size.height - kStatusHeight - 1),
      MakeSize(size.width, 1));
  status_.SetBounds(MakePoint(client.x, client.y + size.height - kStatusHeight),
                    MakeSize(size.width, kStatusHeight));
}

void ControlsDemo::SetStatus(std::string text) {
  status_.SetText(std::move(text));
}

void ControlsDemo::ToggleStatusLine() {
  status_.SetVisible(!status_.IsVisible());
  status_line_.SetVisible(status_.IsVisible());
  status_item_->SetChecked(status_.IsVisible());
  Layout();
}

void ControlsDemo::AddPanel(std::unique_ptr<DemoPanel> panel, Menu &menu) {
  DemoPanel &added = *panels_.emplace_back(std::move(panel));
  Frame &frame = added.GetFrame();
  frame.SetParent(&workspace_);
  // Maximized, it hands its system menu box and button to our menu bar.
  frame.SetMenuBarHost(&menu_bar_);
  frame.SetOnClose(
      std::bind_front(&ControlsDemo::HidePanel, this, std::ref(added)));
  MenuItem &item =
      menu.AddItem(frame.GetText(), std::bind_front(&ControlsDemo::ShowPanel,
                                                    this, std::ref(added)));
  frame.SetOnActiveChanged(std::bind_front(&MenuItem::SetChecked, &item));
}

void ControlsDemo::ShowPanel(DemoPanel &panel) {
  panel.GetFrame().SetVisible(true);
  panel.GetFrame().Activate();
}

void ControlsDemo::HidePanel(DemoPanel &panel) {
  panel.GetFrame().SetVisible(false);
  panel.GetFrame().SetActive(false);
  // The next one down takes over.
  const auto &children = workspace_.GetChildren();
  for (std::size_t i = children.size(); i-- > 0;) {
    if (auto *frame = dynamic_cast<Frame *>(children[i]);
        frame && frame->IsVisible()) {
      frame->Activate();
      return;
    }
  }
}

} // namespace NC::Winland::Desktop
