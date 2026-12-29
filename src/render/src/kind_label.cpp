// A kind's label drawn as a second line under its elements' names (see kind_label.hpp).

#include "kind_label.hpp"

#include <string>
#include <utility>

#include "diadraw/base/text.hpp"

namespace dd {

bool add_kind_label(Element& element, const KindArt* kind, bool line)
{
    if (!kind || !kind->kind_label || kind->label.empty()) {
        return false;
    }
    // An item with a look of its own (only a document drawn with the drawio theme has one) is drawn
    // as draw.io drew it: its label already says what it is. One the importer read as the kind,
    // its look dropped (a cloud icon), is drawn as the kind is.
    if (element.style) {
        return true;
    }
    // A name that is not written (empty, or the last part of the id, the DSL's default) is the
    // label, unless the kind hides its name; a name that is the label draws it once.
    if (element.name.empty() || element.name == last_name(element.id)) {
        if (!kind->hide_name) {
            element.name = kind->label;
        }
        return true;
    }
    if (!line || element.name == kind->label) {
        return true;
    }
    std::string type = kind->label;
    if (!element.classifiers.empty()) {
        type += ": " + join(element.classifiers, ", ");
    }
    element.classifiers.assign(1, std::move(type));
    return true;
}

} // namespace dd
