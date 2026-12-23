#include "corner_icon.hpp"

#include "diadraw/base/json.hpp"
#include "diadraw/base/text.hpp"

namespace dd {

std::string corner_icon(const ShapeArt& art, Point at)
{
    if (!art.body || art.body->empty() || !art.view_box) {
        return { };
    }
    return "<svg x=\"" + coordinate_string(at.x) + "\" y=\"" + coordinate_string(at.y)
        + "\" width=\"" + coordinate_string(kCornerIconSize) + "\" height=\""
        + coordinate_string(kCornerIconSize) + "\" viewBox=\"" + escape_xml(*art.view_box)
        + "\" preserveAspectRatio=\"xMidYMid meet\">" + *art.body + "</svg>";
}

} // namespace dd
