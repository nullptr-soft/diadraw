// A kind's label drawn as a second line under its elements' names (see kind_label.hpp).

#include "kind_label.hpp"

#include <string>
#include <utility>

#include "diadraw/base/text.hpp"

namespace dd {

bool add_kind_label(Element& element, const KindArt* kind)
{
    if (!kind || !kind->kind_label || kind->label.empty()) {
        return false;
    }
    // An imported item that keeps the look it had where it came from is drawn as it was drawn
    // there: its label already says what it is. One the importer read as the kind, its look dropped
    // (a cloud icon), is drawn as the kind is.
    if (keeps_inline_look(element.properties)
        && (element.properties.find("drawio.style") || element.properties.find("drawio.label"))) {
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
    if (element.name == kind->label) {
        return true;
    }
    std::string line = kind->label;
    if (!element.classifiers.empty()) {
        line += ": " + join(element.classifiers, ", ");
    }
    element.classifiers.assign(1, std::move(line));
    return true;
}

} // namespace dd
