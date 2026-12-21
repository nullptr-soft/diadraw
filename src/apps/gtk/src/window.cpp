#include "window.hpp"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <memory>
#include <sstream>

#include "automation.hpp"
#include "diadraw/canvas/script.hpp"
#include "diadraw/dsl/highlight.hpp"
#include "host/automation_ids.hpp"
#include "host/examples.hpp"
#include "host/help_pages.hpp"
#include "host/settings.hpp"

namespace dd::gtk {

std::function<DocumentWindow*(const std::string&, const std::string&)> DocumentWindow::open_window;

namespace {

const char* kDefaultText =
    "model {\n  user = person \"Customer\"\n  shop = system \"Shop\"\n  user -> shop \"browses\"\n}\n";

/// Character offset (what GtkTextBuffer counts) of each UTF-8 byte offset of `text`.
std::vector<int> char_map(const std::string& text) {
  std::vector<int> map(text.size() + 1);
  int n = 0;
  for (std::size_t i = 0; i < text.size(); ++i) {
    map[i] = n;
    if ((static_cast<unsigned char>(text[i]) & 0xC0) != 0x80) ++n;
  }
  map[text.size()] = n;
  return map;
}

const char* tag_name(dd::dsl::TokenKind kind) {
  using K = dd::dsl::TokenKind;
  switch (kind) {
    case K::Comment: return "dd-comment";
    case K::String: return "dd-string";
    case K::Number: return "dd-number";
    case K::Keyword: return "dd-keyword";
    case K::Kind: return "dd-kind";
    case K::Definition: return "dd-definition";
    case K::Operator:
    case K::Bracket: return "dd-punctuation";
    case K::Name: return nullptr;
  }
  return nullptr;
}

/// The width of a divider between the window's panes, as on the other platforms.
constexpr int kDividerWidth = 8;

/// Gives a divider the look the other platforms have: a bar with a grip of three dots in its
/// middle. The style sheet goes to the display once, for every window.
void style_divider(Gtk::Paned& paned) {
  [[maybe_unused]] static const bool installed = [] {
    auto css = Gtk::CssProvider::create();
    css->load_from_data("paned.dd-divider > separator.wide { min-width: " + std::to_string(kDividerWidth) +
                        "px; }" R"(
      paned.dd-divider > separator.wide {
        /* the hairline edges the theme drew as background images, which the dots replace */
        box-shadow: inset 1px 0 alpha(currentColor, 0.15), inset -1px 0 alpha(currentColor, 0.15);
        background-color: alpha(currentColor, 0.04);
        background-image:
          radial-gradient(circle at 50% 2px, alpha(currentColor, 0.55) 1.5px, transparent 2px),
          radial-gradient(circle at 50% 9px, alpha(currentColor, 0.55) 1.5px, transparent 2px),
          radial-gradient(circle at 50% 16px, alpha(currentColor, 0.55) 1.5px, transparent 2px);
        background-size: 4px 18px;
        background-repeat: no-repeat;
        background-position: center;
      }
      paned.dd-divider > separator.wide:hover {
        background-color: alpha(currentColor, 0.1);
      }
    )");
    Gtk::StyleProvider::add_provider_for_display(Gdk::Display::get_default(), css,
                                                 GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    return true;
  }();
  paned.set_wide_handle(true);
  paned.add_css_class("dd-divider");
}

}  // namespace

DocumentWindow::DocumentWindow(const Glib::RefPtr<Gtk::Application>& app, std::string path, const std::string& text)
    : path_(std::move(path)) {
  set_application(app);
  set_default_size(1280, 800);
  build();
  load(text.empty() && path_.empty() ? kDefaultText : text);
}

void DocumentWindow::build() {
  // Header bar: the view on the left; Add and the menu on the right.
  auto header = Gtk::make_managed<Gtk::HeaderBar>();
  view_names_ = Gtk::StringList::create({});
  views_.set_model(view_names_);
  views_.property_selected().signal_changed().connect([this] {
    if (updating_views_) return;
    auto i = views_.get_selected();
    if (i < doc_->views().size()) {
      doc_->choose_view(doc_->views()[i]);
      refresh();
    }
  });
  header->pack_start(views_);
  // Beside the picker: add, rename and remove views.
  auto view_menu = Gio::Menu::create();
  view_menu->append("New View…", "win.new-view");
  view_menu->append("Rename View…", "win.rename-view");
  view_menu->append("Remove View", "win.remove-view");
  view_menu->append("Open Inside", "win.open-inside");
  auto view_button = Gtk::make_managed<Gtk::MenuButton>();
  view_button->set_icon_name("view-more-symbolic");
  view_button->set_tooltip_text("Add, rename or remove views, or open what an element holds");
  view_button->set_menu_model(view_menu);
  header->pack_start(*view_button);
  auto menu = Gio::Menu::create();
  auto file = Gio::Menu::create();
  file->append("New", "app.new");
  file->append("Open…", "app.open");
  file->append("Import…", "app.import");
  file->append("Import Without draw.io Properties…", "app.import-without-drawio-properties");
  auto example_menu = Gio::Menu::create();
  for (const auto& e : dd::host::examples()) {
    std::string name(e.name);
    auto entry = Gio::MenuItem::create(name, "");
    entry->set_action_and_target("app.open-example", Glib::Variant<Glib::ustring>::create(name));
    example_menu->append_item(entry);
  }
  file->append_submenu("Examples", example_menu);
  file->append("Save", "win.save");
  file->append("Save As…", "win.save-as");
  menu->append_section(file);
  auto clouds = Gio::Menu::create();
  clouds->append("Cloud Storage…", "win.cloud");
  menu->append_section(clouds);
  auto exports = Gio::Menu::create();
  for (auto [label, ext] : {std::pair{"SVG", "svg"}, {"PNG", "png"}, {"PDF", "pdf"}, {"draw.io", "drawio"},
                             {"BPMN", "bpmn"}})
    exports->append(std::string("Export ") + label + "…", std::string("win.export-") + ext);
  menu->append_section(exports);
  auto edit = Gio::Menu::create();
  edit->append("Undo", "win.undo");
  edit->append("Redo", "win.redo");
  edit->append("Clear Canvas", "win.clear-canvas");
  edit->append("Rename Element…", "win.rename-element");
  edit->append("Add Port", "win.add-port");
  edit->append("Draw as Connectors…", "win.draw-connectors");
  edit->append("Draw as Line", "win.draw-line");
  edit->append("Size to Fit Content", "win.fit");
  edit->append("Zoom In", "win.zoom-in");
  edit->append("Zoom Out", "win.zoom-out");
  edit->append("Actual Size", "win.zoom-actual");
  edit->append("Zoom to Fit", "win.zoom-fit");
  edit->append("Show Grid", "win.grid");
  menu->append_section(edit);
  // The two sides of the window; hiding one gives the canvas its room.
  auto panes = Gio::Menu::create();
  panes->append("Show Text Pane", "win.text-pane");
  panes->append("Show Properties Panel", "win.properties-panel");
  menu->append_section(panes);
  // The text: Format Document and its settings.
  auto text_menu = Gio::Menu::create();
  text_menu->append("Format Document", "win.format");
  auto indent_sizes = Gio::Menu::create();
  for (int size : dd::host::kIndentSizes) {
    auto entry = Gio::MenuItem::create(std::to_string(size), "");
    entry->set_action_and_target("win.indent-size", Glib::Variant<int>::create(size));
    indent_sizes->append_item(entry);
  }
  text_menu->append_submenu("Indent Size", indent_sizes);
  auto wraps = Gio::Menu::create();
  for (const auto& choice : dd::host::kWrapChoices) {
    auto entry = Gio::MenuItem::create(std::string(choice.label), "");
    entry->set_action_and_target("win.wrap", Glib::Variant<Glib::ustring>::create(std::string(choice.key)));
    wraps->append_item(entry);
  }
  text_menu->append_submenu("Wrap Properties", wraps);
  text_menu->append("Group Statements", "win.group-statements");
  menu->append_section(text_menu);
  // Help's pages on the website (host/help_pages.hpp), then the canvas's keys, then feedback.
  auto pages = Gio::Menu::create();
  for (const auto& page : dd::host::kHelpPages) {
    auto entry = Gio::MenuItem::create(std::string(page.title), "");
    entry->set_action_and_target("app.help-page", Glib::Variant<Glib::ustring>::create(std::string(page.id)));
    pages->append_item(entry);
  }
  menu->append_section(pages);
  auto help = Gio::Menu::create();
  help->append("Mouse and Keyboard", "app.help");
  help->append("Report a Bug…", "app.report-bug");
  help->append("Give Feedback…", "app.send-feedback");
  menu->append_section(help);
  auto about = Gio::Menu::create();
  about->append("About DiaDraw", "app.about");
  menu->append_section(about);
  auto quit = Gio::Menu::create();
  quit->append("Quit", "app.quit");
  menu->append_section(quit);
  auto menu_button = Gtk::make_managed<Gtk::MenuButton>();
  menu_button->set_icon_name("open-menu-symbolic");
  menu_button->set_menu_model(menu);
  // Indent Size, Wrap Properties and Group Statements are shared by every window: show what
  // another window may have chosen.
  if (auto* popover = menu_button->get_popover())
    popover->signal_show().connect([this] {
      sync_indent_size();
      sync_wrap();
      sync_group();
    });
  header->pack_end(*menu_button);
  // Give Feedback: always in sight and one click away, beside the main menu.
  auto feedback = Gtk::make_managed<Gtk::Button>("Give Feedback");
  feedback->set_action_name("app.send-feedback");
  feedback->set_tooltip_text("Send an idea, a wish or anything that could be easier (opens a form on GitHub)");
  feedback->add_css_class("suggested-action");
  header->pack_end(*feedback);
  // Help: what the canvas does with the mouse and the keyboard, one click away.
  auto help_button = Gtk::make_managed<Gtk::Button>("Help");
  help_button->set_action_name("app.help");
  help_button->set_tooltip_text("What the canvas does with the mouse and the keyboard");
  header->pack_end(*help_button);
  // Add: shows the panel of kinds beside the canvas, where clicking one adds an element of it.
  add_button_.set_label("Add");
  add_button_.set_tooltip_text("Show the kinds of element to add, with their pictures");
  add_button_.signal_toggled().connect([this] {
    bool open = add_button_.get_active();
    add_panel_.set_visible(open);
    if (open) add_panel_.focus_search();
  });
  header->pack_end(add_button_);
  set_titlebar(*header);

  add_action("save", sigc::mem_fun(*this, &DocumentWindow::save));
  add_action("save-as", sigc::mem_fun(*this, &DocumentWindow::save_as));
  add_action("cloud", [this] { show_cloud(); });
  add_action("undo", sigc::mem_fun(*this, &DocumentWindow::undo));
  add_action("redo", sigc::mem_fun(*this, &DocumentWindow::redo));
  add_action("clear-canvas", sigc::mem_fun(*this, &DocumentWindow::ask_clear_canvas));
  add_action("fit", [this] {
    std::vector<std::string> elements = canvas_.canvas().selection().elements;
    std::string before = doc_->text();
    apply(doc_->fit(elements), before);
  });
  add_action("new-view", [this] {
    ask_name("New View", "View name (letters, digits and _):", "Add", doc_->fresh_view(),
             [this](const std::string& id) { new_view(id); });
  });
  add_action("rename-view", [this] {
    ask_name("Rename View", "View name (letters, digits and _):", "Rename", doc_->view(),
             [this](const std::string& id) { rename_view(id); });
  });
  remove_view_action_ = add_action("remove-view", sigc::mem_fun(*this, &DocumentWindow::remove_view));
  add_action("rename-element", sigc::mem_fun(*this, &DocumentWindow::ask_rename_element));
  add_action("add-port", [this] {
    auto element = element_to_rename();
    if (!element) return flash("Select one element, or put the cursor on its name, to add a port to it", true);
    add_port(*element);
  });
  add_action("draw-connectors", sigc::mem_fun(*this, &DocumentWindow::ask_connector_label));
  add_action("draw-line", [this] {
    auto line = dd::host::selected_line(canvas_.canvas().selection());
    if (!line) return flash("Select one line to draw it as a line again", true);
    set_connector(*line, std::nullopt);
  });
  add_action("open-inside", [this] {
    auto element = element_to_rename();
    if (!element) return flash("Select one element, or put the cursor on its name, to open what it holds", true);
    open_inside(*element);
  });
  add_action("zoom-in", [this] { zoom_by(1.25); });
  add_action("zoom-out", [this] { zoom_by(1 / 1.25); });
  add_action("zoom-actual", sigc::mem_fun(*this, &DocumentWindow::zoom_actual));
  add_action("zoom-fit", sigc::mem_fun(*this, &DocumentWindow::zoom_to_fit));
  // The grid, every 10 diagram units: drags, resizes and bend points line up with it.
  grid_action_ = add_action_bool("grid", [this] {
    bool on = false;
    grid_action_->get_state(on);
    grid_action_->change_state(!on);
    canvas_.canvas().set_grid(on ? 0 : 10);
    canvas_.redraw();
  });
  text_pane_action_ = add_action_bool("text-pane", [this] { show_text_pane(!text_scroll_->get_visible()); }, true);
  properties_action_ = add_action_bool(
      "properties-panel", [this] { show_properties_panel(!inspector_scroll_.get_visible()); }, true);
  add_action("format", sigc::mem_fun(*this, &DocumentWindow::format_text));
  // Indent Size: remembered in the settings file for every window and the next run.
  indent_action_ = add_action_radio_integer("indent-size", [this](int size) {
    indent_action_->change_state(size);
    // Kept for this window when the settings file cannot be written.
    kept_indent_ = dd::host::write_indent_size(size) ? 0 : size;
  }, dd::host::read_indent_size());
  // Wrap Properties: remembered the same way.
  wrap_action_ = add_action_radio_string("wrap", [this](const Glib::ustring& key) {
    const dd::host::WrapChoice* choice = dd::host::find_wrap(key.raw());
    if (!choice) return;
    wrap_action_->change_state(key);
    kept_wrap_ = dd::host::write_wrap(*choice) ? nullptr : choice;
  }, std::string(dd::host::read_wrap().key));
  // Group Statements: remembered the same way.
  group_action_ = add_action_bool("group-statements", [this] {
    const bool group = !sync_group();
    group_action_->change_state(group);
    kept_group_ = dd::host::write_group(group) ? std::nullopt : std::optional<bool>(group);
  }, dd::host::read_group());
  for (const char* e : {"svg", "png", "pdf", "drawio", "bpmn"})
    add_action(std::string("export-") + e, [this, ext = std::string(e)] { export_as(ext); });

  // The text pane.
  buffer_ = Gtk::TextBuffer::create();
  buffer_->set_enable_undo(true);
  auto colour = [&](const char* name, const char* rgba) { buffer_->create_tag(name)->property_foreground() = rgba; };
  colour("dd-comment", "#8e8e93");
  colour("dd-string", "#d12f1b");
  colour("dd-number", "#c26b00");
  colour("dd-keyword", "#9b2393");
  colour("dd-kind", "#0f7f8c");
  colour("dd-definition", "#0b4fd6");
  colour("dd-punctuation", "#6e6e73");
  for (bool error : {true, false}) {
    auto tag = buffer_->create_tag(error ? "dd-error" : "dd-warning");
    tag->property_underline() = Pango::Underline::ERROR;
    tag->property_underline_rgba() = Gdk::RGBA(error ? "#e5341d" : "#e08a00");
  }
  text_.set_buffer(buffer_);
  text_.set_monospace(true);
  text_.set_wrap_mode(Gtk::WrapMode::NONE);
  text_.set_left_margin(8);
  text_.set_top_margin(8);
  folds_ = std::make_unique<TextFolds>(text_);
  completion_ = std::make_unique<TextCompletion>(
      text_, [this] { return static_cast<const dd::host::Document*>(doc_.get()); }, [this] { return applying_; });
  buffer_->signal_changed().connect([this] {
    restyle();
    if (applying_) return;
    timer_.disconnect();
    timer_ = Glib::signal_timeout().connect(
        [this] {
          sync_from_text();
          return false;
        },
        60);
  });
  buffer_->property_cursor_position().signal_changed().connect(
      sigc::mem_fun(*this, &DocumentWindow::show_caret_diagnostic));
  buffer_->signal_modified_changed().connect(sigc::mem_fun(*this, &DocumentWindow::update_title));
  auto text_scroll = Gtk::make_managed<Gtk::ScrolledWindow>();
  text_scroll->set_child(text_);
  text_scroll->set_size_request(280, -1);
  text_scroll_ = text_scroll;

  auto canvas_scroll = Gtk::make_managed<Gtk::ScrolledWindow>();
  canvas_scroll->set_child(canvas_);
  canvas_scroll_ = canvas_scroll;
  // The Add panel, hidden until Add is pressed, then left of the canvas.
  add_panel_.set_visible(false);
  add_panel_.chosen = [this](const std::string& kind) { add_element(kind); };
  add_panel_.closed = [this] { add_button_.set_active(false); };
  auto canvas_area = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL);
  canvas_area->append(add_panel_);
  canvas_area->append(*canvas_scroll);

  // The properties panel, on the right of the canvas and always there, so selecting never moves
  // the canvas: the selected element's or relationship's properties, the document's theme and
  // styles while nothing is selected, or a note while several items are.
  canvas_scroll->set_hexpand(true);
  auto panels = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL);
  panels->append(inspector_);
  panels->append(style_panel_);
  panel_note_.set_wrap(true);
  panel_note_.set_xalign(0);
  panel_note_.set_margin(12);
  panel_note_.add_css_class("dim-label");
  panel_note_.set_visible(false);
  panels->append(panel_note_);
  panels->append(steps_);
  inspector_scroll_.set_child(*panels);
  inspector_scroll_.set_policy(Gtk::PolicyType::NEVER, Gtk::PolicyType::AUTOMATIC);
  inspector_scroll_.set_size_request(240, -1);
  // Entries inside fill the panel's width; that must not widen the panel at the canvas's cost.
  inspector_scroll_.set_hexpand(false);
  inspector_.committed = [this](const dd::host::ElementFields& fields) {
    std::string before = doc_->text(), renamed;
    apply(doc_->update(fields, &renamed), before);
    // A new id: keep the element selected under it.
    if (renamed != fields.id) {
      canvas_.canvas().set_selection({{renamed}, {}});
      canvas_.redraw();
      inspect();
    }
  };
  steps_.edit = [this](dd::editor::StepEdit edit, std::optional<std::size_t> row,
                       const std::string& text) -> std::optional<std::string> {
    std::string before = doc_->text();
    std::optional<std::size_t> selected;
    auto result = doc_->edit_steps(edit, row, text, &selected);
    if (!result) return result.error().message;
    apply(result, before);
    steps_.select(selected);
    canvas_.canvas().set_selected_step(selected);
    canvas_.redraw();
    return std::nullopt;
  };
  steps_.chosen = [this](std::optional<std::size_t> row) {
    canvas_.canvas().set_selected_step(row);
    canvas_.redraw();
  };
  inspector_.style_tag_clicked = [this](const std::string& tag) {
    std::string before = doc_->text();
    apply(doc_->set_style_tag(canvas_.canvas().selection(), tag), before);
  };
  inspector_.check = [this](const dd::host::ElementFields& fields) {
    return doc_ ? doc_->problems(fields) : std::vector<dd::editor::FieldProblem>{};
  };
  inspector_.check_relationship = [this](const dd::host::RelationshipFields& fields) {
    return doc_ ? doc_->problems(fields) : std::vector<dd::editor::FieldProblem>{};
  };
  style_panel_.committed = [this](const dd::host::DocumentFields& fields) {
    std::string before = doc_->text();
    auto op = dd::host::document_operation(doc_->session().model(), doc_->view(), fields);
    if (!op) return apply(op.error(), before);
    if (*op) apply(doc_->apply(**op), before);
  };
  inspector_.committed_relationship = [this](const dd::host::RelationshipFields& fields) {
    std::string before = doc_->text(), renamed;
    apply(doc_->update(fields, &renamed), before);
    // A new name is a new id: keep the line selected under it.
    if (renamed != fields.id) {
      canvas_.canvas().set_selection({{}, {renamed}});
      canvas_.redraw();
      inspect();
    }
  };
  // Text | canvas | panel with a movable divider between each two, as the macOS app's split view:
  // the text starts at 440 and the panel at 280, neither shrinks below what its contents need, and
  // the canvas takes whatever the window gains or loses.
  auto canvas_side = Gtk::make_managed<Gtk::Paned>(Gtk::Orientation::HORIZONTAL);
  canvas_side->set_start_child(*canvas_area);
  canvas_side->set_end_child(inspector_scroll_);
  canvas_side->set_resize_end_child(false);
  canvas_side->set_shrink_end_child(false);
  style_divider(*canvas_side);
  canvas_side_ = canvas_side;
  // The position is the canvas's width; once the paned has a width, leave the panel 280 of it.
  auto sized = std::make_shared<sigc::connection>();
  *sized = canvas_side->property_max_position().signal_changed().connect([canvas_side, sized] {
    int width = canvas_side->get_width();
    if (width <= 0) return;
    canvas_side->set_position(
        std::clamp(width - kDividerWidth - 280, 0, canvas_side->property_max_position().get_value()));
    sized->disconnect();
  });

  auto paned = Gtk::make_managed<Gtk::Paned>(Gtk::Orientation::HORIZONTAL);
  paned->set_start_child(*text_scroll);
  paned->set_end_child(*canvas_side);
  paned->set_position(440);
  paned->set_vexpand(true);
  paned->set_resize_start_child(false);
  paned->set_shrink_start_child(false);
  paned->set_shrink_end_child(false);
  style_divider(*paned);

  status_.set_xalign(0);
  status_.set_ellipsize(Pango::EllipsizeMode::END);
  status_.set_margin_start(10);
  status_.set_margin_end(10);
  status_.set_margin_top(4);
  status_.set_margin_bottom(4);
  status_.add_css_class("caption");

  // The ids the end-to-end tests find these by (host/automation_ids.hpp).
  namespace ids = dd::host::automation_id;
  set_automation_id(*canvas_scroll, ids::kCanvas);  // what is in sight of it
  set_automation_id(text_, ids::kTextPane);
  set_automation_id(status_, ids::kStatus);
  set_automation_id(views_, ids::kViews);
  set_automation_id(add_button_, ids::kAdd);
  set_automation_id(inspector_, ids::kInspector);
  set_automation_id(style_panel_, ids::kStyles);
  set_automation_id(steps_, ids::kSteps);

  auto box = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL);
  box->append(*paned);
  box->append(status_);
  set_child(*box);

  // Canvas gestures become document changes.
  auto& c = canvas_.canvas().callbacks;
  c.selected = [this](const dd::editor::Selection& s) {
    inspect();
    auto span = doc_->revealed(s);
    if (!span) return;
    const std::string& text = doc_->text();
    auto from = iter_at_byte(text, span->from), to = iter_at_byte(text, span->to);
    buffer_->select_range(from, to);
    text_.scroll_to(from);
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
  c.decoration_moved = [this, run](std::size_t index, const dd::Point& at) {
    run([&] { return doc_->move_decoration(index, at); });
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
  c.reparented = [this](const std::string& id, const std::string& parent, const dd::Box& box, bool freeform) {
    std::string after, before = doc_->text();
    apply(doc_->reparent(id, parent, box, freeform, &after), before);
    // The element stays selected under its new id (`edge.web` for `shop.web` moved into `edge`).
    if (!after.empty()) {
      canvas_.canvas().set_selection({{after}, {}});
      canvas_.redraw();
      inspect();
    }
  };
  c.renamed = [this, run](const std::string& id, const std::string& name) { run([&] { return doc_->rename(id, name); }); };
  c.relabelled = [this, run](const std::string& id, const std::optional<std::string>& label) {
    run([&] { return doc_->relabel(id, label); });
  };
  c.deleted = [this, run](const dd::editor::Selection& s) { run([&] { return doc_->remove(s); }); };
  // Sequence views: a step picked on the canvas is the steps panel's row, and an edit made there
  // keeps the step it made selected in both.
  c.step_selected = [this](std::optional<std::size_t> row) { steps_.select(row); };
  c.stepped = [this](const dd::editor::StepGesture& gesture) {
    std::string before = doc_->text();
    std::optional<std::size_t> selected;
    auto result = doc_->edit_steps_on_canvas(gesture, &selected);
    apply(result, before);
    if (!result || !*result) return;
    steps_.select(selected);
    canvas_.canvas().set_selected_step(selected);
    canvas_.redraw();
  };
}

void DocumentWindow::load(const std::string& text) {
  std::string file = path_.empty() ? Glib::get_current_dir() + "/untitled.draw" : path_;
  doc_ = std::make_unique<dd::host::Document>(text, file);
  doc_->attach(canvas_.canvas());
  applying_ = true;
  buffer_->begin_irreversible_action();
  buffer_->set_text(text);
  buffer_->end_irreversible_action();
  buffer_->set_modified(false);
  buffer_->place_cursor(buffer_->begin());
  applying_ = false;
  update_title();
  refresh();
}

Gtk::TextIter DocumentWindow::iter_at_byte(const std::string& text, std::size_t byte) {
  int chars = 0;
  for (std::size_t i = 0; i < std::min(byte, text.size()); ++i)
    if ((static_cast<unsigned char>(text[i]) & 0xC0) != 0x80) ++chars;
  return buffer_->get_iter_at_offset(chars);
}

void DocumentWindow::sync_from_text() {
  timer_.disconnect();
  doc_->set_text(buffer_->get_text(true));
  refresh();
}

void DocumentWindow::refresh() {
  auto refreshed = doc_->refresh();
  updating_views_ = true;
  std::vector<Glib::ustring> names;
  for (const auto& id : doc_->views()) names.push_back("view " + id);
  view_names_->splice(0, view_names_->get_n_items(), names);
  const auto& views = doc_->views();
  auto it = std::find(views.begin(), views.end(), doc_->view());
  if (it != views.end()) views_.set_selected(static_cast<guint>(it - views.begin()));
  views_.set_sensitive(views.size() > 1);  // nothing to choose between with one view
  remove_view_action_->set_enabled(views.size() > 1);  // a document keeps one view
  updating_views_ = false;
  if (refreshed.render) canvas_.show_render(*refreshed.render);
  else canvas_.clear();
  inspect();

  // Diagnostics: underlined in the text, the one under the caret named in the status line.
  marks_.clear();
  buffer_->remove_tag_by_name("dd-error", buffer_->begin(), buffer_->end());
  buffer_->remove_tag_by_name("dd-warning", buffer_->begin(), buffer_->end());
  const std::string& text = doc_->text();
  if (buffer_->get_text(true).raw() == text) {
    auto map = char_map(text);
    int length = buffer_->get_char_count();
    for (const auto& d : doc_->session().parsed().diagnostics) {
      int from = map[std::min<std::size_t>(d.span.from, text.size())];
      int to = map[std::min<std::size_t>(std::max(d.span.to, d.span.from), text.size())];
      if (to == from) {
        if (to < length) ++to;
        else if (from > 0) --from;
      }
      bool error = d.severity == dd::dsl::Severity::Error;
      buffer_->apply_tag_by_name(error ? "dd-error" : "dd-warning", buffer_->get_iter_at_offset(from),
                                 buffer_->get_iter_at_offset(to));
      marks_.push_back({from, to, error, d.message});
    }
  }
  summary_ = refreshed.status;
  summary_error_ = refreshed.error;
  showing_mark_ = false;
  flash(summary_, summary_error_);
  show_caret_diagnostic();
}

void DocumentWindow::restyle() {
  for (const char* tag : {"dd-comment", "dd-string", "dd-number", "dd-keyword", "dd-kind", "dd-definition",
                          "dd-punctuation"})
    buffer_->remove_tag_by_name(tag, buffer_->begin(), buffer_->end());
  std::string text = buffer_->get_text(true);
  auto map = char_map(text);
  for (const auto& t : dd::dsl::highlight(text))
    if (const char* tag = tag_name(t.kind))
      buffer_->apply_tag_by_name(tag, buffer_->get_iter_at_offset(map[t.from]), buffer_->get_iter_at_offset(map[t.to]));
}

void DocumentWindow::show_caret_diagnostic() {
  int caret = buffer_->property_cursor_position();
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
  status_.set_text(message);
  if (error) status_.add_css_class("error");
  else status_.remove_css_class("error");
}

void DocumentWindow::apply(const Result<std::optional<dd::host::Change>>& result, const std::string& before) {
  if (!result) return flash(result.error().message, true);
  if (!*result) return;
  applying_ = true;
  buffer_->begin_user_action();
  for (const auto& e : (*result)->edits) {  // last first, so earlier offsets stay valid
    auto from = iter_at_byte(before, e.from), to = iter_at_byte(before, e.to);
    auto at = buffer_->erase(from, to);
    buffer_->insert(at, e.insert);
  }
  buffer_->end_user_action();
  applying_ = false;
  // Lines named for their routes stay selected under their names.
  if (!(*result)->renamed_lines.empty())
    canvas_.canvas().set_selection(
        dd::editor::follow_line_renames(canvas_.canvas().selection(), (*result)->renamed_lines));
  refresh();
  if ((*result)->note) flash(*(*result)->note);
}

void DocumentWindow::add_element(const std::string& kind) {
  std::string created, before = doc_->text();
  apply(doc_->add(kind, &created, canvas_.canvas().selection()), before);
  if (!created.empty()) {
    canvas_.canvas().set_selection({{created}, {}});
    canvas_.redraw();
    inspect();
  }
}

bool DocumentWindow::add_port(const std::string& owner) {
  std::string created, before = doc_->text();
  apply(doc_->add_port(owner, &created), before);
  if (created.empty()) return false;
  canvas_.canvas().set_selection({{created}, {}});
  canvas_.redraw();
  inspect();
  return true;
}

void DocumentWindow::new_view(const std::string& id) {
  std::string before = doc_->text();
  apply(doc_->add_view(id), before);
}

void DocumentWindow::open_inside(const std::string& element) {
  std::string before = doc_->text();
  auto change = doc_->open_inside(element);
  if (change && !*change) return refresh();  // a view of it was there already: show it
  apply(change, before);
}

void DocumentWindow::rename_view(const std::string& id) {
  std::string before = doc_->text();
  apply(doc_->rename_view(id), before);
}

void DocumentWindow::rename_element(const std::string& element, const std::string& to) {
  std::string before = doc_->text(), renamed;
  auto selection = canvas_.canvas().selection();
  apply(doc_->rename_element(element, to, &renamed), before);
  if (renamed == element) return;
  selection = doc_->follow_rename(std::move(selection), element, renamed);
  canvas_.canvas().set_selection(selection);
  canvas_.redraw();
  inspect();
}

std::size_t DocumentWindow::cursor_byte() {
  // A text change still waiting for its sync goes in first, so the cursor and the parse agree.
  if (timer_.connected()) sync_from_text();
  auto cursor = buffer_->get_iter_at_mark(buffer_->get_insert());
  return buffer_->get_text(buffer_->begin(), cursor, true).bytes();
}

std::optional<std::string> DocumentWindow::element_to_rename() {
  const auto* root = get_root();
  const Gtk::Widget* focus = root ? root->get_focus() : nullptr;
  bool in_text = focus && (focus == &text_ || focus->is_ancestor(text_));
  std::size_t caret = cursor_byte();
  return doc_->element_to_rename(canvas_.canvas().selection(), in_text, caret);
}

void DocumentWindow::ask_rename_element() {
  auto element = element_to_rename();
  if (!element) {
    flash(std::string(dd::host::Document::kNothingToRename), true);
    return;
  }
  auto fields = doc_->fields(*element);
  if (!fields) return;
  ask_name("Rename Element", "New name for " + *element + " (letters, digits and _):", "Rename", fields->local_id,
           [this, id = *element](const std::string& to) { rename_element(id, to); });
}

void DocumentWindow::ask_connector_label() {
  auto line = dd::host::selected_line(canvas_.canvas().selection());
  if (!line) return flash("Select one line to draw it as connectors", true);
  ask_name("Draw as Connectors", std::string(dd::host::kConnectorLabelPrompt) + ":", "Draw",
           doc_->suggested_connector_label(*line),
           [this, line = *line](const std::string& label) { set_connector(line, label); });
}

void DocumentWindow::set_connector(std::string relationship, std::optional<std::string> label) {
  std::string before = doc_->text();
  apply(doc_->set_connector(relationship, std::move(label)), before);
}

void DocumentWindow::remove_view() {
  std::string before = doc_->text();
  apply(doc_->remove_view(), before);
}

void DocumentWindow::ask_clear_canvas() {
  if (timer_.connected()) sync_from_text();
  // Saved or untouched, undo is enough; an empty diagram has nothing to clear.
  if (!buffer_->get_modified() || doc_->text() == dd::host::Document::kEmptyText) return clear_canvas();
  auto alert = Gtk::AlertDialog::create("Clear the canvas?");
  alert->set_detail(std::string(dd::host::Document::kClearDetail));
  alert->set_buttons({"Cancel", "Clear"});
  alert->set_cancel_button(0);
  alert->set_default_button(0);  // Return keeps the changes, as cloud_dialog.cpp's Delete does
  alert->choose(*this, [this, alert](const Glib::RefPtr<Gio::AsyncResult>& answer) {
    try {
      if (alert->choose_finish(answer) == 1) clear_canvas();
    } catch (const Glib::Error&) {
      // dismissed
    }
  });
}

void DocumentWindow::clear_canvas() {
  if (timer_.connected()) sync_from_text();  // the change replaces the whole text, typing included
  std::string before = doc_->text();
  apply(doc_->clear(), before);  // the refresh drops the selection, as nothing selected is left
}

int DocumentWindow::sync_indent_size() {
  int size = kept_indent_ > 0 ? kept_indent_ : dd::host::read_indent_size();
  indent_action_->change_state(size);
  return size;
}

const dd::host::WrapChoice& DocumentWindow::sync_wrap() {
  const dd::host::WrapChoice& choice = kept_wrap_ ? *kept_wrap_ : dd::host::read_wrap();
  wrap_action_->change_state(Glib::ustring(std::string(choice.key)));
  return choice;
}

bool DocumentWindow::sync_group() {
  const bool group = kept_group_ ? *kept_group_ : dd::host::read_group();
  group_action_->change_state(group);
  return group;
}

void DocumentWindow::format_text() {
  if (timer_.connected()) sync_from_text();  // format what is typed, not what was last read
  int size = sync_indent_size();
  std::string before = doc_->text();
  apply(doc_->format(dd::host::format_options(size, sync_wrap(), sync_group())), before);
}

void DocumentWindow::ask_name(const std::string& title, const std::string& prompt, const std::string& verb,
                              const std::string& initial, std::function<void(const std::string&)> done) {
  prompt_ = std::make_unique<Gtk::Window>();
  prompt_->set_title(title);
  prompt_->set_transient_for(*this);
  prompt_->set_modal(true);
  prompt_->set_resizable(false);
  prompt_->set_hide_on_close(true);
  auto box = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 8);
  box->set_margin(12);
  auto label = Gtk::make_managed<Gtk::Label>(prompt);
  label->set_halign(Gtk::Align::START);
  auto entry = Gtk::make_managed<Gtk::Entry>();
  entry->set_text(initial);
  entry->set_activates_default(true);
  auto buttons = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 8);
  buttons->set_halign(Gtk::Align::END);
  auto cancel = Gtk::make_managed<Gtk::Button>("Cancel");
  auto ok = Gtk::make_managed<Gtk::Button>(verb);
  ok->add_css_class("suggested-action");
  buttons->append(*cancel);
  buttons->append(*ok);
  box->append(*label);
  box->append(*entry);
  box->append(*buttons);
  prompt_->set_child(*box);
  prompt_->set_default_widget(*ok);
  cancel->signal_clicked().connect([this] { prompt_->hide(); });
  // Escape cancels, as in the other shells' dialogs.
  auto keys = Gtk::ShortcutController::create();
  keys->add_shortcut(Gtk::Shortcut::create(Gtk::KeyvalTrigger::create(GDK_KEY_Escape),
                                           Gtk::CallbackAction::create([this](Gtk::Widget&, const Glib::VariantBase&) {
                                             prompt_->hide();
                                             return true;
                                           })));
  prompt_->add_controller(keys);
  ok->signal_clicked().connect([this, entry, done = std::move(done)] {
    std::string name = entry->get_text();
    prompt_->hide();
    done(name);
  });
  prompt_->present();
  entry->grab_focus();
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
  inspector_.show_swatches(element || relationship ? doc_->style_swatches(selection)
                                                   : std::vector<dd::editor::StyleSwatch>{});
  if (relationship)
    inspector_.show_fields(relationship);
  else
    inspector_.show_fields(element);
  std::size_t selected = selection.elements.size() + selection.relationships.size();
  std::optional<dd::host::DocumentFields> document;
  if (selected == 0) {
    document = dd::host::document_fields(doc_->session().model(), doc_->view());
    style_panel_.set_choices(doc_->choices());
  }
  style_panel_.show_fields(document);
  // A view of a scenario shows its steps below, whatever is selected.
  bool scenario = !doc_->scenario().empty();
  steps_.show_steps(scenario ? std::optional(doc_->steps()) : std::nullopt, doc_->step_templates());
  bool note = !element && !relationship && !document;
  panel_note_.set_visible(note);
  if (note)
    panel_note_.set_text(selected > 1 ? std::to_string(selected) +
                                            " items selected. Select one element or relationship to "
                                            "edit its properties."
                                      : "Nothing to edit here.");
}

void DocumentWindow::undo() {
  if (buffer_->get_can_undo()) buffer_->undo();
  sync_from_text();
}

void DocumentWindow::redo() {
  if (buffer_->get_can_redo()) buffer_->redo();
  sync_from_text();
}

void DocumentWindow::zoom_by(double factor) { canvas_.set_zoom(canvas_.zoom() * factor); }
void DocumentWindow::zoom_actual() { canvas_.set_zoom(1); }

void DocumentWindow::zoom_to_fit() {
  canvas_.set_zoom(canvas_.canvas().fit_zoom(canvas_scroll_->get_width(), canvas_scroll_->get_height()));
  canvas_scroll_->get_hadjustment()->set_value(0);
  canvas_scroll_->get_vadjustment()->set_value(0);
}

void DocumentWindow::update_title() {
  std::string name = cloud_ ? cloud_->name + " (" + std::string(dd::host::cloud::label(cloud_->provider)) + ")"
                     : path_.empty() ? "Untitled"
                                     : Glib::path_get_basename(path_);
  set_title((buffer_->get_modified() ? "• " : "") + name + " — DiaDraw");
}

void DocumentWindow::write_to(const std::string& path) {
  std::ofstream out(path, std::ios::binary);
  out << buffer_->get_text(true);
  if (!out) return flash("Could not save " + path, true);
  path_ = path;
  cloud_.reset();
  buffer_->set_modified(false);
  update_title();
}

void DocumentWindow::save() {
  if (cloud_) {
    namespace cloud = dd::host::cloud;
    std::weak_ptr<bool> alive = alive_;
    // Keep the app running until the save is done, even if the last window closes meanwhile.
    Glib::RefPtr<Gio::Application> app = Gio::Application::get_default();
    if (app) app->hold();
    flash("Saving to " + std::string(cloud::label(cloud_->provider)) + "…");
    cloud_saver_.save(post_to_main, *cloud_, buffer_->get_text(true),
                      [this, alive, app](const cloud::SaveOutcome& outcome) {
                        if (app) app->release();
                        if (alive.expired()) return;
                        // The sign-in ran out: sign in from the dialog, then save again.
                        if (outcome.needs_sign_in) return show_cloud(outcome.place.provider, outcome.message);
                        if (!outcome.ok) return flash(outcome.message, true);
                        // Typing meanwhile, or a move to another place, keeps the document modified.
                        if (cloud_ && cloud_->provider == outcome.place.provider && cloud_->id == outcome.place.id &&
                            std::string(buffer_->get_text(true)) == outcome.text)
                          buffer_->set_modified(false);
                        update_title();
                        flash(outcome.message);
                      });
    return;
  }
  if (path_.empty()) return save_as();
  write_to(path_);
}

void DocumentWindow::set_cloud(const dd::host::cloud::Place& place, const std::string& text) {
  cloud_ = place;
  last_provider_ = place.provider;
  path_.clear();
  if (std::string(buffer_->get_text(true)) == text) buffer_->set_modified(false);
  update_title();
}

void DocumentWindow::show_cloud(std::optional<dd::host::cloud::Provider> provider, const std::string& message) {
  namespace cloud = dd::host::cloud;
  if (!cloud_dialog_) {
    CloudDialog::Callbacks callbacks;
    callbacks.text = [this] { return std::string(buffer_->get_text(true)); };
    callbacks.suggested_name = [this] {
      return cloud_ ? cloud::plain_name(cloud_->name)
                    : path_.empty() ? std::string("Untitled") : cloud::plain_name(Glib::path_get_basename(path_));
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
      DocumentWindow* target = this;
      if (!path_.empty() || cloud_ || buffer_->get_modified()) target = open_window ? open_window("", text) : nullptr;
      else load(text);
      if (target) target->set_cloud(place, text);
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
        buffer_->set_modified(true);
        update_title();
      }
    };
    cloud_dialog_ = std::make_unique<CloudDialog>(*this, std::move(callbacks));
  }
  const auto chosen = provider ? *provider : cloud_ ? cloud_->provider : last_provider_;
  last_provider_ = chosen;
  cloud_dialog_->show_for(chosen, message);
}

void DocumentWindow::save_as() {
  auto dialog = Gtk::FileDialog::create();
  dialog->set_initial_name(path_.empty() ? "untitled.draw" : Glib::path_get_basename(path_));
  dialog->save(*this, [this, dialog](const Glib::RefPtr<Gio::AsyncResult>& result) {
    try {
      if (auto file = dialog->save_finish(result)) write_to(file->get_path());
    } catch (const Glib::Error&) {
      // cancelled
    }
  });
}

void DocumentWindow::export_as(const std::string& extension) {
  Result<std::string> data = extension == "svg"      ? doc_->svg()
                             : extension == "png"    ? doc_->png()
                             : extension == "pdf"    ? doc_->pdf()
                             : extension == "drawio" ? Result<std::string>(doc_->drawio())
                                                     : Result<std::string>(doc_->bpmn());
  if (!data) return flash(data.error().message, true);
  std::string base = path_.empty() ? "untitled" : Glib::path_get_basename(path_);
  if (auto dot = base.rfind('.'); dot != std::string::npos) base.resize(dot);
  auto dialog = Gtk::FileDialog::create();
  dialog->set_initial_name(base + "." + extension);
  auto bytes = std::make_shared<std::string>(std::move(*data));
  dialog->save(*this, [this, dialog, bytes](const Glib::RefPtr<Gio::AsyncResult>& result) {
    try {
      if (auto file = dialog->save_finish(result)) {
        std::ofstream out(file->get_path(), std::ios::binary);
        out << *bytes;
        if (!out) flash("Could not write " + file->get_path(), true);
      }
    } catch (const Glib::Error&) {
      // cancelled
    }
  });
}

// ── Panels ──

void DocumentWindow::show_text_pane(bool shown) {
  if (shown == text_scroll_->get_visible()) return;
  if (!shown) give_focus_to_canvas(*text_scroll_);
  // A paned hides its divider with a hidden child, and keeps the text's width for its return.
  text_scroll_->set_visible(shown);
  text_pane_action_->change_state(shown);
}

void DocumentWindow::show_properties_panel(bool shown) {
  if (shown == inspector_scroll_.get_visible()) return;
  if (!shown) {
    give_focus_to_canvas(inspector_scroll_);
    if (inspector_scroll_.get_width() > 0) panel_width_ = inspector_scroll_.get_width();
  }
  inspector_scroll_.set_visible(shown);
  properties_action_->change_state(shown);
  // The paned's position is the canvas's width, which the window may have changed meanwhile: give
  // the panel back the width it had.
  if (shown && canvas_side_->get_width() > 0)
    canvas_side_->set_position(std::max(0, canvas_side_->get_width() - kDividerWidth - panel_width_));
}

void DocumentWindow::give_focus_to_canvas(Gtk::Widget& leaving) {
  auto focus_in_leaving = [this, &leaving] {
    const Gtk::Widget* focus = get_focus();
    return focus && (focus == &leaving || focus->is_ancestor(leaving));
  };
  auto move = [this, &leaving, focus_in_leaving] {
    if (leaving.get_visible()) return;  // shown again meanwhile
    if (!get_focus() || focus_in_leaving()) canvas_.focus();
  };
  if (focus_in_leaving()) canvas_.focus();
  // The menu gives the focus back when it closes, which may be after its action ran: look again
  // then. `leaving` is one of the window's own panes, so it lives as long as the window.
  Glib::signal_idle().connect_once([move, alive = std::weak_ptr<bool>(alive_)] {
    if (alive.lock()) move();
  });
}

// ── Scripted tests ──

/// The window as the shared script interpreter (diadraw/canvas/script.hpp) drives it.
class WindowScriptShell final : public dd::canvas::CanvasScriptShell {
 public:
  explicit WindowScriptShell(DocumentWindow& w) : w_(w) {}

  dd::canvas::Canvas& canvas() override { return w_.canvas_.canvas(); }
  std::vector<std::string> views() override { return w_.doc_->views(); }
  std::string current_view() override { return w_.doc_->view(); }
  void choose_view(const std::string& id) override {
    w_.doc_->choose_view(id);
    w_.refresh();
  }
  void redraw() override { w_.canvas_.redraw(); }
  void inspect() override { w_.inspect(); }

  void press(dd::draw::Point at, int clicks, dd::canvas::Modifiers modifiers) override {
    w_.canvas_.press(at.x, at.y, clicks, modifiers);
  }
  void drag_to(dd::draw::Point at, dd::canvas::Modifiers modifiers) override {
    w_.canvas_.drag_to(at.x, at.y, modifiers);
  }
  void release(dd::draw::Point at, dd::canvas::Modifiers modifiers) override {
    w_.canvas_.release(at.x, at.y, modifiers);
  }
  bool commit_editing(const std::string& text) override { return w_.canvas_.commit_editing(text); }
  void select_all() override {
    if (canvas().select_all()) w_.canvas_.redraw();
  }
  void delete_selection() override { w_.canvas_.delete_selection(); }
  void set_grid(double step) override {
    canvas().set_grid(step);
    w_.grid_action_->change_state(canvas().grid() > 0);  // keeps Show Grid's check mark and next toggle right
    w_.canvas_.redraw();
  }

  void undo() override { w_.undo(); }
  void redo() override { w_.redo(); }
  bool add_element(const std::string& kind) override {
    if (!dd::host::is_add_choice(kind)) return false;
    w_.add_element(kind);
    return true;
  }
  bool add_port(const std::string& element) override { return w_.add_port(element); }
  std::string suggested_connector_label(const std::string& relationship) override {
    return w_.doc_->suggested_connector_label(relationship);
  }
  void set_connector(const std::string& relationship, const std::optional<std::string>& label) override {
    w_.set_connector(relationship, label);
  }
  void open_inside(const std::string& element) override { w_.open_inside(element); }
  void new_view(const std::string& name) override { w_.new_view(name); }
  void rename_view(const std::string& name) override { w_.rename_view(name); }
  void remove_view() override { w_.remove_view(); }
  void clear_canvas() override { w_.clear_canvas(); }
  std::optional<std::string> element_at_caret() override {
    return or_say_why(w_.doc_->element_at(w_.cursor_byte()));
  }
  std::optional<std::string> selected_element_to_rename() override {
    return or_say_why(w_.doc_->element_to_rename(canvas().selection(), false, dd::host::Document::kNoCaret));
  }
  void rename_element(const std::string& element, const std::string& name) override {
    w_.rename_element(element, name);
  }
  void format_text() override { w_.format_text(); }
  bool set_indent(int size) override {
    if (std::ranges::find(dd::host::kIndentSizes, size) == std::end(dd::host::kIndentSizes)) return false;
    w_.kept_indent_ = size;  // for this run: the settings file stays as it is
    w_.sync_indent_size();
    return true;
  }
  bool set_wrap(const std::string& choice) override {
    const dd::host::WrapChoice* wrap = dd::host::find_wrap(choice);
    if (!wrap) return false;
    w_.kept_wrap_ = wrap;  // for this run, as the indent size
    w_.sync_wrap();
    return true;
  }
  void set_group(bool group) override {
    w_.kept_group_ = group;  // for this run, as the indent size
    w_.sync_group();
  }

  bool type_line(const std::string& line) override {
    w_.buffer_->begin_user_action();
    w_.buffer_->insert(w_.buffer_->end(), line + "\n");
    w_.buffer_->end_user_action();
    w_.sync_from_text();
    return true;
  }
  void place_caret(int line, int column) override {
    auto at = w_.buffer_->get_iter_at_line(line - 1);
    at.forward_chars(column - 1);
    w_.buffer_->place_cursor(at);
    w_.text_.grab_focus();
  }
  bool type_keys(const std::string& text) override {
    w_.text_.grab_focus();
    const Glib::ustring typed(text);
    for (auto it = typed.begin(); it != typed.end(); ++it) {  // one key at a time
      w_.buffer_->begin_user_action();
      w_.buffer_->insert_at_cursor(Glib::ustring(1, *it));
      w_.buffer_->end_user_action();
    }
    return true;
  }
  bool press_text_key(const std::string& key) override {
    static const std::pair<const char*, guint> kKeys[] = {
        {"up", GDK_KEY_Up},         {"down", GDK_KEY_Down}, {"pageup", GDK_KEY_Page_Up}, {"pagedown", GDK_KEY_Page_Down},
        {"enter", GDK_KEY_Return},  {"tab", GDK_KEY_Tab},   {"escape", GDK_KEY_Escape},  {"complete", GDK_KEY_space}};
    const auto* found = std::ranges::find_if(kKeys, [&](const auto& k) { return key == k.first; });
    if (found == std::end(kKeys)) return false;
    w_.text_.grab_focus();
    const auto state = key == "complete" ? Gdk::ModifierType::CONTROL_MASK : Gdk::ModifierType{};
    if (w_.completion_->press(found->second, state)) return true;
    // What the text view does with the key when the list does not take it.
    if (key == "enter" || key == "tab") {
      w_.buffer_->begin_user_action();
      w_.buffer_->insert_at_cursor(key == "enter" ? "\n" : "\t");
      w_.buffer_->end_user_action();
    }
    return true;
  }
  dd::canvas::CompletionList completions() override { return w_.completion_->list(); }
  std::vector<dd::canvas::FoldMarker> folds() override {
    std::vector<dd::canvas::FoldMarker> out;
    for (const auto& m : w_.folds_->markers()) out.push_back({m.line, m.folded});
    return out;
  }
  bool toggle_fold(int line) override { return w_.folds_->toggle(line); }

  bool inspecting() override { return w_.inspector_.get_visible(); }
  bool set_inspector_field(const std::string& field, const std::string& value) override {
    return w_.inspector_.set_field(field, value);
  }
  bool type_inspector_field(const std::string& field, const std::string& value) override {
    return w_.inspector_.type_field(field, value);
  }
  std::vector<dd::editor::FieldProblem> invalid_fields() override { return w_.inspector_.invalid_fields(); }
  bool click_swatch(const std::string& tag) override { return w_.inspector_.click_swatch(tag); }
  bool set_style_field(const std::string& field, const std::string& value) override {
    return w_.style_panel_.set_field(field, value);
  }

  std::vector<dd::editor::StepRow> step_rows() override { return w_.steps_.shown_rows(); }
  std::optional<std::size_t> selected_step() override { return w_.steps_.selected(); }
  std::string step_error() override { return w_.steps_.error(); }
  bool add_step(const std::string& label) override { return w_.steps_.add(label); }
  void select_step(std::size_t row) override { w_.steps_.select(row); }
  bool type_step(std::size_t row, const std::string& text) override { return w_.steps_.type_row(row, text); }
  bool press_step_button(const std::string& button) override { return w_.steps_.press(button); }

  void toggle_text_pane() override { w_.show_text_pane(!w_.text_scroll_->get_visible()); }
  void toggle_properties_panel() override { w_.show_properties_panel(!w_.inspector_scroll_.get_visible()); }
  bool text_pane_shown() override { return w_.text_scroll_->get_visible(); }
  bool properties_panel_shown() override { return w_.inspector_scroll_.get_visible(); }
  bool panel_checks_agree() override {
    bool text_checked = false;
    bool properties_checked = false;
    w_.text_pane_action_->get_state(text_checked);
    w_.properties_action_->get_state(properties_checked);
    return text_checked == text_pane_shown() && properties_checked == properties_panel_shown();
  }

  // raw(): streaming a Glib::ustring converts it to the locale's charset, which throws on any
  // non-ASCII text under the C locale (as on CI); the log is UTF-8 like the expected files.
  std::string text() override { return w_.buffer_->get_text(true).raw(); }
  std::string status() override { return w_.status_.get_text().raw(); }

 private:
  /// Rename Element… with nothing to rename says why, as for a person.
  std::optional<std::string> or_say_why(std::optional<std::string> element) {
    if (!element) w_.flash(std::string(dd::host::Document::kNothingToRename), true);
    return element;
  }
  DocumentWindow& w_;
};

std::string DocumentWindow::run_script(const std::string& script) {
  sync_from_text();
  canvas_.scripted = true;
  WindowScriptShell shell(*this);
  std::string log = dd::canvas::run_script(shell, script);
  canvas_.scripted = false;
  return log;
}

}  // namespace dd::gtk
