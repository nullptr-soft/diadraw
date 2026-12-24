// The document window's widgets: the menus and their actions, the toolbar, the panes and the
// dividers between them, built once when the window opens, and the side panes shown or hidden.

#include "window.hpp"

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "automation.hpp"
#include "host/automation_ids.hpp"
#include "host/settings.hpp"
#include "menus.hpp"

namespace dd::gtk {

namespace {

    /// The width of a divider between the window's panes, as on the other platforms.
    constexpr int kDividerWidth = 8;

    /// Gives a divider the look the other platforms have: a bar with a grip of three dots in its
    /// middle. The style sheet goes to the display once, for every window.
    void style_divider(Gtk::Paned& paned)
    {
        [[maybe_unused]] static const bool installed = [] {
            auto css = Gtk::CssProvider::create();
            css->load_from_data(
                "paned.dd-divider > separator.wide { min-width: " + std::to_string(kDividerWidth)
                + "px; }"
                  R"(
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
            Gtk::StyleProvider::add_provider_for_display(
                Gdk::Display::get_default(), css, GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
            return true;
        }();
        paned.set_wide_handle(true);
        paned.add_css_class("dd-divider");
    }

} // namespace

void DocumentWindow::set_grid(host::GridSettings grid)
{
    grid_ = grid;
    grid_size_action_->change_state(grid.size);
    grid_action_->change_state(grid.visible);
    canvas_.canvas().set_grid(grid.step());
    canvas_.redraw();
}

void DocumentWindow::set_guides(bool on)
{
    canvas_.canvas().set_guides(on);
    guides_action_->change_state(on);
}

void DocumentWindow::build()
{
    // Header bar: the view on the left; Add and the menu on the right.
    auto header = Gtk::make_managed<Gtk::HeaderBar>();
    view_names_ = Gtk::StringList::create({ });
    views_.set_model(view_names_);
    views_.property_selected().signal_changed().connect([this] {
        if (updating_views_) {
            return;
        }
        auto i = views_.get_selected();
        if (i < doc_->views().size()) {
            doc_->choose_view(doc_->views()[i]);
            refresh();
        }
    });
    header->pack_start(views_);
    // Beside the picker: add, rename and remove views.
    auto view_button = Gtk::make_managed<Gtk::MenuButton>();
    view_button->set_icon_name("view-more-symbolic");
    view_button->set_tooltip_text(
        "Add, rename or remove views, add a sequence diagram, or open what an element holds");
    view_button->set_menu_model(view_menu(*get_application()));
    header->pack_start(*view_button);
    // The main menu, from the host's table of commands (menus.hpp).
    auto menu_button = Gtk::make_managed<Gtk::MenuButton>();
    menu_button->set_icon_name("open-menu-symbolic");
    menu_button->set_menu_model(main_menu(*get_application()));
    // Indent Size, Wrap Properties, Check Notation and Group Statements are shared by every window:
    // show what another window may have chosen.
    if (auto* popover = menu_button->get_popover()) {
        popover->signal_show().connect([this] {
            sync_indent_size();
            sync_wrap();
            set_check_notation(kept_check_notation_.value_or(dd::host::read_check_notation()));
            sync_group();
        });
    }
    header->pack_end(*menu_button);
    // Give Feedback: always in sight and one click away, beside the main menu.
    auto feedback = Gtk::make_managed<Gtk::Button>("Give Feedback");
    feedback->set_action_name("app.send-feedback");
    feedback->set_tooltip_text(
        "Send an idea, a wish or anything that could be easier (opens a form on GitHub)");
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
        if (open) {
            add_panel_.focus_search();
        }
    });
    add_action("add-shape", [this] {
        if (add_button_.get_active()) {
            add_panel_.focus_search();
        } else {
            add_button_.set_active(true);
        }
    });
    header->pack_end(add_button_);
    set_titlebar(*header);

    add_action("save", sigc::mem_fun(*this, &DocumentWindow::save));
    add_action("save-as", sigc::mem_fun(*this, &DocumentWindow::save_as));
    add_action("cloud", [this] { show_cloud(); });
    add_action("share", sigc::mem_fun(*this, &DocumentWindow::share_link));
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
    add_action("new-scenario", [this] {
        ask_name("New Sequence Diagram", "Scenario name (letters, digits and _):", "Add",
            doc_->fresh_scenario(), [this](const std::string& id) { new_scenario(id); });
    });
    add_action("rename-view", [this] {
        ask_name("Rename View", "View name (letters, digits and _):", "Rename", doc_->view(),
            [this](const std::string& id) { rename_view(id); });
    });
    remove_view_action_
        = add_action("remove-view", sigc::mem_fun(*this, &DocumentWindow::remove_view));
    add_action("rename-element", sigc::mem_fun(*this, &DocumentWindow::ask_rename_element));
    add_action("add-port", [this] {
        auto element = element_to_rename();
        if (!element) {
            return flash(
                "Select one element, or put the cursor on its name, to add a port to it", true);
        }
        add_port(*element);
    });
    for (bool provided : { true, false }) {
        add_action(
            provided ? "add-provided-interface" : "add-required-interface", [this, provided] {
                auto element = element_to_rename();
                if (!element) {
                    return flash("Select one element or port, or put the cursor on its name, to "
                                 "add an interface to it",
                        true);
                }
                add_interface(*element, provided);
            });
    }
    add_action("switch-interface", [this] {
        auto line = dd::host::selected_line(canvas_.canvas().selection());
        if (!line || (!switch_interface_line(*line) && !doc_->is_interface_line(*line))) {
            flash("Select one line that provides or requires an interface to switch it", true);
        }
    });
    add_action("draw-connectors", sigc::mem_fun(*this, &DocumentWindow::ask_connector_label));
    add_action("draw-line", [this] {
        auto line = dd::host::selected_line(canvas_.canvas().selection());
        if (!line) {
            return flash("Select one line to draw it as a line again", true);
        }
        set_connector(*line, std::nullopt);
    });
    add_action("open-inside", [this] {
        auto element = element_to_rename();
        if (!element) {
            return flash(
                "Select one element, or put the cursor on its name, to open what it holds", true);
        }
        open_inside(*element);
    });
    add_action("present", sigc::mem_fun(*this, &DocumentWindow::present_diagram));
    add_action("zoom-in", [this] { zoom_by(1.25); });
    add_action("zoom-out", [this] { zoom_by(1 / 1.25); });
    add_action("zoom-actual", sigc::mem_fun(*this, &DocumentWindow::zoom_actual));
    add_action("zoom-fit", sigc::mem_fun(*this, &DocumentWindow::zoom_to_fit));
    grid_action_ = add_action_bool("grid", [this] {
        set_grid({ grid_.size, !grid_.visible });
        keep_grid_ = !host::write_grid(grid_);
    });
    grid_size_action_ = add_action_radio_integer(
        "grid-size",
        [this](int size) {
            if (std::ranges::find(host::kGridSizes, size) != std::end(host::kGridSizes)) {
                set_grid({ size, true });
                keep_grid_ = !host::write_grid(grid_);
            }
        },
        grid_.size);
    guides_action_ = add_action_bool("guides", [this] {
        set_guides(!canvas_.canvas().guides());
        keep_guides_ = !host::write_guides(canvas_.canvas().guides());
    });
    set_grid(host::read_grid());
    set_guides(host::read_guides());
    // Another window may have changed the app preferences while this one was inactive.
    property_is_active().signal_changed().connect([this] {
        if (!is_active() || canvas_.scripted) {
            return;
        }
        if (!keep_grid_) {
            auto grid = host::read_grid();
            if (grid.visible != grid_.visible || grid.size != grid_.size) {
                set_grid(grid);
            }
        }
        if (!keep_guides_) {
            set_guides(host::read_guides());
        }
    });
    text_pane_action_ = add_action_bool(
        "text-pane", [this] { show_text_pane(!text_scroll_->get_visible()); }, true);
    properties_action_ = add_action_bool(
        "properties-panel", [this] { show_properties_panel(!inspector_scroll_.get_visible()); },
        true);
    add_action("format", sigc::mem_fun(*this, &DocumentWindow::format_text));
    // Indent Size: remembered in the settings file for every window and the next run.
    indent_action_ = add_action_radio_integer(
        "indent-size",
        [this](int size) {
            indent_action_->change_state(size);
            // Kept for this window when the settings file cannot be written.
            kept_indent_ = dd::host::write_indent_size(size) ? 0 : size;
        },
        dd::host::read_indent_size());
    // Wrap Properties: remembered the same way.
    wrap_action_ = add_action_radio_string(
        "wrap",
        [this](const Glib::ustring& key) {
            const dd::host::WrapChoice* choice = dd::host::find_wrap(key.raw());
            if (!choice) {
                return;
            }
            wrap_action_->change_state(key);
            kept_wrap_ = dd::host::write_wrap(*choice) ? nullptr : choice;
        },
        std::string(dd::host::read_wrap().key));
    // Check Notation: remembered the same way, and shown in the text at once.
    check_notation_action_ = add_action_bool(
        "check-notation",
        [this] {
            const bool on = !doc_->session().check_notation();
            kept_check_notation_
                = dd::host::write_check_notation(on) ? std::nullopt : std::optional<bool>(on);
            set_check_notation(on);
        },
        dd::host::read_check_notation());
    // Group Statements: remembered the same way.
    group_action_ = add_action_bool(
        "group-statements",
        [this] {
            const bool group = !sync_group();
            group_action_->change_state(group);
            kept_group_ = dd::host::write_group(group) ? std::nullopt : std::optional<bool>(group);
        },
        dd::host::read_group());
    for (const auto& format : export_formats()) {
        add_action("export-" + std::string(format.ext),
            [this, ext = std::string(format.ext)] { export_as(ext); });
    }

    // The text pane.
    buffer_ = Gtk::TextBuffer::create();
    buffer_->set_enable_undo(true);
    auto colour = [&](const char* name, const char* rgba) {
        buffer_->create_tag(name)->property_foreground() = rgba;
    };
    colour("dd-comment", "#8e8e93");
    colour("dd-string", "#d12f1b");
    colour("dd-number", "#c26b00");
    colour("dd-keyword", "#9b2393");
    colour("dd-kind", "#0f7f8c");
    colour("dd-definition", "#0b4fd6");
    colour("dd-punctuation", "#6e6e73");
    for (bool error : { true, false }) {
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
        text_, [this] { return static_cast<const dd::host::Document*>(doc_.get()); },
        [this] { return applying_; });
    buffer_->signal_changed().connect([this] {
        restyle();
        if (applying_) {
            return;
        }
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
            canvas_.canvas().set_selection({ { renamed }, { } });
            canvas_.redraw();
            inspect();
        }
    };
    steps_.edit = [this](dd::editor::StepEdit edit, std::optional<std::size_t> row,
                      const std::string& text) -> std::optional<std::string> {
        std::string before = doc_->text();
        std::optional<std::size_t> selected;
        auto result = doc_->edit_steps(edit, row, text, &selected);
        if (!result) {
            return result.error().message;
        }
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
        return doc_ ? doc_->problems(fields) : std::vector<dd::editor::FieldProblem> { };
    };
    inspector_.check_relationship = [this](const dd::host::RelationshipFields& fields) {
        return doc_ ? doc_->problems(fields) : std::vector<dd::editor::FieldProblem> { };
    };
    style_panel_.committed = [this](const dd::host::DocumentFields& fields) {
        std::string before = doc_->text();
        auto op = dd::host::document_operation(doc_->session().model(), doc_->view(), fields);
        if (!op) {
            return apply(op.error(), before);
        }
        if (*op) {
            apply(doc_->apply(**op), before);
        }
    };
    inspector_.committed_relationship = [this](const dd::host::RelationshipFields& fields) {
        std::string before = doc_->text(), renamed;
        apply(doc_->update(fields, &renamed), before);
        // A new name is a new id: keep the line selected under it.
        if (renamed != fields.id) {
            canvas_.canvas().set_selection({ { }, { renamed } });
            canvas_.redraw();
            inspect();
        }
    };
    // Text | canvas | panel with a movable divider between each two, as the macOS app's split view:
    // the text starts at 440 and the panel at 280, neither shrinks below what its contents need,
    // and the canvas takes whatever the window gains or loses.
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
        if (width <= 0) {
            return;
        }
        canvas_side->set_position(std::clamp(
            width - kDividerWidth - 280, 0, canvas_side->property_max_position().get_value()));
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
    set_automation_id(*canvas_scroll, ids::kCanvas); // what is in sight of it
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
        if (!span) {
            return;
        }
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
    c.resized = [this, run](const std::string& id, const dd::Box& box) {
        run([&] { return doc_->resize(id, box); });
    };
    c.fitted = [this, run](const std::string& id) { run([&] { return doc_->fit({ id }); }); };
    c.rotated = [this, run](const std::string& id, double degrees) {
        run([&] { return doc_->rotate(id, degrees); });
    };
    c.rerouted = [this, run](const std::string& id, const std::vector<dd::Point>& points) {
        run([&] { return doc_->reroute(id, points); });
    };
    c.connected = [this, run](const std::string& a, const std::string& b) {
        run([&] { return doc_->connect(a, b); });
    };
    c.reconnected = [this](const std::string& id, dd::editor::End end, const std::string& element) {
        std::string after, before = doc_->text();
        apply(doc_->reconnect(id, end, element, &after), before);
        // The line stays selected under its new id (a derived id follows its endpoints).
        if (!after.empty()) {
            canvas_.canvas().set_selection({ { }, { after } });
            canvas_.redraw();
            inspect();
        }
    };
    c.reparented = [this](const std::string& id, const std::string& parent, const dd::Box& box,
                       bool freeform) {
        std::string after, before = doc_->text();
        apply(doc_->reparent(id, parent, box, freeform, &after), before);
        // The element stays selected under its new id (`edge.web` for `shop.web` moved into
        // `edge`).
        if (!after.empty()) {
            canvas_.canvas().set_selection({ { after }, { } });
            canvas_.redraw();
            inspect();
        }
    };
    c.joined = [this](const std::string& dropped, const std::string& onto) {
        std::string kept = onto, before = doc_->text();
        auto joined = doc_->join_interfaces(dropped, onto);
        const bool ok = joined && *joined;
        apply(joined, before);
        // The interface it joined stays, selected.
        if (!ok) {
            return;
        }
        canvas_.canvas().set_selection({ { kept }, { } });
        canvas_.redraw();
        inspect();
    };
    c.renamed = [this, run](const std::string& id, const std::string& name) {
        run([&] { return doc_->rename(id, name); });
    };
    c.relabelled = [this, run](const std::string& id, const std::optional<std::string>& label) {
        run([&] { return doc_->relabel(id, label); });
    };
    c.deleted
        = [this, run](const dd::editor::Selection& s) { run([&] { return doc_->remove(s); }); };
    // Sequence views: a step picked on the canvas is the steps panel's row, and an edit made there
    // keeps the step it made selected in both.
    c.step_selected = [this](std::optional<std::size_t> row) { steps_.select(row); };
    c.stepped = [this](const dd::editor::StepGesture& gesture) {
        std::string before = doc_->text();
        std::optional<std::size_t> selected;
        auto result = doc_->edit_steps_on_canvas(gesture, &selected);
        apply(result, before);
        if (!result || !*result) {
            return;
        }
        steps_.select(selected);
        canvas_.canvas().set_selected_step(selected);
        canvas_.redraw();
    };
}

// ── Panels ──

void DocumentWindow::show_text_pane(bool shown)
{
    if (shown == text_scroll_->get_visible()) {
        return;
    }
    if (!shown) {
        give_focus_to_canvas(*text_scroll_);
    }
    // A paned hides its divider with a hidden child, and keeps the text's width for its return.
    text_scroll_->set_visible(shown);
    text_pane_action_->change_state(shown);
}

void DocumentWindow::show_properties_panel(bool shown)
{
    if (shown == inspector_scroll_.get_visible()) {
        return;
    }
    if (!shown) {
        give_focus_to_canvas(inspector_scroll_);
        if (inspector_scroll_.get_width() > 0) {
            panel_width_ = inspector_scroll_.get_width();
        }
    }
    inspector_scroll_.set_visible(shown);
    properties_action_->change_state(shown);
    // The paned's position is the canvas's width, which the window may have changed meanwhile: give
    // the panel back the width it had.
    if (shown && canvas_side_->get_width() > 0) {
        canvas_side_->set_position(
            std::max(0, canvas_side_->get_width() - kDividerWidth - panel_width_));
    }
}

void DocumentWindow::give_focus_to_canvas(Gtk::Widget& leaving)
{
    auto focus_in_leaving = [this, &leaving] {
        const Gtk::Widget* focus = get_focus();
        return focus && (focus == &leaving || focus->is_ancestor(leaving));
    };
    auto move = [this, &leaving, focus_in_leaving] {
        if (leaving.get_visible()) {
            return; // shown again meanwhile
        }
        if (!get_focus() || focus_in_leaving()) {
            canvas_.focus();
        }
    };
    if (focus_in_leaving()) {
        canvas_.focus();
    }
    // The menu gives the focus back when it closes, which may be after its action ran: look again
    // then. `leaving` is one of the window's own panes, so it lives as long as the window.
    Glib::signal_idle().connect_once([move, alive = std::weak_ptr<bool>(alive_)] {
        if (alive.lock()) {
            move();
        }
    });
}

} // namespace dd::gtk
