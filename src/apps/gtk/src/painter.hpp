// Paints a core display list with Cairo, text with Pango (the bundled Inter, else the system's
// fonts).

#pragma once

#include <cairo.h>

#include "diadraw/render/display_list.hpp"

namespace dd::gtk {

/// Makes the bundled Inter (assets/fonts/Inter.ttc), which layout measures text in, available to
/// Pango, so the canvas draws text as wide as it was measured. Call it once, before any text is
/// drawn. Without the file, text is drawn in the system's fonts.
void load_bundled_font();

/// Draws `list` into `cr`, whose user space is y-down with the list's page at the origin.
void paint(cairo_t* cr, const dd::draw::DisplayList& list);

} // namespace dd::gtk
