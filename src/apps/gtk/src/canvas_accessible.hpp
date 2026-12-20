// The canvas's elements, lines and handles as accessible objects: children of the drawing area
// that AT-SPI shows with a role, a name, a state and bounds, so that a screen reader can read the
// diagram and the end-to-end tests (src/apps/e2e) find where to press. The list comes from the
// shared canvas (dd::canvas::Canvas::accessible_items); this only wraps each item in a GObject
// that implements GtkAccessible (GTK 4.10 or later), and on GTK 4.22 or later gives it its
// automation id (host/automation_ids.hpp), as GTK gives a widget its buildable id.

#pragma once

#include <gtk/gtk.h>

#include <vector>

#include "diadraw/canvas/canvas.hpp"

namespace dd::gtk {

/// A new drawing area (floating, as gtk_drawing_area_new) whose accessible children are the
/// canvas items set with `set_canvas_items`; it shows itself as a tree of them.
[[nodiscard]] GtkWidget* canvas_area_new();

/// Makes `items` the accessible children of `area` (made by canvas_area_new), in order. An item
/// whose automation id was there before keeps its accessible object, with its bounds, name and
/// state brought up to date; GTK hears only of the names, states and order that changed (bounds
/// it asks for when it needs them).
void set_canvas_items(GtkWidget* area, const std::vector<dd::canvas::AccessibleItem>& items);

}  // namespace dd::gtk
