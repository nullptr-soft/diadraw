#pragma once

// Gives a widget its automation id (host/automation_ids.hpp), the id the end-to-end tests find it
// by through AT-SPI.

#include <gtk/gtk.h>
#include <gtkmm/widget.h>

#include <string>
#include <string_view>

namespace dd::gtk {

/// Names the widget `id` (as GTK Inspector shows it) and makes `id` its buildable id, which GTK
/// 4.22 and later show to AT-SPI as the widget's accessible id; older GTK shows no accessible id
/// at all, so the end-to-end runs use an image with GTK 4.22 (src/apps/e2e/gtk/Dockerfile).
/// GtkBuilder is the only caller of gtk_buildable_set_buildable_id, so this calls the widget's
/// own set_id, which the public GtkBuildableIface declares for that purpose.
inline void set_automation_id(Gtk::Widget& widget, std::string_view id)
{
    const std::string text(id);
    widget.set_name(text);
    auto* buildable = GTK_BUILDABLE(widget.gobj());
    if (const auto* iface = GTK_BUILDABLE_GET_IFACE(buildable); iface->set_id) {
        iface->set_id(buildable, text.c_str());
    }
}

} // namespace dd::gtk
