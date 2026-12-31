#pragma once

// What the draw.io readers of the cloud vendors' palettes (drawio_gcp, drawio_aws) share: the
// vertex they read a page from, and the text helpers they read labels and write them with.

#include <cstddef>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "diadraw/base/text.hpp"
#include "diadraw/io/builder.hpp"
#include "diadraw/library/builtin.hpp"
#include "diadraw/model/model.hpp"
#include "drawio_style.hpp"

namespace dd::io::drawio_cloud {

using drawio::Values;

/// One vertex of a page, as the readers need it. The views stay valid while the page is read.
struct Vertex {
    std::string_view id;
    std::string_view parent; // its draw.io parent's id (a layer for a top-level cell)
    const std::vector<std::string>* names = nullptr;
    const Values* style = nullptr;
    std::string_view label; // as plain text, its lines split at '\n'
    /// Its box, in its parent's coordinates, when it has one that is not relative to its parent.
    bool box = false;
    double x = 0, y = 0, width = 0, height = 0;
};

/// `text` as a key to compare names by: its ASCII letters and digits, lower-cased, with `&` as
/// `and` ("AI & Machine Learning" is "AI and Machine Learning").
inline std::string squeezed(std::string_view text)
{
    std::string out;
    out.reserve(text.size());
    for (char c : text) {
        if (c == '&') {
            out += "and";
        } else if ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) {
            out.push_back(ascii_lower(c));
        }
    }
    return out;
}

/// A label's lines, trimmed, without the empty ones.
inline std::vector<std::string_view> lines_of(std::string_view label)
{
    std::vector<std::string_view> out;
    for (std::size_t start = 0; start <= label.size();) {
        std::size_t end = label.find('\n', start);
        if (end == std::string_view::npos) {
            end = label.size();
        }
        if (std::string_view line = trim(label.substr(start, end - start)); !line.empty()) {
            out.push_back(line);
        }
        start = end + 1;
    }
    return out;
}

/// The lines as one text, with `between` between them. Empty lines at the start add nothing.
inline std::string joined(std::span<const std::string_view> lines, std::string_view between)
{
    std::string out;
    for (std::string_view line : lines) {
        if (!out.empty()) {
            out += between;
        }
        out += line;
    }
    return out;
}

/// Text for an HTML label: draw.io reads a label with `html=1` as markup. The exporter's writer
/// escapes the attribute (quotes included) around it.
inline std::string html_text(std::string_view text)
{
    std::string out;
    for (char c : text) {
        if (c == '&') {
            out += "&amp;";
        } else if (c == '<') {
            out += "&lt;";
        } else if (c == '>') {
            out += "&gt;";
        } else if (c == '\n') {
            out += "<br>";
        } else {
            out.push_back(c);
        }
    }
    return out;
}

/// Whether a kind of a built-in library (`gcp`, `aws`) draws its label under the name
/// (kindLabel).
inline bool draws_kind_label(std::string_view library, std::string_view kind)
{
    const auto named = library::builtin_kind_name(library, kind);
    return named && named->kind_label;
}

/// The id an imported item of a kind that draws its label takes, beside the one its name gives:
/// a name that is its own id stands for no name written, which draws the kind's label alone, so
/// such an item ("Payers") takes the kind's id (`lambda = aws:lambda "Payers"`).
inline void keep_name_shown(ElementInit& init, std::string_view kind)
{
    if (!init.name.empty() && to_identifier(init.name) == init.name) {
        init.local = std::string(kind);
    }
}

/// The name an item's cell is written with: none for a name not written (the id's last part, the
/// DSL's default) of a kind that draws its label, which draws the label alone: the cell then
/// says no name, and reads back unnamed.
inline const std::string& written_name(const Element& e, bool draws_label)
{
    static const std::string none;
    return draws_label && e.name == last_name(e.id) ? none : e.name;
}

} // namespace dd::io::drawio_cloud
