// What the renderer draws for the C4 model (see c4.hpp and
// docs/decisions/the-c4-librarys-kinds.md).

#include "c4.hpp"

#include <array>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "diadraw/base/json.hpp"
#include "diadraw/base/text.hpp"
#include "diadraw/io/drawio.hpp"

namespace dd {

namespace {

    /// C4's built-in kinds, each with the type C4 writes for it.
    constexpr std::array<std::pair<std::string_view, std::string_view>, 6> kBuiltinTypes { {
        { "person", "Person" },
        { "system", "Software System" },
        { "container", "Container" },
        { "component", "Component" },
        { "database", "Database" },
        { "queue", "Queue" },
    } };

    /// The library C4's own kinds come from, as KindArt::notation names them (`c4:node`).
    constexpr std::string_view kC4Library = "c4:";

    /// Whether `art` is one of the c4 library's kinds.
    bool is_c4_library(const KindArt* art) { return art && art->notation.starts_with(kC4Library); }

    /// A kind's label as C4 writes a type: each word capitalised (`Deployment node` is `Deployment
    /// Node`).
    std::string type_case(std::string_view label)
    {
        std::string out(label);
        bool start = true;
        for (char& c : out) {
            if (start && c >= 'a' && c <= 'z') {
                c = static_cast<char>(c - 'a' + 'A');
            }
            start = c == ' ';
        }
        return out;
    }

} // namespace

std::optional<std::string> c4_type(std::string_view kind, const KindArt* art)
{
    auto builtin = [](std::string_view k) -> std::optional<std::string> {
        for (const auto& [name, type] : kBuiltinTypes) {
            if (name == k) {
                return std::string(type);
            }
        }
        return std::nullopt;
    };
    if (is_c4_library(art)) {
        // Built on one of C4's kinds, it is one: a browser app is a container.
        if (art->base) {
            if (auto type = builtin(*art->base)) {
                return type;
            }
        }
        if (!art->label.empty()) {
            return type_case(art->label);
        }
        return type_case(std::string_view(art->notation).substr(kC4Library.size()));
    }
    return builtin(kind);
}

void add_c4_type(Element& element, const KindArt* kind)
{
    std::optional<std::string> type = c4_type(element.kind, kind);
    // An imported item is drawn as it was drawn where it came from, unless the draw.io import read
    // it from the C4 palette into a clean name and classifiers: then its type is drawn as for any
    // C4 item. A cell read from C4 data without the palette's style is a built-in kind drawn as it
    // was, so the type its template showed is not drawn for it.
    if (!type) {
        return;
    }
    if (keeps_inline_look(element.properties)
        && !io::from_c4_palette(element.properties, is_c4_library(kind))) {
        return;
    }
    if (!element.classifiers.empty()) {
        *type += ": ";
        for (std::size_t i = 0; i < element.classifiers.size(); ++i) {
            if (i > 0) {
                *type += ", ";
            }
            *type += element.classifiers[i];
        }
    }
    element.classifiers.assign(1, std::move(*type));
}

std::string c4_extras(
    const Element& element, std::string_view notation, const Box& b, const Theme& t)
{
    if (notation != "c4:node") {
        return { };
    }
    const Fact* instances = find_fact(element.facts, "instances");
    if (!instances || instances->values.empty() || instances->values.back().empty()) {
        return { };
    }
    const std::string& count = instances->values.back();
    // `3` is drawn `x3`; a count written with its own `x` keeps it.
    const std::string drawn = count.front() == 'x' || count.front() == 'X' ? count : "x" + count;
    // In the bottom right corner, which a boundary's name and a box's label leave free.
    return "<text class=\"dd-c4-instances\" x=\"" + coordinate_string(b.x + b.width - 6) + "\" y=\""
        + coordinate_string(b.y + b.height - 6) + "\" text-anchor=\"end\" font-family=\""
        + t.font_family + "\" font-size=\"" + coordinate_string(t.small_font_size) + "\" fill=\""
        + t.base.text + "\">" + escape_xml(drawn) + "</text>";
}

} // namespace dd
