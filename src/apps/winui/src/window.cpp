#include "window.hpp"

#include <shellapi.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <memory>
#include <sstream>
#include <tuple>

#include "diadraw/base/text.hpp"
#include "diadraw/diadraw.h"
#include "diadraw/dsl/highlight.hpp"
#include "files.hpp"
#include "host/about.hpp"
#include "host/canvas_help.hpp"
#include "host/credits.hpp"
#include "host/examples.hpp"
#include "host/feedback.hpp"
#include "host/settings.hpp"
#include "host/styles.hpp"

namespace dd::winui {

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;
using namespace winrt::Microsoft::UI::Xaml::Input;
namespace text = winrt::Microsoft::UI::Text;
using winrt::Windows::System::VirtualKey;
using winrt::Windows::System::VirtualKeyModifiers;
using Color = winrt::Windows::UI::Color;

namespace {

const char* kDefaultText =
    "model {\n  user = person \"Customer\"\n  shop = system \"Shop\"\n  user -> shop \"browses\"\n}\n";

constexpr Color kText{255, 31, 31, 31};
constexpr Color kError{255, 229, 52, 29};
constexpr Color kWarning{255, 224, 138, 0};

std::optional<Color> colour_of(dd::dsl::TokenKind kind) {
  using K = dd::dsl::TokenKind;
  switch (kind) {
    case K::Comment: return Color{255, 142, 142, 147};
    case K::String: return Color{255, 209, 47, 27};
    case K::Number: return Color{255, 194, 107, 0};
    case K::Keyword: return Color{255, 155, 35, 147};
    case K::Kind: return Color{255, 15, 127, 140};
    case K::Definition: return Color{255, 11, 79, 214};
    case K::Operator:
    case K::Bracket: return Color{255, 110, 110, 115};
    case K::Name: return std::nullopt;
  }
  return std::nullopt;
}

/// UTF-16 offset of each UTF-8 byte offset of `text` (what the text box counts).
std::vector<int> utf16_map(const std::string& text) {
  std::vector<int> map(text.size() + 1);
  int unit = 0;
  for (std::size_t i = 0; i < text.size(); ++i) {
    map[i] = unit;
    auto c = static_cast<unsigned char>(text[i]);
    if ((c & 0xC0) != 0x80) unit += c >= 0xF0 ? 2 : 1;
  }
  map[text.size()] = unit;
  return map;
}

/// The width of the bar between two panes.
constexpr double kDividerWidth = 8;
/// The narrowest a divider drag, or a side shown again, leaves the canvas.
constexpr double kCanvasMin = 160;

MenuFlyoutItem menu_item(const wchar_t* label, std::function<void()> action, VirtualKey key = VirtualKey::None,
                         VirtualKeyModifiers modifiers = VirtualKeyModifiers::Control) {
  MenuFlyoutItem item;
  item.Text(label);
  item.Click([action](auto const&, auto const&) { action(); });
  if (key != VirtualKey::None) {
    KeyboardAccelerator accelerator;
    accelerator.Key(key);
    accelerator.Modifiers(modifiers);
    item.KeyboardAccelerators().Append(accelerator);
  }
  return item;
}

/// "Windows 11 (build 26100)": RtlGetVersion, since GetVersionEx reports what the manifest asks for.
std::string windows_version() {
  using RtlGetVersionFn = LONG(WINAPI*)(OSVERSIONINFOW*);
  OSVERSIONINFOW info{};
  info.dwOSVersionInfoSize = sizeof(info);
  HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
  auto get = ntdll ? reinterpret_cast<RtlGetVersionFn>(GetProcAddress(ntdll, "RtlGetVersion")) : nullptr;
  if (!get || get(&info) != 0) return "Windows";
  // Windows 11 still reports 10.0; its builds start at 22000.
  std::string name = info.dwMajorVersion == 10
                         ? (info.dwBuildNumber >= 22000 ? "Windows 11" : "Windows 10")
                         : "Windows " + std::to_string(info.dwMajorVersion) + "." + std::to_string(info.dwMinorVersion);
  return name + " (build " + std::to_string(info.dwBuildNumber) + ")";
}

/// Opens the issue form for `kind` in the browser, with the app, version and Windows version filled in.
void open_feedback(dd::host::FeedbackKind kind, HWND owner) {
  auto url = wide(dd::host::feedback_url(kind, {"Windows", windows_version()}));
  auto result = ShellExecuteW(nullptr, L"open", url.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
  if (reinterpret_cast<INT_PTR>(result) > 32) return;
  // No browser opened: show the address (Ctrl+C copies a message box's text).
  std::wstring text = L"Could not open a web browser. Open this address to report it:\n\n";
  text += url.c_str();
  MessageBoxW(owner, text.c_str(), L"DiaDraw", MB_OK | MB_ICONWARNING);
}

/// A divider in `panes`' column `column`: a bar with a grip of three dots in its middle, as on the
/// other platforms. Dragging it sets the width of `pane`, the column beside it (on its left when
/// `pane_on_left`, else on its right); a drag leaves the canvas in `canvas` at least 160 wide.
Grid add_divider(Grid const& panes, int32_t column, ColumnDefinition const& pane, ColumnDefinition const& canvas,
                 bool pane_on_left) {
  Grid grip;
  grip.Background(Media::SolidColorBrush(Color{255, 0xf3, 0xf3, 0xf3}));
  grip.BorderBrush(Media::SolidColorBrush(Color{255, 0xd0, 0xd0, 0xd0}));
  grip.BorderThickness(ThicknessHelper::FromLengths(1, 0, 1, 0));
  StackPanel dots;
  dots.Spacing(4);
  dots.VerticalAlignment(VerticalAlignment::Center);
  dots.HorizontalAlignment(HorizontalAlignment::Center);
  for (int i = 0; i < 3; ++i) {
    Shapes::Ellipse dot;
    dot.Width(3);
    dot.Height(3);
    dot.Fill(Media::SolidColorBrush(Color{255, 0x70, 0x70, 0x70}));
    dots.Children().Append(dot);
  }
  grip.Children().Append(dots);
  // A protected property: set through its interface, since the grip is no subclass of its own.
  if (auto element = grip.try_as<IUIElementProtected>())
    element.ProtectedCursor(winrt::Microsoft::UI::Input::InputSystemCursor::Create(
        winrt::Microsoft::UI::Input::InputSystemCursorShape::SizeWestEast));
  Grid::SetColumn(grip, column);
  panes.Children().Append(grip);

  struct Drag {
    bool active = false;
    double x = 0, width = 0;
  };
  auto drag = std::make_shared<Drag>();
  // `panes` owns the grip, so the handlers hold weak references to it (no reference cycle).
  winrt::weak_ref<Grid> weak_panes = panes;
  grip.PointerPressed([drag, weak_panes, pane](auto const& sender, PointerRoutedEventArgs const& e) {
    auto owner = weak_panes.get();
    if (!owner) return;
    auto point = e.GetCurrentPoint(owner);
    if (!point.Properties().IsLeftButtonPressed()) return;  // as the canvas: left button only
    sender.as<UIElement>().CapturePointer(e.Pointer());
    *drag = {true, point.Position().X, pane.ActualWidth()};
    e.Handled(true);
  });
  grip.PointerMoved([drag, weak_panes, pane, canvas, pane_on_left](auto const&, PointerRoutedEventArgs const& e) {
    auto owner = weak_panes.get();
    if (!drag->active || !owner) return;
    double max = std::max(pane.MinWidth(), pane.ActualWidth() + canvas.ActualWidth() - kCanvasMin);
    double moved = e.GetCurrentPoint(owner).Position().X - drag->x;
    double width = drag->width + (pane_on_left ? moved : -moved);
    pane.Width(GridLengthHelper::FromPixels(std::clamp(width, pane.MinWidth(), max)));
    e.Handled(true);
  });
  grip.PointerReleased([drag](auto const& sender, PointerRoutedEventArgs const& e) {
    drag->active = false;
    sender.as<UIElement>().ReleasePointerCapture(e.Pointer());
    e.Handled(true);
  });
  grip.PointerCaptureLost([drag](auto const&, auto const&) { drag->active = false; });
  return grip;
}

/// Help › About DiaDraw: the name, version, project page, licence and the open-source software the
/// app ships, with the address of the full list (its Credits page).
void show_about(HWND owner) {
  std::string text = std::string("DiaDraw ") + dd_version() + "\n\n" + dd::host::kSummary + "\n\n" +
                     dd::host::kProjectUrl + "\n\n" + dd::host::kCopyright + "\nFree software under the " +
                     dd::host::kLicense + ".\n\nOpen-source software:\n";
  for (const auto& credit : dd::host::credits_for("winui")) text += "  " + dd::host::credit_label(credit) + "\n";
  text += std::string("\nEverything DiaDraw uses, and what for:\n") + dd::host::kCreditsUrl;
  auto wtext = wide(text);
  MessageBoxW(owner, wtext.c_str(), L"About DiaDraw", MB_OK | MB_ICONINFORMATION);
}

}  // namespace

DocumentWindow::DocumentWindow(AppActions actions, std::string path, const std::string& text)
    : actions_(std::move(actions)), path_(std::move(path)) {
  // Light theme: the syntax colours are chosen for a light background.
  root_.RequestedTheme(ElementTheme::Light);
  root_.Background(Media::SolidColorBrush(Color{255, 255, 255, 255}));
  RowDefinition bar, content, status;
  bar.Height(GridLengthHelper::Auto());
  content.Height(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
  status.Height(GridLengthHelper::Auto());
  root_.RowDefinitions().Append(bar);
  root_.RowDefinitions().Append(content);
  root_.RowDefinitions().Append(status);

  auto toolbar = build_toolbar();
  Grid::SetRow(toolbar.as<FrameworkElement>(), 0);
  root_.Children().Append(toolbar);

  // Text | canvas | side panel, with a movable divider between each two, as the macOS app's split
  // view: the text starts at 440 and never drags narrower than 280, the panel starts at 280 and
  // never drags narrower than 240, and the canvas takes whatever the window gains or loses.
  Grid panes;
  ColumnDefinition right;
  auto& left = text_side_.column;
  auto& side = panel_side_.column;
  text_side_.width = 440;
  panel_side_.width = 280;
  left.Width(GridLengthHelper::FromPixels(text_side_.width));
  left.MinWidth(280);
  text_side_.divider.Width(GridLengthHelper::FromPixels(kDividerWidth));
  right.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
  panel_side_.divider.Width(GridLengthHelper::FromPixels(kDividerWidth));
  side.Width(GridLengthHelper::FromPixels(panel_side_.width));
  side.MinWidth(240);
  for (const auto& column : {left, text_side_.divider, right, panel_side_.divider, side})
    panes.ColumnDefinitions().Append(column);
  text_.FontFamily(Media::FontFamily(L"Consolas"));
  text_.FontSize(13);
  text_.TextWrapping(TextWrapping::NoWrap);
  text_.IsSpellCheckEnabled(false);
  text_.IsTextPredictionEnabled(false);
  text_.ClipboardCopyFormat(RichEditClipboardFormat::PlainText);
  text_.BorderThickness(ThicknessHelper::FromUniformLength(0));
  ScrollViewer::SetHorizontalScrollBarVisibility(text_, ScrollBarVisibility::Auto);
  text_.Document().UndoLimit(0);  // the window keeps the undo history
  // Ctrl+B is View › Show Text Pane, not bold: the text is plain.
  text_.DisabledFormattingAccelerators(DisabledFormattingAccelerators::All);
  // The fold markers in a gutter left of the text.
  Grid text_pane;
  ColumnDefinition gutter_column, text_column;
  gutter_column.Width(GridLengthHelper::Auto());
  text_column.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
  text_pane.ColumnDefinitions().Append(gutter_column);
  text_pane.ColumnDefinitions().Append(text_column);
  Grid::SetColumn(folds_.gutter(), 0);
  text_pane.Children().Append(folds_.gutter());
  Grid::SetColumn(text_, 1);
  text_pane.Children().Append(text_);
  Grid::SetColumn(text_pane, 0);
  panes.Children().Append(text_pane);
  text_side_.content = text_pane;
  // The canvas column: the Add panel (collapsed until Add is pressed), then the canvas.
  Grid canvas_area;
  ColumnDefinition add_column, canvas_column;
  add_column.Width(GridLengthHelper::Auto());
  canvas_column.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
  canvas_area.ColumnDefinitions().Append(add_column);
  canvas_area.ColumnDefinitions().Append(canvas_column);
  add_panel_.chosen = [this](const std::string& kind) { add_element(kind); };
  add_panel_.closed = [this] {
    add_panel_.show(false);
    add_button_.IsChecked(false);
  };
  Grid::SetColumn(add_panel_.root(), 0);
  canvas_area.Children().Append(add_panel_.root());
  auto canvas = canvas_.root().as<FrameworkElement>();
  Grid::SetColumn(canvas, 1);
  canvas_area.Children().Append(canvas);
  Grid::SetColumn(canvas_area, 2);
  panes.Children().Append(canvas_area);
  text_side_.grip = add_divider(panes, 1, left, right, true);
  // The side panel: the inspector, or a note when there is nothing to edit.
  panels_.Children().Append(inspector_.root());
  panel_note_.TextWrapping(TextWrapping::Wrap);
  panel_note_.Opacity(0.6);
  panel_note_.Margin(ThicknessHelper::FromUniformLength(12));
  panels_.Children().Append(panel_note_);
  // Below them, the steps of the scenario a sequence view draws (hidden for other views).
  panels_.Children().Append(steps_.root());
  steps_.edit = [this](dd::editor::StepEdit edit, std::optional<std::size_t> row,
                       const std::string& typed) -> std::optional<std::string> {
    std::string before = doc_->text();
    std::optional<std::size_t> selected;
    auto result = doc_->edit_steps(edit, row, typed, &selected);
    if (!result) return result.error().message;
    apply(result, before);
    steps_.select(selected);
    return std::nullopt;
  };
  side_.Content(panels_);
  side_.HorizontalScrollBarVisibility(ScrollBarVisibility::Disabled);
  side_.VerticalScrollBarVisibility(ScrollBarVisibility::Auto);
  Grid::SetColumn(side_, 4);
  panes.Children().Append(side_);
  panel_side_.content = side_;
  panel_side_.grip = add_divider(panes, 3, side, right, false);
  Grid::SetRow(panes, 1);
  root_.Children().Append(panes);

  status_.Margin(ThicknessHelper::FromLengths(10, 4, 10, 4));
  status_.FontSize(12);
  status_.TextTrimming(TextTrimming::CharacterEllipsis);
  Grid::SetRow(status_, 2);
  root_.Children().Append(status_);

  window_.Content(root_);
  window_.AppWindow().Resize(winrt::Windows::Graphics::SizeInt32{1280, 800});
  window_.AppWindow().SetIcon(wide(executable_dir() + "/DiaDraw.ico"));

  // Typing: the document follows after a short pause; Ctrl+Z / Ctrl+Y use the window's history.
  timer_ = window_.DispatcherQueue().CreateTimer();
  timer_.Interval(std::chrono::milliseconds(60));
  timer_.IsRepeating(false);
  timer_.Tick([this](auto const&, auto const&) { sync_from_text(); });
  text_.TextChanged([this](auto const&, auto const&) {
    if (setting_) return;
    timer_.Stop();
    timer_.Start();
  });
  text_.SelectionChanged([this](auto const&, auto const&) {
    if (setting_) return;
    folds_.reveal_caret(true);
    show_caret_diagnostic();
  });
  text_.PreviewKeyDown([this](auto const&, KeyRoutedEventArgs const& e) {
    auto ctrl = winrt::Microsoft::UI::Input::InputKeyboardSource::GetKeyStateForCurrentThread(VirtualKey::Control);
    if ((ctrl & winrt::Windows::UI::Core::CoreVirtualKeyStates::Down) != winrt::Windows::UI::Core::CoreVirtualKeyStates::Down)
      return;
    if (e.Key() == VirtualKey::Z) {
      undo();
      e.Handled(true);
    } else if (e.Key() == VirtualKey::Y) {
      redo();
      e.Handled(true);
    }
  });

  // Canvas gestures become document changes.
  auto& c = canvas_.canvas().callbacks;
  c.selected = [this](const dd::editor::Selection& s) {
    inspect();
    if (s.elements.size() != 1) return;
    auto span = doc_->declaration_of(s.elements[0]);
    if (!span) return;
    const std::string& t = doc_->text();
    auto selection = text_.Document().Selection();
    setting_ = true;
    selection.SetRange(static_cast<int>(dd::utf16_offset(t, span->from)), static_cast<int>(dd::utf16_offset(t, span->to)));
    selection.ScrollIntoView(text::PointOptions::None);
    setting_ = false;
    folds_.reveal_caret();
  };
  auto run = [this](auto f) {
    std::string before = doc_->text();
    apply(f(), before);
  };
  c.dropped = [this, run](const std::string& id, const dd::Box& box, bool freeform) {
    run([&] { return doc_->drop(id, box, freeform); });
  };
  c.moved = [this, run](const std::vector<std::string>& ids, const dd::Point& offset) {
    run([&] { return doc_->move(ids, offset); });
  };
  c.resized = [this, run](const std::string& id, const dd::Box& box) { run([&] { return doc_->resize(id, box); }); };
  c.fitted = [this, run](const std::string& id) { run([&] { return doc_->fit({id}); }); };
  c.rotated = [this, run](const std::string& id, double degrees) { run([&] { return doc_->rotate(id, degrees); }); };
  c.rerouted = [this, run](const std::string& id, const std::vector<dd::Point>& points) {
    run([&] { return doc_->reroute(id, points); });
  };
  c.connected = [this, run](const std::string& a, const std::string& b) { run([&] { return doc_->connect(a, b); }); };
  c.reconnected = [this](const std::string& id, dd::editor::End end, const std::string& element) {
    std::string after, before = doc_->text();
    apply(doc_->reconnect(id, end, element, &after), before);
    // The line stays selected under its new id (a derived id follows its endpoints).
    if (!after.empty()) {
      canvas_.canvas().set_selection({{}, {after}});
      canvas_.redraw();
      inspect();
    }
  };
  c.renamed = [this, run](const std::string& id, const std::string& name) { run([&] { return doc_->rename(id, name); }); };
  c.relabelled = [this, run](const std::string& id, const std::optional<std::string>& label) {
    run([&] { return doc_->relabel(id, label); });
  };
  c.deleted = [this, run](const dd::editor::Selection& s) { run([&] { return doc_->remove(s); }); };

  // Inspector edits become document changes too.
  // A new id (an element's Id, a relationship's name) keeps the item selected under it. It is
  // selected before the change is applied, so the refresh that applying runs shows it at once
  // rather than hiding the inspector (and the field being typed in) for the old id.
  inspector_.committed = [this](const dd::host::ElementFields& fields) {
    sync_from_text();  // the change is computed against what is typed
    std::string before = doc_->text(), renamed;
    auto result = doc_->update(fields, &renamed);
    if (result && *result && !renamed.empty() && renamed != fields.id) canvas_.canvas().set_selection({{renamed}, {}});
    apply(result, before);
  };
  inspector_.committed_relationship = [this](const dd::host::RelationshipFields& fields) {
    sync_from_text();
    std::string before = doc_->text(), renamed;
    auto result = doc_->update(fields, &renamed);
    if (result && *result && !renamed.empty() && renamed != fields.id) canvas_.canvas().set_selection({{}, {renamed}});
    apply(result, before);
  };
  inspector_.check = [this](const dd::host::ElementFields& fields) {
    return doc_ ? doc_->problems(fields) : std::vector<dd::editor::FieldProblem>{};
  };
  inspector_.check_relationship = [this](const dd::host::RelationshipFields& fields) {
    return doc_ ? doc_->problems(fields) : std::vector<dd::editor::FieldProblem>{};
  };

  window_.Closed([this](auto const&, auto const&) {
    canvas_.close();
    if (on_closed) on_closed();
  });

  load(text.empty() && path_.empty() ? kDefaultText : normalize_line_breaks(text));
}

UIElement DocumentWindow::build_toolbar() {
  MenuBar menu;
  MenuBarItem file;
  file.Title(L"File");
  file.Items().Append(menu_item(L"New", actions_.new_document, VirtualKey::N));
  file.Items().Append(menu_item(L"Open…", actions_.open, VirtualKey::O));
  file.Items().Append(menu_item(L"Import…", actions_.import, VirtualKey::I,
                                VirtualKeyModifiers::Control | VirtualKeyModifiers::Shift));
  file.Items().Append(menu_item(L"Import Without draw.io Properties…", actions_.import_without_drawio_properties));
  MenuFlyoutSubItem example_menu;
  example_menu.Text(L"Examples");
  for (const auto& e : dd::host::examples()) {
    winrt::hstring label = wide(std::string(e.name));
    example_menu.Items().Append(menu_item(label.c_str(), [this, name = e.name] { actions_.open_example(name); }));
  }
  file.Items().Append(example_menu);
  file.Items().Append(MenuFlyoutSeparator());
  file.Items().Append(menu_item(L"Save", [this] { save(); }, VirtualKey::S));
  file.Items().Append(menu_item(L"Save As…", [this] { save_as(); }, VirtualKey::S,
                                VirtualKeyModifiers::Control | VirtualKeyModifiers::Shift));
  file.Items().Append(menu_item(L"Cloud Storage…", [this] { show_cloud(); }));
  MenuFlyoutSubItem exports;
  exports.Text(L"Export");
  for (auto [label, ext] : {std::pair{L"SVG…", "svg"}, {L"PNG…", "png"}, {L"PDF…", "pdf"}, {L"draw.io…", "drawio"},
                            {L"BPMN…", "bpmn"}})
    exports.Items().Append(menu_item(label, [this, e = std::string(ext)] { export_as(e); }));
  file.Items().Append(exports);
  file.Items().Append(MenuFlyoutSeparator());
  file.Items().Append(menu_item(L"Close", [this] { window_.Close(); }, VirtualKey::W));
  file.Items().Append(menu_item(L"Quit", actions_.quit, VirtualKey::Q));
  menu.Items().Append(file);

  MenuBarItem edit;
  edit.Title(L"Edit");
  edit.Items().Append(menu_item(L"Undo", [this] { undo(); }));
  edit.Items().Append(menu_item(L"Redo", [this] { redo(); }));
  edit.Items().Append(menu_item(L"Delete", [this] { canvas_.delete_selection(); }));
  edit.Items().Append(menu_item(L"Clear Canvas", [this] { ask_clear_canvas(); }));
  // F2, as VS Code and the other apps rename: the element named at the text cursor, or the one
  // selected on the canvas.
  edit.Items().Append(menu_item(L"Rename Element…", [this] { ask_rename_element(); }, VirtualKey::F2,
                                VirtualKeyModifiers::None));
  edit.Items().Append(menu_item(L"Add Port", [this] { ask_add_port(); }));
  edit.Items().Append(menu_item(L"Size to Fit Content", [this] {
    std::vector<std::string> elements = canvas_.canvas().selection().elements;
    std::string before = doc_->text();
    apply(doc_->fit(elements), before);
  }));
  edit.Items().Append(menu_item(L"Draw as Connectors…", [this] { ask_connector_label(); }));
  edit.Items().Append(menu_item(L"Draw as Line", [this] {
    // A copy of the id: set_connector syncs the text first, and the refresh replaces the selection.
    auto line = dd::host::selected_line(canvas_.canvas().selection());
    if (!line) return flash("Select one line to draw it as a line again", true);
    set_connector(*line, std::nullopt);
  }));
  edit.Items().Append(MenuFlyoutSeparator());
  // The text: Format Document (Shift+Alt+F, as in VS Code and the web app) and its settings.
  edit.Items().Append(menu_item(L"Format Document", [this] { format_text(); }, VirtualKey::F,
                                VirtualKeyModifiers::Shift | VirtualKeyModifiers::Menu));
  MenuFlyoutSubItem indent;
  indent.Text(L"Indent Size");
  for (int size : dd::host::kIndentSizes) {
    RadioMenuFlyoutItem item;
    item.Text(winrt::to_hstring(size));
    item.GroupName(L"indent-size");
    item.Click([this, size](auto const&, auto const&) { set_indent_size(size, true); });
    indent.Items().Append(item);
    indent_items_.push_back(item);
  }
  edit.Items().Append(indent);
  set_indent_size(dd::host::read_indent_size(), false);
  MenuFlyoutSubItem wraps;
  wraps.Text(L"Wrap Properties");
  for (const auto& choice : dd::host::kWrapChoices) {
    RadioMenuFlyoutItem item;
    item.Text(winrt::to_hstring(choice.label));
    item.GroupName(L"wrap");
    item.Click([this, &choice](auto const&, auto const&) { set_wrap(choice, true); });
    wraps.Items().Append(item);
    wrap_items_.push_back(item);
  }
  edit.Items().Append(wraps);
  set_wrap(dd::host::read_wrap(), false);
  menu.Items().Append(edit);

  MenuBarItem view;
  view.Title(L"View");
  view.Items().Append(menu_item(L"Zoom In", [this] { canvas_.set_zoom(canvas_.zoom() * 1.25); }, VirtualKey::Add));
  view.Items().Append(menu_item(L"Zoom Out", [this] { canvas_.set_zoom(canvas_.zoom() / 1.25); }, VirtualKey::Subtract));
  view.Items().Append(menu_item(L"Actual Size", [this] { canvas_.set_zoom(1); }, VirtualKey::Number0));
  view.Items().Append(MenuFlyoutSeparator());
  // No Ctrl+Alt shortcut: Windows reports AltGr as Ctrl+Alt, and AltGr+N types a letter on
  // some layouts (Polish ń).
  view.Items().Append(menu_item(L"New View…", [this] { ask_new_view(); }));
  view.Items().Append(menu_item(L"Rename View…", [this] { ask_rename_view(); }));
  remove_view_item_ = menu_item(L"Remove View", [this] { remove_view(); });
  view.Items().Append(remove_view_item_);
  view.Items().Append(menu_item(L"Open Inside", [this] { ask_open_inside(); }));
  view.Items().Append(MenuFlyoutSeparator());
  // The grid, every 10 diagram units: drags, resizes and bend points line up with it.
  grid_item_.Text(L"Show Grid");
  grid_item_.Click([this](auto const&, auto const&) {
    // The canvas decides and the check mark follows it, whenever the item flips its own.
    canvas_.canvas().set_grid(canvas_.canvas().grid() > 0 ? 0 : 10);
    grid_item_.IsChecked(canvas_.canvas().grid() > 0);
    canvas_.redraw();
  });
  view.Items().Append(grid_item_);
  view.Items().Append(MenuFlyoutSeparator());
  // The window's two sides, as VS Code's side bars: Ctrl+B the text, Ctrl+Shift+B the properties
  // (not Ctrl+Alt+B, which AltGr+B is on some layouts).
  for (auto [side, label, modifiers] :
       {std::tuple{&text_side_, L"Show Text Pane", VirtualKeyModifiers::Control},
        std::tuple{&panel_side_, L"Show Properties Panel", VirtualKeyModifiers::Control | VirtualKeyModifiers::Shift}}) {
    side->item.Text(label);
    side->item.IsChecked(true);
    KeyboardAccelerator accelerator;
    accelerator.Key(VirtualKey::B);
    accelerator.Modifiers(modifiers);
    side->item.KeyboardAccelerators().Append(accelerator);
    // The item flips its own check mark; the side decides it.
    side->item.Click([this, side](auto const&, auto const&) { show_side(*side, !shown(*side)); });
    view.Items().Append(side->item);
  }
  menu.Items().Append(view);

  MenuBarItem help;
  help.Title(L"Help");
  help.Items().Append(menu_item(L"Mouse and Keyboard", [this] { show_help(); }, VirtualKey::F1,
                                VirtualKeyModifiers::None));
  help.Items().Append(MenuFlyoutSeparator());
  help.Items().Append(menu_item(L"Report a Bug…", [this] { open_feedback(dd::host::FeedbackKind::Bug, handle_of(window_)); }));
  help.Items().Append(menu_item(L"Give Feedback…", [this] { open_feedback(dd::host::FeedbackKind::Feedback, handle_of(window_)); }));
  help.Items().Append(MenuFlyoutSeparator());
  help.Items().Append(menu_item(L"About DiaDraw", [this] { show_about(handle_of(window_)); }));
  menu.Items().Append(help);

  views_.MinWidth(180);
  views_.SelectionChanged([this](auto const&, auto const&) {
    if (updating_views_) return;
    int i = views_.SelectedIndex();
    if (i >= 0 && i < static_cast<int>(doc_->views().size())) {
      doc_->choose_view(doc_->views()[i]);
      refresh();
    }
  });
  notations_.MinWidth(150);
  ToolTipService::SetToolTip(notations_, winrt::box_value(L"How this view draws its libraries' kinds"));
  notations_.SelectionChanged([this](auto const&, auto const&) {
    if (updating_views_) return;
    int i = notations_.SelectedIndex();
    if (i == 0) set_notation("");
    else if (i > 0 && i <= static_cast<int>(notation_refs_.size())) set_notation(notation_refs_[i - 1]);
  });
  // Beside the picker: add, rename and remove views.
  MenuFlyout view_actions;
  view_actions.Items().Append(menu_item(L"New View…", [this] { ask_new_view(); }));
  view_actions.Items().Append(menu_item(L"Rename View…", [this] { ask_rename_view(); }));
  remove_view_button_item_ = menu_item(L"Remove View", [this] { remove_view(); });
  view_actions.Items().Append(remove_view_button_item_);
  view_actions.Items().Append(menu_item(L"Open Inside", [this] { ask_open_inside(); }));
  DropDownButton view_button;
  view_button.Content(winrt::box_value(L"\u22EF"));  // ⋯
  view_button.Flyout(view_actions);
  ToolTipService::SetToolTip(view_button,
                             winrt::box_value(L"Add, rename or remove views, or open what an element holds"));
  // Add: shows the panel of kinds beside the canvas, where clicking one adds an element of it.
  add_button_.Content(winrt::box_value(L"Add"));
  ToolTipService::SetToolTip(add_button_, winrt::box_value(L"Show the kinds of element to add, with their pictures"));
  add_button_.Click([this](auto const&, auto const&) {
    auto checked = add_button_.IsChecked();
    add_panel_.show(checked && checked.Value());
  });

  StackPanel bar;
  bar.Orientation(Orientation::Horizontal);
  bar.Spacing(8);
  bar.Padding(ThicknessHelper::FromLengths(4, 2, 8, 2));
  bar.Children().Append(menu);
  bar.Children().Append(views_);
  bar.Children().Append(view_button);
  bar.Children().Append(notations_);
  bar.Children().Append(add_button_);

  // Give Feedback: always in sight and one click away, at the right end of the toolbar.
  Button feedback;
  feedback.Content(winrt::box_value(L"Give Feedback"));
  // The accent colour, from the XAML controls' resources the app merges in (main.cpp).
  // Named in full: dd::Style (model.hpp) hides the XAML Style the using-directive brings in.
  if (auto accent = Application::Current().Resources().TryLookup(winrt::box_value(L"AccentButtonStyle")))
    if (auto style = accent.try_as<winrt::Microsoft::UI::Xaml::Style>()) feedback.Style(style);
  feedback.Click([this](auto const&, auto const&) { open_feedback(dd::host::FeedbackKind::Feedback, handle_of(window_)); });
  ToolTipService::SetToolTip(feedback,
                             winrt::box_value(L"Send an idea, a wish or anything that could be easier (opens a form on GitHub)"));
  feedback.VerticalAlignment(VerticalAlignment::Center);

  // Help: what the canvas does with the mouse and the keyboard, beside Give Feedback.
  Button help_button;  // `help` is the Help menu above, in the same scope
  help_button.Content(winrt::box_value(L"Help"));
  help_button.Click([this](auto const&, auto const&) { show_help(); });
  ToolTipService::SetToolTip(help_button, winrt::box_value(L"What the canvas does with the mouse and the keyboard"));
  help_button.VerticalAlignment(VerticalAlignment::Center);
  StackPanel end;
  end.Orientation(Orientation::Horizontal);
  end.Spacing(8);
  end.Children().Append(help_button);
  end.Children().Append(feedback);

  Grid toolbar;
  ColumnDefinition left, right;
  left.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
  right.Width(GridLengthHelper::Auto());
  toolbar.ColumnDefinitions().Append(left);
  toolbar.ColumnDefinitions().Append(right);
  toolbar.Padding(ThicknessHelper::FromLengths(0, 0, 8, 0));
  Grid::SetColumn(bar, 0);
  Grid::SetColumn(end, 1);
  toolbar.Children().Append(bar);
  toolbar.Children().Append(end);
  return toolbar;
}

void DocumentWindow::show(bool activate) {
  if (activate) {
    window_.Activate();
  } else {
    // A test run: never take focus, and ignore real pointer input (scripts call in directly).
    root_.IsHitTestVisible(false);
    window_.AppWindow().Show(false);
  }
}

// ── The text ──

std::string DocumentWindow::box_text() const {
  winrt::hstring s;
  text_.Document().GetText(text::TextGetOptions::None, s);
  std::wstring w(s);
  // RichEdit ends with a paragraph mark of its own and separates lines with \r.
  if (!w.empty() && w.back() == L'\r') w.pop_back();
  std::replace(w.begin(), w.end(), L'\r', L'\n');
  return winrt::to_string(w);
}

void DocumentWindow::set_box_text(const std::string& t) {
  setting_ = true;
  text_.Document().SetText(text::TextSetOptions::None, wide(t));
  setting_ = false;
}

void DocumentWindow::load(const std::string& t) {
  std::string file = path_.empty() ? executable_dir() + "/untitled.draw" : path_;
  doc_ = std::make_unique<dd::host::Document>(t, file);
  doc_->attach(canvas_.canvas());
  set_box_text(t);
  committed_ = saved_ = box_text();
  if (committed_ != t) doc_->set_text(committed_);
  undo_.clear();
  redo_.clear();
  update_title();
  refresh();
}

void DocumentWindow::sync_from_text() {
  timer_.Stop();
  std::string t = box_text();
  if (t == committed_) return;
  undo_.push_back(committed_);
  redo_.clear();
  committed_ = t;
  doc_->set_text(t);
  update_title();
  refresh();
}

void DocumentWindow::restore(const std::string& t) {
  int caret = text_.Document().Selection().StartPosition();
  set_box_text(t);
  committed_ = box_text();
  setting_ = true;
  text_.Document().Selection().SetRange(caret, caret);
  setting_ = false;
  doc_->set_text(committed_);
  update_title();
  refresh();
}

void DocumentWindow::undo() {
  sync_from_text();
  if (undo_.empty()) return;
  redo_.push_back(committed_);
  std::string t = std::move(undo_.back());
  undo_.pop_back();
  restore(t);
}

void DocumentWindow::redo() {
  sync_from_text();
  if (redo_.empty()) return;
  undo_.push_back(committed_);
  std::string t = std::move(redo_.back());
  redo_.pop_back();
  restore(t);
}

void DocumentWindow::apply(const Result<std::optional<dd::host::Change>>& result, const std::string& before) {
  if (!result) return flash(result.error().message, true);
  if (!*result) return;
  setting_ = true;
  auto document = text_.Document();
  for (const auto& e : (*result)->edits) {  // last first, so earlier offsets stay valid
    auto range = document.GetRange(static_cast<int>(dd::utf16_offset(before, e.from)),
                                   static_cast<int>(dd::utf16_offset(before, e.to)));
    range.SetText(text::TextSetOptions::None, wide(e.insert));
  }
  setting_ = false;
  undo_.push_back(before);
  redo_.clear();
  committed_ = box_text();
  if (committed_ != doc_->text()) restore(doc_->text());  // the box changed something; trust the document
  update_title();
  refresh();
  if ((*result)->note) flash(*(*result)->note);
}

void DocumentWindow::restyle() {
  auto document = text_.Document();
  setting_ = true;
  document.BatchDisplayUpdates();
  const std::string& t = committed_;
  auto map = utf16_map(t);
  auto all = document.GetRange(0, map[t.size()] + 1);
  all.CharacterFormat().ForegroundColor(kText);
  all.CharacterFormat().Underline(text::UnderlineType::None);
  all.CharacterFormat().Hidden(text::FormatEffect::Off);
  for (const auto& token : dd::dsl::highlight(t))
    if (auto c = colour_of(token.kind)) document.GetRange(map[token.from], map[token.to]).CharacterFormat().ForegroundColor(*c);
  for (const auto& m : marks_) {
    auto format = document.GetRange(m.from, m.to).CharacterFormat();
    format.Underline(text::UnderlineType::Wave);
    format.ForegroundColor(m.error ? kError : kWarning);
  }
  folds_.update(t, map);
  folds_.hide(document);
  document.ApplyDisplayUpdates();
  setting_ = false;
  folds_.redraw();
}

void DocumentWindow::refresh() {
  auto refreshed = doc_->refresh();
  updating_views_ = true;
  views_.Items().Clear();
  for (const auto& id : doc_->views()) views_.Items().Append(winrt::box_value(wide("view " + id)));
  const auto& views = doc_->views();
  auto it = std::find(views.begin(), views.end(), doc_->view());
  views_.SelectedIndex(it == views.end() ? -1 : static_cast<int>(it - views.begin()));
  views_.IsEnabled(views.size() > 1);  // nothing to choose between with one view
  remove_view_item_.IsEnabled(views.size() > 1);  // a document keeps one view
  remove_view_button_item_.IsEnabled(views.size() > 1);
  // The notation picker: the libraries' notations, and the one the view names if none of them is.
  // Its items are rebuilt only when that list changes.
  const dd::View* shown = doc_->session().model().views.find(doc_->view());
  const std::string current = shown && shown->notation ? *shown->notation : "";
  std::vector<std::string> refs, labels;
  for (const auto& c : doc_->notations()) {
    refs.push_back(c.value);
    labels.push_back(c.label + " (" + c.value + ")");
  }
  if (!current.empty() && std::find(refs.begin(), refs.end(), current) == refs.end()) {
    refs.push_back(current);
    labels.push_back(current);
  }
  if (refs != notation_refs_ || notations_.Items().Size() == 0) {
    notation_refs_ = std::move(refs);
    notations_.Items().Clear();
    notations_.Items().Append(winrt::box_value(L"Libraries' own drawing"));
    for (const auto& label : labels) notations_.Items().Append(winrt::box_value(wide(label)));
  }
  auto picked = std::find(notation_refs_.begin(), notation_refs_.end(), current);
  notations_.SelectedIndex(current.empty() ? 0 : static_cast<int>(picked - notation_refs_.begin()) + 1);
  notations_.Visibility(notation_refs_.empty() ? Visibility::Collapsed : Visibility::Visible);
  updating_views_ = false;
  if (refreshed.render) canvas_.show_render(*refreshed.render);
  else canvas_.clear();
  inspect();
  // A view of a scenario shows its steps in the side panel.
  bool scenario = !doc_->scenario().empty();
  steps_.show_steps(scenario ? std::optional(doc_->steps()) : std::nullopt, doc_->step_templates());

  marks_.clear();
  const std::string& t = doc_->text();
  if (t == committed_) {
    auto map = utf16_map(t);
    int length = map[t.size()];
    for (const auto& d : doc_->session().parsed().diagnostics) {
      int from = map[std::min<std::size_t>(d.span.from, t.size())];
      int to = map[std::min<std::size_t>(std::max(d.span.to, d.span.from), t.size())];
      if (to == from) {
        if (to < length) ++to;
        else if (from > 0) --from;
      }
      marks_.push_back({from, to, d.severity == dd::dsl::Severity::Error, d.message});
    }
  }
  restyle();
  summary_ = refreshed.status;
  summary_error_ = refreshed.error;
  showing_mark_ = false;
  flash(summary_, summary_error_);
  show_caret_diagnostic();
}

void DocumentWindow::inspect() {
  const auto& selection = canvas_.canvas().selection();
  std::optional<dd::host::ElementFields> element;
  std::optional<dd::host::RelationshipFields> relationship;
  if (selection.elements.size() == 1 && selection.relationships.empty())
    element = doc_->fields(selection.elements[0]);
  else if (selection.relationships.size() == 1 && selection.elements.empty())
    relationship = doc_->relationship_fields(selection.relationships[0]);
  if (element || relationship) inspector_.set_choices(doc_->choices());
  if (relationship)
    inspector_.show_fields(relationship);
  else
    inspector_.show_fields(element);
  std::size_t selected = selection.elements.size() + selection.relationships.size();
  bool note = !element && !relationship;
  panel_note_.Visibility(note ? Visibility::Visible : Visibility::Collapsed);
  if (note)
    panel_note_.Text(selected > 1    ? wide(std::to_string(selected) +
                                            " items selected. Select one element or relationship to edit its "
                                            "properties.")
                     : selected == 0 ? winrt::hstring(L"Select an element or a relationship to edit its properties.")
                                     : winrt::hstring(L"Nothing to edit here."));
}

void DocumentWindow::show_caret_diagnostic() {
  int caret = text_.Document().Selection().StartPosition();
  for (const auto& m : marks_)
    if (caret >= m.from && caret <= m.to) {
      flash((m.error ? "error: " : "warning: ") + m.message, true);
      showing_mark_ = true;
      return;
    }
  if (showing_mark_) flash(summary_, summary_error_);
  showing_mark_ = false;
}

void DocumentWindow::flash(const std::string& message, bool error) {
  status_.Text(wide(message));
  status_.Foreground(Media::SolidColorBrush(error ? kError : Color{255, 96, 96, 100}));
}

void DocumentWindow::add_element(const std::string& kind) {
  sync_from_text();
  std::string created, before = doc_->text();
  apply(doc_->add(kind, &created, canvas_.canvas().selection()), before);
  if (!created.empty()) {
    canvas_.canvas().set_selection({{created}, {}});
    canvas_.redraw();
    inspect();
  }
}

bool DocumentWindow::add_port(const std::string& owner) {
  sync_from_text();
  std::string created, before = doc_->text();
  apply(doc_->add_port(owner, &created), before);
  if (created.empty()) return false;
  canvas_.canvas().set_selection({{created}, {}});
  canvas_.redraw();
  return true;
}

void DocumentWindow::ask_add_port() {
  // As Rename Element: the text's element when it has the focus, else the canvas's selected one.
  bool in_text = text_.FocusState() != FocusState::Unfocused;
  std::size_t caret = caret_byte();
  auto element = doc_->element_to_rename(canvas_.canvas().selection(), in_text, caret);
  if (!element) return flash("Select one element, or put the cursor on its name, to add a port to it", true);
  add_port(*element);
}

// ── Views ──

void DocumentWindow::new_view(const std::string& id) {
  sync_from_text();
  std::string before = doc_->text();
  apply(doc_->add_view(id), before);
}

void DocumentWindow::rename_view(const std::string& id) {
  sync_from_text();
  std::string before = doc_->text();
  apply(doc_->rename_view(id), before);
}

void DocumentWindow::set_notation(const std::string& ref) {
  sync_from_text();
  std::string before = doc_->text();
  const dd::Model& model = doc_->session().model();
  dd::host::DocumentFields fields = dd::host::document_fields(model, doc_->view());
  fields.view_notation = ref;
  auto op = dd::host::document_operation(model, doc_->view(), fields);
  if (!op) return flash(op.error().message, true);
  if (*op) apply(doc_->apply(**op), before);  // refreshes, which shows the notation picked
}

void DocumentWindow::remove_view() {
  sync_from_text();
  std::string before = doc_->text();
  apply(doc_->remove_view(), before);
}

void DocumentWindow::ask_open_inside() {
  auto element = element_to_rename();
  if (!element) return flash("Select one element, or put the cursor on its name, to open what it holds", true);
  open_inside(*element);
}

void DocumentWindow::open_inside(const std::string& element) {
  sync_from_text();
  std::string before = doc_->text();
  auto change = doc_->open_inside(element);
  if (change && !*change) return refresh();  // a view of it was there already: show it
  apply(change, before);
}

winrt::fire_and_forget DocumentWindow::ask_clear_canvas() {
  sync_from_text();
  // Saved or untouched, undo is enough; an empty diagram has nothing to clear.
  if (committed_ == saved_ || committed_ == dd::host::Document::kEmptyText) {
    clear_canvas();
    co_return;
  }
  // One dialog at a time, as ask_name: ShowAsync throws while another is open.
  if (asking_) co_return;
  asking_ = true;
  std::weak_ptr<char> alive = alive_;
  ContentDialog dialog;
  dialog.XamlRoot(root_.XamlRoot());
  dialog.Title(winrt::box_value(L"Clear the canvas?"));
  dialog.Content(winrt::box_value(wide(std::string(dd::host::Document::kClearDetail))));
  dialog.PrimaryButtonText(L"Clear");
  dialog.CloseButtonText(L"Cancel");
  dialog.DefaultButton(ContentDialogButton::Close);  // Enter keeps the changes
  ContentDialogResult result = ContentDialogResult::None;
  try {
    result = co_await dialog.ShowAsync();
  } catch (const winrt::hresult_error&) {
  }
  if (alive.expired()) co_return;  // the window closed while the dialog was open
  asking_ = false;
  if (result == ContentDialogResult::Primary) clear_canvas();
}

void DocumentWindow::format_text() {
  sync_from_text();  // format what is typed, not what was last read
  // Another window may have chosen a size since: the settings file has the latest.
  if (!keep_indent_) set_indent_size(dd::host::read_indent_size(), false);
  if (!keep_wrap_) set_wrap(dd::host::read_wrap(), false);
  std::string before = doc_->text();
  apply(doc_->format(dd::host::format_options(indent_size_, *wrap_)), before);
}

void DocumentWindow::set_wrap(const dd::host::WrapChoice& choice, bool remember) {
  wrap_ = &choice;
  for (std::size_t i = 0; i < wrap_items_.size(); ++i) wrap_items_[i].IsChecked(&dd::host::kWrapChoices[i] == &choice);
  if (remember) keep_wrap_ = !dd::host::write_wrap(choice);
}

void DocumentWindow::set_indent_size(int size, bool remember) {
  indent_size_ = size;
  for (std::size_t i = 0; i < indent_items_.size(); ++i)
    indent_items_[i].IsChecked(dd::host::kIndentSizes[i] == size);
  if (remember) keep_indent_ = !dd::host::write_indent_size(size);
}

void DocumentWindow::clear_canvas() {
  sync_from_text();  // the change replaces the whole text, typing included
  std::string before = doc_->text();
  apply(doc_->clear(), before);  // the refresh drops the selection, as nothing selected is left
}

void DocumentWindow::ask_new_view() {
  ask_name(L"New View", L"View name (letters, digits and _)", L"Add", doc_->fresh_view(),
           [this](const std::string& id) { new_view(id); });
}

void DocumentWindow::ask_rename_view() {
  ask_name(L"Rename View", L"View name (letters, digits and _)", L"Rename", doc_->view(),
           [this](const std::string& id) { rename_view(id); });
}

std::size_t DocumentWindow::caret_byte() {
  sync_from_text();
  int caret = std::max(0, text_.Document().Selection().StartPosition());
  return dd::byte_offset(committed_, static_cast<std::size_t>(caret));
}

std::optional<std::string> DocumentWindow::element_to_rename() {
  // The text when it has the focus; otherwise the canvas's one selected element, or else the text
  // (a menu click can take the focus from it).
  bool in_text = text_.FocusState() != FocusState::Unfocused;
  std::size_t caret = caret_byte();
  return doc_->element_to_rename(canvas_.canvas().selection(), in_text, caret);
}

void DocumentWindow::ask_rename_element() {
  auto element = element_to_rename();
  auto fields = element ? doc_->fields(*element) : std::nullopt;
  if (!fields) {
    flash("Put the cursor on an element's name, or select one element, to rename it", true);
    return;
  }
  ask_name(L"Rename Element", wide("New name for " + *element + " (letters, digits and _)"), L"Rename",
           fields->local_id, [this, id = *element](const std::string& to) { rename_element(id, to); });
}

void DocumentWindow::ask_connector_label() {
  auto line = dd::host::selected_line(canvas_.canvas().selection());
  if (!line) return flash("Select one line to draw it as connectors", true);
  ask_name(L"Draw as Connectors", wide(std::string(dd::host::kConnectorLabelPrompt)), L"Draw",
           doc_->suggested_connector_label(*line),
           [this, line = *line](const std::string& label) { set_connector(line, label); });
}

void DocumentWindow::set_connector(std::string relationship, std::optional<std::string> label) {
  sync_from_text();
  std::string before = doc_->text();
  apply(doc_->set_connector(relationship, std::move(label)), before);
}

void DocumentWindow::rename_element(const std::string& element, const std::string& to) {
  sync_from_text();
  std::string before = doc_->text(), renamed;
  auto selection = canvas_.canvas().selection();
  apply(doc_->rename_element(element, to, &renamed), before);
  if (renamed.empty() || renamed == element) return;
  canvas_.canvas().set_selection(doc_->follow_rename(std::move(selection), element, renamed));
  canvas_.redraw();
  inspect();
}

winrt::fire_and_forget DocumentWindow::show_help() {
  // One dialog at a time, as ask_name: ShowAsync throws while another is open.
  if (asking_) co_return;
  asking_ = true;
  std::weak_ptr<char> alive = alive_;
  // A heading and a two-column list per section: the keys, then what they do.
  StackPanel sections;
  sections.Spacing(4);
  bool first = true;
  for (const auto& section : dd::host::canvas_help(dd::host::HelpKeys::windows)) {
    TextBlock heading;
    heading.Text(wide(section.title));
    heading.FontWeight(text::FontWeights::SemiBold());
    if (!first) heading.Margin(ThicknessHelper::FromLengths(0, 12, 0, 0));
    first = false;
    sections.Children().Append(heading);
    Grid rows;
    ColumnDefinition keys, action;
    keys.Width(GridLengthHelper::FromPixels(200));
    action.Width(GridLengthHelper::FromValueAndType(1, GridUnitType::Star));
    rows.ColumnDefinitions().Append(keys);
    rows.ColumnDefinitions().Append(action);
    rows.ColumnSpacing(16);
    rows.RowSpacing(4);
    int row = 0;
    for (const auto& entry : section.entries) {
      rows.RowDefinitions().Append(RowDefinition());
      TextBlock k, a;
      k.Text(wide(entry.keys));
      k.TextWrapping(TextWrapping::Wrap);
      k.Opacity(0.7);
      a.Text(wide(entry.action));
      a.TextWrapping(TextWrapping::Wrap);
      Grid::SetRow(k, row);
      Grid::SetRow(a, row);
      Grid::SetColumn(a, 1);
      rows.Children().Append(k);
      rows.Children().Append(a);
      ++row;
    }
    sections.Children().Append(rows);
  }
  ScrollViewer scroll;
  scroll.Content(sections);
  scroll.MaxHeight(520);
  ContentDialog dialog;
  dialog.XamlRoot(root_.XamlRoot());
  dialog.Title(winrt::box_value(L"Mouse and Keyboard"));
  dialog.Content(scroll);
  dialog.CloseButtonText(L"Close");
  dialog.DefaultButton(ContentDialogButton::Close);
  try {
    co_await dialog.ShowAsync();
  } catch (const winrt::hresult_error&) {
  }
  if (alive.expired()) co_return;  // the window closed while the dialog was open
  asking_ = false;
}

winrt::fire_and_forget DocumentWindow::ask_name(winrt::hstring title, winrt::hstring header, winrt::hstring verb,
                                                std::string initial, std::function<void(const std::string&)> done) {
  // One dialog at a time: ShowAsync throws while another is open on the same root, and an
  // exception escaping a fire_and_forget coroutine ends the app.
  if (asking_) co_return;
  asking_ = true;
  std::weak_ptr<char> alive = alive_;
  TextBox name;
  name.Text(wide(initial));
  name.Header(winrt::box_value(header));
  name.SelectAll();
  ContentDialog dialog;
  dialog.XamlRoot(root_.XamlRoot());
  dialog.Title(winrt::box_value(title));
  dialog.Content(name);
  dialog.PrimaryButtonText(verb);
  dialog.CloseButtonText(L"Cancel");
  dialog.DefaultButton(ContentDialogButton::Primary);
  ContentDialogResult result = ContentDialogResult::None;
  try {
    result = co_await dialog.ShowAsync();
  } catch (const winrt::hresult_error&) {
  }
  if (alive.expired()) co_return;  // the window closed while the dialog was open
  asking_ = false;
  if (result == ContentDialogResult::Primary) done(narrow(name.Text()));
}

// ── Files ──

void DocumentWindow::update_title() {
  std::string name = cloud_ ? cloud_->name + " (" + std::string(dd::host::cloud::label(cloud_->provider)) + ")"
                     : path_.empty() ? "Untitled"
                                     : path_.substr(path_.find_last_of("/\\") + 1);
  window_.Title(wide((committed_ != saved_ ? "• " : "") + name + " — DiaDraw"));
}

void DocumentWindow::write_to(const std::string& path) {
  sync_from_text();
  std::ofstream out(std::filesystem::u8path(path), std::ios::binary);
  out << committed_;
  if (!out) return flash("Could not save " + path, true);
  path_ = path;
  cloud_.reset();
  saved_ = committed_;
  update_title();
}

void DocumentWindow::save() {
  if (cloud_) {
    namespace cloud = dd::host::cloud;
    sync_from_text();
    std::weak_ptr<char> alive = alive_;
    flash("Saving to " + std::string(cloud::label(cloud_->provider)) + "…");
    cloud_saver_.save(post_to(window_.DispatcherQueue()), *cloud_, committed_,
                      [this, alive](const cloud::SaveOutcome& outcome) {
                        if (alive.expired()) return;
                        // The sign-in ran out: sign in from the cloud window, then save again.
                        if (outcome.needs_sign_in) return show_cloud(outcome.place.provider, outcome.message);
                        if (!outcome.ok) return flash(outcome.message, true);
                        // Typing meanwhile, or a move to another place, keeps the document modified.
                        if (cloud_ && cloud_->provider == outcome.place.provider && cloud_->id == outcome.place.id)
                          saved_ = outcome.text;
                        update_title();
                        flash(outcome.message);
                      });
    return;
  }
  if (path_.empty()) return save_as();
  write_to(path_);
}

void DocumentWindow::set_cloud(const dd::host::cloud::Place& place, const std::string& text) {
  sync_from_text();
  cloud_ = place;
  last_provider_ = place.provider;
  path_.clear();
  saved_ = text;
  update_title();
}

void DocumentWindow::show_cloud(std::optional<dd::host::cloud::Provider> provider, const std::string& message) {
  namespace cloud = dd::host::cloud;
  if (!cloud_window_) {
    CloudWindow::Callbacks callbacks;
    callbacks.text = [this] {
      sync_from_text();
      return committed_;
    };
    callbacks.suggested_name = [this] {
      return cloud_ ? cloud::plain_name(cloud_->name)
                    : path_.empty() ? std::string("Untitled")
                                    : cloud::plain_name(path_.substr(path_.find_last_of("/\\") + 1));
    };
    callbacks.editing = [this] { return cloud_; };
    callbacks.saved = [this](const dd::host::cloud::Place& place, const std::string& text) {
      set_cloud(place, text);
      flash("Saved " + place.name + " in " + std::string(cloud::label(place.provider)));
    };
    callbacks.opened = [this](const dd::host::cloud::Place& place, const std::string& text) {
      last_provider_ = place.provider;
      // An untouched new window takes the diagram; otherwise it opens in a window of its own, as
      // Open does.
      sync_from_text();
      if (path_.empty() && !cloud_ && committed_ == saved_) {
        load(normalize_line_breaks(text));
        set_cloud(place, committed_);
      } else if (actions_.open_text) {
        if (auto* window = actions_.open_text(text)) window->set_cloud(place, window->committed_);
      }
    };
    callbacks.renamed = [this](const dd::host::cloud::Place& place) {
      if (cloud_ && cloud_->provider == place.provider && cloud_->id == place.id) {
        cloud_->name = place.name;
        update_title();
      }
    };
    callbacks.removed = [this](const dd::host::cloud::Place& place) {
      if (cloud_ && cloud_->provider == place.provider && cloud_->id == place.id) {
        // The text stays, unsaved: saving again asks where.
        cloud_.reset();
        saved_.clear();
        update_title();
      }
    };
    cloud_window_ = std::make_unique<CloudWindow>(std::move(callbacks));
  }
  const auto chosen = provider ? *provider : cloud_ ? cloud_->provider : last_provider_;
  last_provider_ = chosen;
  cloud_window_->show(chosen, message);
}

void DocumentWindow::save_as() {
  std::string name = path_.empty() ? "untitled.draw" : path_.substr(path_.find_last_of("/\\") + 1);
  if (auto path = choose_save(handle_of(window_), name)) write_to(*path);
}

void DocumentWindow::export_as(const std::string& extension) {
  sync_from_text();
  Result<std::string> data = extension == "svg"      ? doc_->svg()
                             : extension == "png"    ? doc_->png()
                             : extension == "pdf"    ? doc_->pdf()
                             : extension == "drawio" ? Result<std::string>(doc_->drawio())
                                                     : Result<std::string>(doc_->bpmn());
  if (!data) return flash(data.error().message, true);
  std::string base = path_.empty() ? "untitled" : path_.substr(path_.find_last_of("/\\") + 1);
  if (auto dot = base.rfind('.'); dot != std::string::npos) base.resize(dot);
  auto path = choose_save(handle_of(window_), base + "." + extension);
  if (!path) return;
  std::ofstream out(std::filesystem::u8path(*path), std::ios::binary);
  out << *data;
  if (!out) flash("Could not write " + *path, true);
}

// ── Panels ──

bool DocumentWindow::shown(const Side& side) { return side.content.Visibility() == Visibility::Visible; }

void DocumentWindow::show_side(Side& side, bool show) {
  if (shown(side) != show) {
    if (!show) {
      // The keys go to the canvas, not to a pane no one can see; and again once a menu that
      // ran this has closed and given the focus back, perhaps to the hidden pane.
      if (has_focus_within(side.content)) canvas_.focus();
      std::weak_ptr<char> alive = alive_;
      window_.DispatcherQueue().TryEnqueue([this, alive, &side] {
        if (!alive.lock() || shown(side)) return;
        auto root = root_.XamlRoot();
        if (has_focus_within(side.content) || (root && !FocusManager::GetFocusedElement(root))) canvas_.focus();
      });
      if (side.column.ActualWidth() > 0) side.width = side.column.ActualWidth();
      side.min_width = side.column.MinWidth();
      side.column.MinWidth(0);
      side.column.Width(GridLengthHelper::FromPixels(0));
      side.divider.Width(GridLengthHelper::FromPixels(0));
    } else {
      // As a divider drag does, the side leaves the canvas at least kCanvasMin.
      double panes = side.content.Parent().as<FrameworkElement>().ActualWidth();
      double width = side.width;
      if (panes > 0) {  // laid out: leave the canvas its room
        double room = panes - kDividerWidth - kCanvasMin;
        for (const Side* other : {&text_side_, &panel_side_})
          if (other != &side && shown(*other)) room -= other->column.ActualWidth() + kDividerWidth;
        width = std::min(width, room);
      }
      side.column.MinWidth(side.min_width);
      side.column.Width(GridLengthHelper::FromPixels(std::max(side.min_width, width)));
      side.divider.Width(GridLengthHelper::FromPixels(kDividerWidth));
    }
    auto visibility = show ? Visibility::Visible : Visibility::Collapsed;
    side.content.Visibility(visibility);
    side.grip.Visibility(visibility);
  }
  side.item.IsChecked(show);
}

// ── Scripted tests ──

std::string DocumentWindow::run_script(const std::string& script) {
  std::ostringstream log;
  sync_from_text();
  canvas_.scripted = true;
  std::istringstream lines(script);
  std::string raw;
  while (std::getline(lines, raw)) {
    if (!raw.empty() && raw.back() == '\r') raw.pop_back();
    std::istringstream words(raw);
    std::vector<std::string> w;
    for (std::string word; words >> word;) w.push_back(word);
    if (w.empty() || w[0][0] == '#') continue;
    auto rest = [&](std::size_t from) {
      std::string out;
      for (std::size_t i = from; i < w.size(); ++i) out += (i > from ? " " : "") + w[i];
      return out;
    };
    auto& c = canvas_.canvas();
    auto click = [&](dd::draw::Point p, int clicks = 1) {
      canvas_.press(p.x, p.y, clicks, {});
      if (clicks == 1) canvas_.release(p.x, p.y, {});
    };
    auto drag = [&](dd::draw::Point a, dd::draw::Point b, dd::canvas::Modifiers m) {
      canvas_.press(a.x, a.y, 1, m);
      for (int i = 1; i <= 5; ++i) canvas_.drag_to(a.x + (b.x - a.x) * i / 5, a.y + (b.y - a.y) * i / 5, m);
      canvas_.release(b.x, b.y, m);
    };
    const std::string& cmd = w[0];
    bool ok = true;
    if (cmd == "view" && w.size() > 1) {
      doc_->choose_view(w[1]);
      refresh();
    } else if (cmd == "select" && w.size() > 1) {
      auto p = c.center_of(w[1]);
      if ((ok = p.has_value())) click(*p);
    } else if (cmd == "resize" && w.size() > 3) {
      // resize <id> <dx> <dy>: select it and drag its bottom-right corner, in diagram units.
      auto p = c.center_of(w[1]);
      if ((ok = p.has_value())) {
        click(*p);
        auto corners = c.resize_points();
        if ((ok = corners.size() > 2)) {
          double scale = 1 / c.units_per_pixel();
          dd::draw::Point a = corners[2];
          drag(a, {a.x + std::stod(w[2]) * scale, a.y + std::stod(w[3]) * scale}, {});
        }
      }
    } else if (cmd == "fit" && w.size() > 1) {
      // fit <id>: select it and double-click its top-left resize corner, as the toolkit reports
      // a double-click: two single clicks, then the double-click.
      auto p = c.center_of(w[1]);
      if ((ok = p.has_value())) {
        click(*p);
        auto corners = c.resize_points();
        if ((ok = !corners.empty())) {
          click(corners[0]);
          click(corners[0]);
          click(corners[0], 2);
        }
      }
    } else if (cmd == "drag" && w.size() > 3) {
      auto p = c.center_of(w[1]);
      if ((ok = p.has_value())) {
        double scale = 1 / c.units_per_pixel();
        drag(*p, {p->x + std::stod(w[2]) * scale, p->y + std::stod(w[3]) * scale}, {false, w.size() > 4});
      }
    } else if (cmd == "connect" && w.size() > 2) {
      auto a = c.center_of(w[1]);
      if ((ok = a.has_value())) {
        click(*a);
        auto h = c.handle_point();
        auto b = c.center_of(w[2]);
        if ((ok = h && b)) drag(*h, *b, {});
      }
    } else if (cmd == "reconnect" && w.size() > 3) {
      // reconnect <relationship> source|target <element>: select the line, drag that end.
      auto l = c.label_point(w[1]);
      auto end = w[2] == "source" ? dd::editor::End::Source : dd::editor::End::Target;
      if ((ok = l.has_value() && (w[2] == "source" || w[2] == "target"))) {
        click(*l);
        auto a = c.end_point(end);
        auto b = c.center_of(w[3]);
        if ((ok = a && b)) drag(*a, *b, {});
      }
    } else if ((cmd == "rename" || cmd == "relabel") && w.size() > 1) {
      auto p = cmd == "rename" ? c.center_of(w[1]) : c.label_point(w[1]);
      if ((ok = p.has_value())) {
        click(*p, 2);
        ok = canvas_.commit_editing(rest(2));
      }
    } else if (cmd == "selection") {
      // selection: logs what is selected
      log << "selected:";
      for (const auto& id : c.selection().elements) log << " " << id;
      for (const auto& id : c.selection().relationships) log << " " << id;
      log << "\n";
    } else if (cmd == "set" && w.size() > 1) {
      // set <field> <value…>: types into the inspector of the selected element or relationship and
      // commits it; `\n` is a new line.
      std::string value = rest(2);
      for (std::size_t at; (at = value.find("\\n")) != std::string::npos;) value.replace(at, 2, "\n");
      ok = inspector_.set_field(w[1], value);
    } else if (cmd == "enter" && w.size() > 1) {
      // enter <field> <value…>: types into an inspector field without committing it
      ok = inspector_.type_field(w[1], rest(2));
    } else if (cmd == "invalid") {
      // invalid: logs the inspector fields outlined as invalid, with why
      log << "invalid:";
      for (const auto& p : inspector_.invalid_fields()) log << " " << p.field;
      log << "\n";
      for (const auto& p : inspector_.invalid_fields()) log << "  " << p.field << ": " << p.message << "\n";
    } else if (cmd == "delete" && w.size() > 1) {
      auto p = c.center_of(w[1]);
      if ((ok = p.has_value())) {
        click(*p);
        canvas_.delete_selection();
      }
    } else if (cmd == "grid" && w.size() > 1) {
      // grid <step>: shows the grid with that step in diagram units (0 hides it)
      c.set_grid(std::stod(w[1]));
      grid_item_.IsChecked(c.grid() > 0);
      canvas_.redraw();
    } else if (cmd == "add" && w.size() > 1) {
      // add <kind>: chooses that entry of Add (`process`, `flowchart:loop`)
      ok = dd::host::is_add_choice(w[1]);
      if (ok) add_element(w[1]);
    } else if (cmd == "add-port" && w.size() > 1) {
      // add-port <element>: Edit › Add Port on that element
      ok = add_port(w[1]);
    } else if (cmd == "connectors" && w.size() > 1) {
      // connectors <relationship> [label]: Edit > Draw as Connectors… with that label, or with
      // the one the dialog suggests
      auto label = w.size() > 2 ? rest(2) : doc_->suggested_connector_label(w[1]);
      std::string before = doc_->text();
      set_connector(w[1], label);
      ok = doc_->text() != before;
    } else if (cmd == "draw-line" && w.size() > 1) {
      // draw-line <relationship>: Edit > Draw as Line
      std::string before = doc_->text();
      set_connector(w[1], std::nullopt);
      ok = doc_->text() != before;
    } else if (cmd == "open-inside" && w.size() > 1) {
      // open-inside <element>: View > Open Inside on that element
      open_inside(w[1]);
    } else if (cmd == "new-view" && w.size() > 1) {
      new_view(w[1]);
    } else if ((cmd == "rename-at" || cmd == "rename-selected") && w.size() > 1) {
      // rename-at <name>: Rename Element… in the text, on the element named at the cursor;
      // rename-selected <name>: on the canvas, on the one selected element
      auto element = cmd == "rename-at" ? doc_->element_at(caret_byte())
                                        : doc_->element_to_rename(canvas_.canvas().selection(), false,
                                                                  dd::host::Document::kNoCaret);
      if ((ok = element.has_value())) rename_element(*element, rest(1));
    } else if (cmd == "rename-view" && w.size() > 1) {
      rename_view(w[1]);
    } else if (cmd == "remove-view") {
      remove_view();
    } else if (cmd == "clear-canvas") {
      clear_canvas();
    } else if (cmd == "indent" && w.size() > 1) {
      // indent <size>: chooses Indent Size for this run (the settings file stays as it is)
      keep_indent_ = true;
      set_indent_size(std::stoi(w[1]), false);
    } else if (cmd == "wrap" && w.size() > 1) {
      // wrap <never|80|100|120|always>: chooses Wrap Properties for this run (the settings file
      // stays as it is)
      if (const dd::host::WrapChoice* choice = dd::host::find_wrap(w[1])) {
        keep_wrap_ = true;
        set_wrap(*choice, false);
      } else {
        ok = false;
      }
    } else if (cmd == "format") {
      format_text();
    } else if (cmd == "fold" && w.size() > 1) {
      // fold <line>: clicks the fold marker on that line (1-based), folding or unfolding its block
      ok = folds_.toggle(std::stoi(w[1]) - 1);
    } else if (cmd == "folds") {
      // folds: logs the lines with a fold marker, the folded ones marked with *
      log << "folds:";
      for (const auto& m : folds_.markers()) log << " " << m.line + 1 << (m.folded ? "*" : "");
      log << "\n";
    } else if (cmd == "notation") {
      // notation [<alias.name>]: picks the current view's notation (none: the libraries' own
      // drawing), as the picker beside the views does.
      set_notation(w.size() > 1 ? w[1] : "");
    } else if (cmd == "steps") {
      // steps: logs the scenario's rows, indented, the selected one marked with *, and the last
      // edit's error
      log << "steps:\n";
      for (std::size_t i = 0; i < steps_.rows().size(); ++i) {
        const auto& r = steps_.rows()[i];
        log << "  " << (steps_.selected() == i ? "*" : " ") << std::string(static_cast<std::size_t>(r.depth) * 2, ' ')
            << r.text << "\n";
      }
      if (!steps_.error().empty()) log << "  error: " << steps_.error() << "\n";
    } else if (cmd == "add-step" && w.size() > 1) {
      // add-step <label…>: chooses that template from the steps panel's Add menu
      ok = steps_.add(rest(1));
    } else if (cmd == "select-step" && w.size() > 1) {
      // select-step <n>: clicks row n (1-based)
      std::size_t n = std::stoul(w[1]);
      if ((ok = n >= 1 && n <= steps_.rows().size())) steps_.select(n - 1);
    } else if (cmd == "edit-step" && w.size() > 2) {
      // edit-step <n> <text…>: types into row n (1-based) and presses Enter
      std::size_t n = std::stoul(w[1]);
      ok = n >= 1 && steps_.type_row(n - 1, rest(2));
    } else if (cmd == "step-up" || cmd == "step-down" || cmd == "remove-step") {
      ok = steps_.press(cmd == "step-up" ? "up" : cmd == "step-down" ? "down" : "remove");
    } else if (cmd == "views") {
      // views: logs the views, the one on the canvas marked with *
      log << "views:";
      for (const auto& id : doc_->views()) log << " " << id << (id == doc_->view() ? "*" : "");
      log << "\n";
    } else if (cmd == "text-pane") {
      // text-pane: View › Show Text Pane, which shows or hides it
      show_side(text_side_, !shown(text_side_));
    } else if (cmd == "properties-panel") {
      show_side(panel_side_, !shown(panel_side_));
    } else if (cmd == "panels") {
      // panels: logs the side panels in sight
      // (and whether the menu's check marks say otherwise)
      bool menu_differs = text_side_.item.IsChecked() != shown(text_side_) ||
                          panel_side_.item.IsChecked() != shown(panel_side_);
      log << "panels:" << (shown(text_side_) ? " text" : "") << (shown(panel_side_) ? " properties" : "")
          << (shown(text_side_) || shown(panel_side_) ? "" : " none") << (menu_differs ? " (the menu differs)" : "")
          << "\n";
    } else if (cmd == "undo") {
      undo();
    } else if (cmd == "redo") {
      redo();
    } else if (cmd == "type" && w.size() > 1) {
      // Appends a line at the end of the text, as typing would.
      std::string t = committed_ + rest(1) + "\n";
      int caret = static_cast<int>(dd::utf16_offset(committed_, committed_.size()));
      text_.Document().GetRange(caret, caret).SetText(text::TextSetOptions::None, wide(rest(1) + "\n"));
      sync_from_text();
      ok = committed_ == t;
    } else if (cmd == "caret" && w.size() > 2) {
      int line = std::stoi(w[1]), column = std::stoi(w[2]);
      std::size_t at = 0;
      for (int l = 1; l < line && at < committed_.size(); ++l) {
        std::size_t nl = committed_.find('\n', at);
        at = nl == std::string::npos ? committed_.size() : nl + 1;
      }
      int offset = static_cast<int>(dd::utf16_offset(committed_, at)) + column - 1;
      text_.Document().Selection().SetRange(offset, offset);
      show_caret_diagnostic();
    } else {
      ok = false;
    }
    log << (ok ? "ok   " : "FAIL ") << raw << "\n";
  }
  canvas_.scripted = false;
  log << "--- text\n" << committed_ << "--- status\n" << narrow(status_.Text()) << "\n";
  return log.str();
}

winrt::fire_and_forget DocumentWindow::snapshot(std::string path, std::function<void()> done) {
  using namespace winrt::Windows::Graphics::Imaging;
  using namespace winrt::Windows::Storage::Streams;
  Media::Imaging::RenderTargetBitmap bitmap;
  co_await bitmap.RenderAsync(root_);
  IBuffer pixels = co_await bitmap.GetPixelsAsync();
  InMemoryRandomAccessStream stream;
  BitmapEncoder encoder = co_await BitmapEncoder::CreateAsync(BitmapEncoder::PngEncoderId(), stream);
  encoder.SetPixelData(BitmapPixelFormat::Bgra8, BitmapAlphaMode::Premultiplied,
                       static_cast<uint32_t>(bitmap.PixelWidth()), static_cast<uint32_t>(bitmap.PixelHeight()), 96, 96,
                       winrt::array_view<uint8_t const>(pixels.data(), pixels.data() + pixels.Length()));
  co_await encoder.FlushAsync();
  auto size = static_cast<uint32_t>(stream.Size());
  stream.Seek(0);
  IBuffer png = co_await stream.ReadAsync(Buffer(size), size, InputStreamOptions::None);
  std::ofstream(std::filesystem::u8path(path), std::ios::binary)
      .write(reinterpret_cast<const char*>(png.data()), static_cast<std::streamsize>(png.Length()));
  if (done) done();
}

}  // namespace dd::winui
