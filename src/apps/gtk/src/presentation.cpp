// A separate modal window keeps the editor, its scrollers and shortcuts out of the presentation.
#include "window.hpp"

#include "host/presentation.hpp"
#include "painter.hpp"

namespace dd::gtk {

void DocumentWindow::present_diagram()
{
    if (presentation_ && presentation_->get_visible()) {
        return;
    }
    if (timer_.connected()) {
        sync_from_text();
    }
    if (doc_->views().empty()) {
        return flash("There is no view to present", true);
    }
    presentation_ = std::make_unique<Gtk::Window>();
    auto& window = *presentation_;
    window.set_title("Presentation Mode");
    window.set_transient_for(*this);
    window.set_modal(true);
    window.set_hide_on_close(true);
    window.set_default_size(900, 600);

    auto show = std::make_shared<host::Presentation>(*doc_);
    auto column = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL);
    auto area = Gtk::make_managed<Gtk::DrawingArea>();
    area->set_vexpand(true);
    area->set_draw_func([this, show](const Cairo::RefPtr<Cairo::Context>& cr, int w, int h) {
        const auto& page = show->page(canvas_.canvas());
        if (!page) {
            return;
        }
        if (auto fit = host::fit_page(page->width, page->height, w, h)) {
            cr->save();
            cr->translate(fit->x, fit->y);
            cr->scale(fit->scale, fit->scale);
            paint(cr->cobj(), *page);
            cr->restore();
        }
    });
    column->append(*area);
    auto bar = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 12);
    bar->set_halign(Gtk::Align::CENTER);
    bar->set_margin(10);
    auto previous = Gtk::make_managed<Gtk::Button>("Previous");
    auto name = Gtk::make_managed<Gtk::Label>();
    name->set_ellipsize(Pango::EllipsizeMode::MIDDLE);
    name->set_max_width_chars(40);
    auto next = Gtk::make_managed<Gtk::Button>("Next");
    auto exit = Gtk::make_managed<Gtk::Button>("Exit");
    bar->append(*previous);
    bar->append(*name);
    bar->append(*next);
    bar->append(*exit);
    column->append(*bar);
    window.set_child(*column);

    auto update = [this, area, name, previous, next, show] {
        name->set_text(show->page(canvas_.canvas()) ? show->caption() : "Cannot draw this view");
        previous->set_sensitive(doc_->views().size() > 1);
        next->set_sensitive(doc_->views().size() > 1);
        area->queue_draw();
    };
    auto step = [this, update, show](bool forward) {
        if (show->step(*doc_, forward)) {
            update();
        }
    };
    previous->signal_clicked().connect([step] { step(false); });
    next->signal_clicked().connect([step] { step(true); });
    window.signal_hide().connect([this, show] {
        if (show->finish(*doc_)) {
            refresh();
        }
    });
    window.property_fullscreened().signal_changed().connect([this] {
        if (!presentation_->is_fullscreen()) {
            presentation_->hide();
        }
    });
    exit->signal_clicked().connect([this] { presentation_->hide(); });
    auto keys = Gtk::EventControllerKey::create();
    keys->set_propagation_phase(Gtk::PropagationPhase::CAPTURE);
    keys->signal_key_pressed().connect(
        [this, step](guint key, guint, Gdk::ModifierType state) {
            using M = Gdk::ModifierType;
            if ((state & (M::CONTROL_MASK | M::ALT_MASK | M::META_MASK | M::SUPER_MASK)) != M { }) {
                return false;
            }
            switch (key) {
            case GDK_KEY_Escape:
                presentation_->hide();
                return true;
            case GDK_KEY_Right:
            case GDK_KEY_Page_Down:
            case GDK_KEY_space:
                step(true);
                return true;
            case GDK_KEY_Left:
            case GDK_KEY_Page_Up:
                step(false);
                return true;
            default:
                return false;
            }
        },
        false);
    window.add_controller(keys);
    update();
    window.fullscreen();
    window.present();
    exit->grab_focus();
}

} // namespace dd::gtk
