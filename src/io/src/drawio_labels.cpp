// The labels of the draw.io import: HTML labels as text and their fontStyle runs.
// Port of the label code of packages/import/src/drawio.ts.

#include "diadraw/io/drawio.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "diadraw/base/text.hpp"
#include "diadraw/io/builder.hpp"

#include "drawio_labels.hpp"

namespace dd::io {

// ── Labels ────────────────────────────────────────────────────────────────────────────────────

namespace {

    /// Whether an element's name (in any case) is one of the blocks a label's lines break at: div,
    /// p, li, tr, h1 to h6. strip_tags and styled_lines both ask it, so they break lines alike.
    bool is_block_name(std::string_view name)
    {
        if (name.size() == 2 && ascii_lower(name[0]) == 'h' && name[1] >= '1' && name[1] <= '6') {
            return true;
        }
        static constexpr std::array<std::string_view, 4> kBlocks { "div", "p", "li", "tr" };
        return std::ranges::any_of(
            kBlocks, [&](std::string_view block) { return ascii_iequals(name, block); });
    }

    /// Whether the inside of a tag (between '<' and '>') is a line break as the regexes
    /// `<br(\s[^>]*)?\/?>` and `<\/(div|p|li|h[1-6]|tr)>` read it, ignoring case. A <br> may carry
    /// attributes (draw.io writes `<br style="font-size: 16px;">`).
    bool is_line_break_tag(std::string_view inside)
    {
        if (starts_with_ascii_icase(inside, "br")) {
            std::string_view rest = inside.substr(2);
            return rest.empty() || rest == "/" || is_ascii_space(rest.front());
        }
        return !inside.empty() && inside.front() == '/' && is_block_name(inside.substr(1));
    }

    /// Whether the inside of a tag (between '<' and '>') opens a block (div, p, li, tr, h1 to h6),
    /// ignoring case. A block starts on a line of its own: text before it on its line ends that
    /// line.
    bool is_block_open_tag(std::string_view inside)
    {
        std::size_t n = 0;
        while (n < inside.size() && is_ascii_word(inside[n])) {
            ++n;
        }
        if (n < inside.size() && !is_ascii_space(inside[n]) && inside[n] != '/') {
            return false;
        }
        return is_block_name(inside.substr(0, n));
    }

    /// Whether a run of label text shows anything: a character other than an ASCII blank.
    bool shows_text(std::string_view text)
    {
        return text.find_first_not_of(" \t\r\n") != std::string_view::npos;
    }

    /// `html` with its <br>s and closing block tags as line breaks and every other tag removed: the
    /// regex replacements `<br(\s[^>]*)?\/?>` and `<\/(div|p|li|h[1-6]|tr)>` with "\n", then
    /// `<[^>]*>` with "", ignoring case. A block opened after text on the same line
    /// (`text<div>more</div>`) starts a new line too, as a browser draws it. Scanned by hand in
    /// linear time and constant stack, because std::regex recurses once per character of a match
    /// and overflows on a tag that holds an image of a few hundred KB.
    std::string strip_tags(std::string_view html)
    {
        // First the line breaks: a tag of either kind holds no '<' or '>' but its own, so it is the
        // text from a '<' to the next '>' with no '<' between them.
        std::string breaks;
        breaks.reserve(html.size());
        bool line_has_text = false; // whether the line so far shows text (tags aside)
        for (std::size_t i = 0; i < html.size();) {
            std::size_t open = html.find('<', i);
            if (open == std::string_view::npos) {
                open = html.size();
            }
            const std::string_view text = html.substr(i, open - i);
            breaks.append(text);
            const std::size_t nl = text.rfind('\n');
            if (nl != std::string_view::npos) {
                line_has_text = false;
            }
            line_has_text = line_has_text
                || shows_text(nl == std::string_view::npos ? text : text.substr(nl + 1));
            if (open == html.size()) {
                break;
            }
            std::size_t end = html.find_first_of("<>", open + 1);
            if (end == std::string_view::npos || html[end] != '>') {
                breaks.push_back('<');
                line_has_text = true;
                i = open + 1;
                continue;
            }
            const std::string_view inside = html.substr(open + 1, end - open - 1);
            if (is_line_break_tag(inside)) {
                breaks.push_back('\n');
                line_has_text = false;
            } else {
                if (line_has_text && is_block_open_tag(inside)) {
                    breaks.push_back('\n');
                    line_has_text = false;
                }
                breaks.append(html, open, end - open + 1); // removed with the other tags below
            }
            i = end + 1;
        }
        // Then every other tag: from a '<' to the next '>'. With no '>' left, no later '<' closes.
        std::string out;
        out.reserve(breaks.size());
        for (std::size_t i = 0; i < breaks.size();) {
            std::size_t open = breaks.find('<', i);
            std::size_t close
                = open == std::string::npos ? std::string::npos : breaks.find('>', open + 1);
            if (close == std::string::npos) {
                out.append(breaks, i, std::string::npos);
                break;
            }
            out.append(breaks, i, open - i);
            i = close + 1;
        }
        return out;
    }

    /// One line of a label: runs of spaces, tabs and no-break spaces become one space; then
    /// trimmed.
    std::string collapse_line(std::string_view line)
    {
        std::string collapsed;
        bool run = false;
        for (std::size_t i = 0; i < line.size();) {
            std::size_t at = i;
            std::uint32_t cp = next_code_point(line, i);
            if (cp == ' ' || cp == '\t' || cp == 0xA0) {
                if (!run) {
                    collapsed.push_back(' ');
                }
                run = true;
            } else {
                collapsed.append(line, at, i - at);
                run = false;
            }
        }
        return std::string(js_trim(collapsed));
    }

} // namespace

std::string html_to_text(std::string_view html)
{
    std::string s = decode_entities(strip_tags(html));
    std::string joined;
    std::size_t start = 0;
    while (true) {
        auto nl = s.find('\n', start);
        std::string_view line = std::string_view(s).substr(
            start, nl == std::string::npos ? std::string::npos : nl - start);
        joined += collapse_line(line);
        if (nl == std::string::npos) {
            break;
        }
        joined.push_back('\n');
        start = nl + 1;
    }
    // .replace(/\n{3,}/g, '\n\n')
    std::string out;
    for (std::size_t i = 0; i < joined.size();) {
        if (joined[i] == '\n') {
            std::size_t j = i;
            while (j < joined.size() && joined[j] == '\n') {
                ++j;
            }
            out.append(j - i >= 3 ? 2 : j - i, '\n');
            i = j;
        } else {
            out.push_back(joined[i++]);
        }
    }
    return std::string(js_trim(out));
}

namespace drawio_labels {

    int font_bit(std::string_view name)
    {
        if (name == "b" || name == "strong") {
            return 0;
        }
        if (name == "i" || name == "em") {
            return 1;
        }
        if (name == "u") {
            return 2;
        }
        if (name == "s" || name == "strike" || name == "del") {
            return 3;
        }
        return -1;
    }

    bool contains_icase(std::string_view text, std::string_view part)
    {
        for (std::size_t i = 0; i + part.size() <= text.size(); ++i) {
            if (starts_with_ascii_icase(text.substr(i), part)) {
                return true;
            }
        }
        return false;
    }

} // namespace drawio_labels

namespace {

    /// What an element's inline CSS (`style="…"`) does to the fontStyle bits: the bits it sets and
    /// the bits it clears. font-weight bold, bolder or 600 and up sets bold and normal, lighter or
    /// below 600 clears it; font-style italic or oblique sets italic and normal clears it;
    /// text-decoration sets underline and strike-through by its lines.
    std::pair<int, int> css_font_bits(std::string_view tag)
    {
        int set = 0, clear = 0;
        std::size_t at = std::string_view::npos;
        for (std::size_t i = 0; i + 6 <= tag.size(); ++i) {
            if ((i == 0 || is_ascii_space(tag[i - 1]))
                && starts_with_ascii_icase(tag.substr(i), "style")) {
                std::size_t j = i + 5;
                while (j < tag.size() && is_ascii_space(tag[j])) {
                    ++j;
                }
                if (j < tag.size() && tag[j] == '=') {
                    at = j + 1;
                    break;
                }
            }
        }
        if (at == std::string_view::npos) {
            return { 0, 0 };
        }
        while (at < tag.size() && is_ascii_space(tag[at])) {
            ++at;
        }
        if (at >= tag.size()) {
            return { 0, 0 };
        }
        std::string_view css;
        if (tag[at] == '"' || tag[at] == '\'') {
            const std::size_t end = tag.find(tag[at], at + 1);
            css = tag.substr(
                at + 1, end == std::string_view::npos ? std::string_view::npos : end - at - 1);
        } else {
            std::size_t end = at;
            while (end < tag.size() && !is_ascii_space(tag[end])) {
                ++end;
            }
            css = tag.substr(at, end - at);
        }
        auto trim = [](std::string_view v) {
            while (!v.empty() && is_ascii_space(v.front())) {
                v.remove_prefix(1);
            }
            while (!v.empty() && is_ascii_space(v.back())) {
                v.remove_suffix(1);
            }
            return v;
        };
        while (!css.empty()) {
            const std::size_t semi = css.find(';');
            const std::string_view decl = css.substr(0, semi);
            css = semi == std::string_view::npos ? std::string_view { } : css.substr(semi + 1);
            const std::size_t colon = decl.find(':');
            if (colon == std::string_view::npos) {
                continue;
            }
            const std::string_view key = trim(decl.substr(0, colon)),
                                   value = trim(decl.substr(colon + 1));
            if (ascii_iequals(key, "font-weight")) {
                const double weight = !value.empty() && value.front() >= '0' && value.front() <= '9'
                    ? js_to_number(std::string(value))
                    : 0;
                if (ascii_iequals(value, "bold") || ascii_iequals(value, "bolder")
                    || weight >= 600) {
                    set |= 1;
                    clear &= ~1;
                } else if (ascii_iequals(value, "normal") || ascii_iequals(value, "lighter")
                    || weight > 0) {
                    clear |= 1;
                    set &= ~1;
                }
            } else if (ascii_iequals(key, "font-style")) {
                if (ascii_iequals(value, "italic")
                    || drawio_labels::contains_icase(value, "oblique")) {
                    set |= 2;
                    clear &= ~2;
                } else if (ascii_iequals(value, "normal")) {
                    clear |= 2;
                    set &= ~2;
                }
            } else if (ascii_iequals(key, "text-decoration")
                || ascii_iequals(key, "text-decoration-line")) {
                // An inner element cannot take an outer one's lines away (CSS draws them through
                // it), so `none` clears only the element's own (a <u>'s); see styled_lines.
                if (drawio_labels::contains_icase(value, "none")) {
                    clear |= 12;
                }
                if (drawio_labels::contains_icase(value, "underline")) {
                    set |= 4;
                }
                if (drawio_labels::contains_icase(value, "line-through")) {
                    set |= 8;
                }
            }
        }
        return { set, clear };
    }

    /// Whether an HTML element never has a closing tag.
    bool is_void_element(std::string_view name)
    {
        static constexpr std::array<std::string_view, 12> kVoid { "br", "img", "hr", "input",
            "meta", "link", "wbr", "col", "area", "base", "source", "embed" };
        return std::ranges::find(kVoid, name) != kVoid.end();
    }

} // namespace

namespace drawio_labels {

    std::vector<StyledLine> styled_lines(std::string_view html, int base, std::string_view expected)
    {
        // Runs of text with the bits of the font elements open around them.
        struct Run {
            std::string text;
            int bits;
        };
        std::vector<std::vector<Run>> lines(1);
        // The elements open around the text, outermost first, with the bits each sets and clears
        // (its own, as <b> does, then its CSS, as `font-weight: normal` does) and the bits inside
        // it, so that the text's bits are the innermost's. Past kMaxOpen nested elements the
        // reading gives up.
        struct Open {
            std::string name;
            int set, clear, bits;
        };
        constexpr std::size_t kMaxOpen = 256;
        std::vector<Open> open;
        auto bits = [&] { return open.empty() ? base : open.back().bits; };
        // Closes the innermost element named `name` (none open: nothing); those inside it, which
        // the erase moves anyway, take their bits again from the ones now around them.
        auto close_innermost = [&](std::string_view name) {
            for (auto it = open.rbegin(); it != open.rend(); ++it) {
                if (it->name == name) {
                    for (auto at = open.erase(std::next(it).base()); at != open.end(); ++at) {
                        at->bits
                            = (((at == open.begin()) ? base : std::prev(at)->bits) & ~at->clear)
                            | at->set;
                    }
                    return;
                }
            }
        };
        std::string pending;
        bool unclosed = false;
        bool line_shows_text = false; // whether the line so far shows text, as strip_tags tracks it
        auto new_line = [&] {
            lines.emplace_back();
            line_shows_text = false;
        };
        auto flush = [&] {
            if (!pending.empty()) {
                lines.back().push_back({ decode_entities(pending), bits() });
                line_shows_text = line_shows_text || shows_text(lines.back().back().text);
            }
            pending.clear();
        };
        for (std::size_t i = 0; i < html.size();) {
            const char c = html[i];
            if (c == '\n') {
                flush();
                new_line();
                ++i;
                continue;
            }
            // Once a '<' has no '>' after it, none further on has one either: no rescanning.
            auto close = c == '<' && !unclosed ? html.find('>', i) : std::string_view::npos;
            if (c == '<' && close == std::string_view::npos) {
                unclosed = true;
            }
            if (close == std::string_view::npos) {
                pending.push_back(c);
                ++i;
                continue;
            }
            flush();
            std::string_view tag = html.substr(i + 1, close - i - 1);
            i = close + 1;
            const bool end = !tag.empty() && tag.front() == '/';
            std::size_t name_end = end ? 1 : 0;
            while (
                name_end < tag.size() && std::isalnum(static_cast<unsigned char>(tag[name_end]))) {
                ++name_end;
            }
            std::string name(tag.substr(end ? 1 : 0, name_end - (end ? 1 : 0)));
            for (auto& ch : name) {
                ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
            }
            if ((!end && name == "br") || (end && is_block_name(name))) {
                if (end) {
                    close_innermost(name); // a closed block lends its bits no further
                }
                new_line();
                continue;
            }
            // A block opened after text on its line starts a new one (as strip_tags reads it).
            if (!end && is_block_open_tag(tag) && line_shows_text) {
                new_line();
            }
            if (name.empty() || is_void_element(name)) {
                continue;
            }
            if (end) {
                close_innermost(name);
                continue;
            }
            if (tag.back() == '/') {
                continue;
            }
            if (open.size() >= kMaxOpen) {
                return { };
            }
            // The element's own bit first, then its inline CSS, which wins over it as in a browser.
            const int bit = font_bit(name);
            const auto [css_set, css_clear] = css_font_bits(tag.substr(name_end));
            const int set = ((bit >= 0 ? 1 << bit : 0) & ~css_clear) | css_set;
            // A decoration CSS draws through from outside stays: only weight and slant are undone.
            const int clear = css_clear & 3;
            const int inside = (bits() & ~clear) | set;
            open.push_back({ std::move(name), set, clear, inside });
        }
        flush();
        // Each line collapsed as collapse_line does it (kept in step with it by the check against
        // `expected` below): a run of blanks becomes one space in the bits of its first blank, then
        // the line is trimmed.
        std::vector<StyledLine> laid;
        for (const auto& runs : lines) {
            StyledLine line;
            bool blank_run = false;
            for (const auto& r : runs) {
                for (std::size_t i = 0; i < r.text.size();) {
                    const std::size_t at = i;
                    const std::uint32_t cp = next_code_point(r.text, i);
                    if (cp == ' ' || cp == '\t' || cp == 0xA0) {
                        if (!blank_run) {
                            line.push_back({ " ", r.bits });
                        }
                        blank_run = true;
                    } else {
                        line.push_back({ r.text.substr(at, i - at), r.bits });
                        blank_run = false;
                    }
                }
            }
            std::string text;
            std::vector<std::size_t> starts; // the byte each code point starts at
            for (const auto& ch : line) {
                starts.push_back(text.size());
                text += ch.text;
            }
            const std::string_view trimmed = js_trim(text);
            const auto first = static_cast<std::size_t>(trimmed.data() - text.data());
            const std::size_t last = first + trimmed.size();
            StyledLine kept;
            for (std::size_t k = 0; k < line.size(); ++k) {
                if (starts[k] >= first && starts[k] < last) {
                    kept.push_back(std::move(line[k]));
                }
            }
            if (kept.empty() && (laid.empty() || laid.back().empty())) {
                continue;
            }
            laid.push_back(std::move(kept));
        }
        while (!laid.empty() && laid.back().empty()) {
            laid.pop_back();
        }
        std::string joined;
        for (std::size_t k = 0; k < laid.size(); ++k) {
            if (k > 0) {
                joined.push_back('\n');
            }
            for (const auto& ch : laid[k]) {
                joined += ch.text;
            }
        }
        // Anything this reading takes differently from html_to_text leaves the label to its
        // fontStyle.
        if (joined != expected) {
            return { };
        }
        return laid;
    }

    int line_bits(const StyledLine& line, int base)
    {
        int b = 15;
        bool visible = false;
        for (const auto& ch : line) {
            if (ch.text != " ") {
                b &= ch.bits;
                visible = true;
            }
        }
        return visible ? b : base;
    }

    bool mixed_within_lines(const std::vector<StyledLine>& lines)
    {
        for (const auto& line : lines) {
            std::optional<int> seen;
            for (const auto& ch : line) {
                if (ch.text == " ") {
                    continue;
                }
                if (seen && *seen != ch.bits) {
                    return true;
                }
                seen = ch.bits;
            }
        }
        return false;
    }

    std::vector<FontRun> font_runs(const std::vector<StyledLine>& lines, int base)
    {
        std::vector<FontRun> out;
        auto add = [&](int bits) {
            if (!out.empty() && out.back().bits == bits) {
                ++out.back().count;
            } else {
                out.push_back({ 1, bits });
            }
        };
        for (std::size_t k = 0; k < lines.size(); ++k) {
            if (k > 0) {
                add(out.empty() ? base : out.back().bits);
            }
            for (const auto& ch : lines[k]) {
                add(ch.bits);
            }
        }
        return out;
    }

    std::string styled_html(std::string_view text, std::span<const int> bits)
    {
        static constexpr std::array<std::string_view, 4> kTags { "b", "i", "u", "s" };
        std::string out;
        std::size_t point = 0;
        for (std::size_t at = 0; at < text.size() && point < bits.size();) {
            if (text[at] == '\n') {
                out += "<br>";
                ++at;
                ++point;
                continue;
            }
            // The run of this line in one style.
            const std::size_t start = at;
            const int style = bits[point];
            while (at < text.size() && text[at] != '\n' && point < bits.size()
                && bits[point] == style) {
                next_code_point(text, at);
                ++point;
            }
            std::string close;
            for (std::size_t bit = 0; bit < kTags.size(); ++bit) {
                if ((style >> bit & 1) != 0) {
                    out.append("<").append(kTags[bit]).append(">");
                    close.insert(0, "</" + std::string(kTags[bit]) + ">");
                }
            }
            out += escape_xml(text.substr(start, at - start)) + close;
        }
        return out;
    }

} // namespace drawio_labels

std::vector<int> html_line_font_styles(std::string_view html, int base)
{
    std::vector<int> out;
    for (const auto& line : drawio_labels::styled_lines(html, base, html_to_text(html))) {
        out.push_back(drawio_labels::line_bits(line, base));
    }
    return out;
}

std::vector<FontRun> html_font_runs(std::string_view html, int base)
{
    return drawio_labels::font_runs(
        drawio_labels::styled_lines(html, base, html_to_text(html)), base);
}

} // namespace dd::io
