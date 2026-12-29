// The forms a draw.io file comes in (plain, compressed pages, PNG, SVG) and the stencil index.
// Port of the file code of packages/import/src/drawio.ts.

#include "diadraw/io/drawio.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "diadraw/base/json.hpp"
#include "diadraw/base/text.hpp"
#include "diadraw/io/builder.hpp"
#include "diadraw/io/codec.hpp"

namespace dd::io {

// ── Index ─────────────────────────────────────────────────────────────────────────────────────

Result<DrawioIndex> DrawioIndex::from_json(const Json& json)
{
    DrawioIndex index;
    const Json* sets = json.get("sets");
    const Json* styles = json.get("styles");
    if (!sets || !sets->is_array() || !styles || !styles->is_object()) {
        return fail("Not a draw.io stencil index");
    }
    for (const auto& s : sets->as_array()) {
        const Json* name = s.get("name");
        const Json* version = s.get("version");
        if (!name || !name->is_string() || !version || !version->is_string()) {
            return fail("Malformed stencil set entry");
        }
        index.sets.push_back({ name->as_string(), version->as_string() });
    }
    for (const auto& [style, hit] : styles->as_object()) {
        if (!hit.is_array() || hit.as_array().size() != 2 || !hit.as_array()[0].is_number()
            || !hit.as_array()[1].is_string()) {
            continue;
        }
        index.styles.emplace(style,
            std::pair { static_cast<std::size_t>(hit.as_array()[0].as_number()),
                hit.as_array()[1].as_string() });
    }
    return index;
}

// ── File forms ────────────────────────────────────────────────────────────────────────────────

Result<std::string> inflate_page(std::string_view text, std::size_t limit, std::size_t* inflated)
{
    auto bytes = base64_decode(text);
    if (!bytes) {
        return fail("The page is not base64");
    }
    auto xml = inflate_raw(*bytes, limit);
    if (!xml && !is_too_large(xml.error())) {
        auto zlib = inflate_zlib(*bytes, limit);
        if (zlib || is_too_large(zlib.error())) {
            xml = std::move(zlib);
        }
    }
    if (!xml) {
        return xml;
    }
    if (inflated) {
        *inflated = xml->size();
    }
    std::string_view head = js_trim(*xml);
    if (!head.empty() && head.front() == '<') {
        return xml;
    }
    return safe_decode_uri(*xml);
}

namespace {

    /// The `mxfile` XML embedded in a draw.io PNG (a tEXt, zTXt or iTXt chunk named `mxfile`).
    Result<std::string> xml_from_png(
        std::string_view bytes, std::size_t limit, std::size_t& inflated_size)
    {
        auto inflated = [&](std::string_view body) -> Result<std::string> {
            auto text = inflate_zlib(body, limit);
            if (!text) {
                if (is_too_large(text.error())) {
                    return fail("The PNG's draw.io diagram could not be decompressed: ",
                        text.error().message);
                }
                return fail("PNG has no embedded draw.io diagram");
            }
            inflated_size = text->size();
            return safe_decode_uri(*text);
        };
        auto byte = [](std::string_view s, std::size_t at) {
            return static_cast<std::uint32_t>(static_cast<unsigned char>(s[at]));
        };
        // A chunk is its data's length, its type, the data and a checksum, of four bytes each but
        // the data. `rest` is what comes after the chunks read, shorter by at least the eight bytes
        // of a length and a type each time. A length past the end of the file is cut to what is
        // there, and never added to a position: where std::size_t has 32 bits, that sum can wrap.
        std::string_view rest = bytes.substr(std::min<std::size_t>(8, bytes.size()));
        while (rest.size() >= 8) {
            const std::size_t length = (byte(rest, 0) << 24) | (byte(rest, 1) << 16)
                | (byte(rest, 2) << 8) | byte(rest, 3);
            const std::string_view type = rest.substr(4, 4);
            rest.remove_prefix(8);
            const std::string_view data = rest.substr(0, length);
            rest.remove_prefix(data.size());
            rest.remove_prefix(std::min<std::size_t>(4, rest.size()));
            if (type != "tEXt" && type != "zTXt" && type != "iTXt") {
                continue;
            }
            auto nul = data.find('\0');
            if (nul == std::string_view::npos || data.substr(0, nul) != "mxfile") {
                continue;
            }
            if (type == "tEXt") {
                return safe_decode_uri(decode_windows1252(data.substr(nul + 1)));
            }
            if (type == "zTXt") {
                return inflated(data.substr(std::min(nul + 2, data.size())));
            }
            // iTXt: compression flag, method, language tag \0, translated keyword \0, text
            bool compressed = nul + 1 < data.size() && data[nul + 1] != '\0';
            auto find0 = [&](std::size_t from) {
                auto p = from < data.size() ? data.find('\0', from) : std::string_view::npos;
                return p == std::string_view::npos ? std::size_t { 0 }
                                                   : p + 1; // indexOf(-1) + 1 == 0
            };
            std::size_t p = find0(nul + 3);
            p = find0(p);
            std::string_view body = data.substr(p);
            if (compressed) {
                return inflated(body);
            }
            return safe_decode_uri(body);
        }
        return fail("PNG has no embedded draw.io diagram");
    }

    /// The value of the first `content` attribute of the first `<svg>` tag that has one, as the
    /// regex `<svg\b[^>]*?\scontent="([^"]*)"` finds it, in linear time and constant stack
    /// (std::regex recurses once per character, which overflows on an attribute of tens of KB).
    std::optional<std::string_view> svg_content_attribute(std::string_view text)
    {
        constexpr std::string_view kAttr = "content=\"";
        for (std::size_t tag = text.find("<svg"); tag != std::string_view::npos;) {
            std::size_t at = tag + 4;
            if (at < text.size() && is_ascii_word(text[at])) {
                tag = text.find("<svg", tag + 1);
                continue;
            }
            std::size_t end = std::min(text.find('>', at), text.size());
            // `content="` holds no '>', so a candidate lies in the tag exactly when it fits before
            // `end`.
            std::string_view head = text.substr(0, end);
            for (std::size_t attr = head.find(kAttr, at); attr != std::string_view::npos;
                attr = head.find(kAttr, attr + 1)) {
                if (!is_ascii_space(text[attr - 1])) {
                    continue;
                }
                std::size_t from = attr + kAttr.size();
                std::size_t to = text.find('"', from);
                if (to == std::string_view::npos) {
                    return std::nullopt; // no later candidate can close either
                }
                return text.substr(from, to - from);
            }
            // An <svg before `end` sees only candidates of this tag, all of them refused already.
            tag = text.find("<svg", std::max(tag + 1, end));
        }
        return std::nullopt;
    }

    /// Whether `text` holds `tag` not followed by a word character, in linear time: the regex
    /// `tag\b` for a `tag` that ends in a word character, such as `<svg`.
    bool contains_tag(std::string_view text, std::string_view tag)
    {
        for (std::size_t at = text.find(tag); at != std::string_view::npos;
            at = text.find(tag, at + 1)) {
            if (at + tag.size() == text.size() || !is_ascii_word(text[at + tag.size()])) {
                return true;
            }
        }
        return false;
    }

} // namespace

DrawioFile read_drawio_file(std::string_view bytes, std::size_t limit)
{
    if (bytes.size() >= 4 && static_cast<unsigned char>(bytes[0]) == 0x89
        && bytes.substr(1, 3) == "PNG") {
        std::size_t inflated = 0;
        auto xml = xml_from_png(bytes, limit, inflated);
        if (xml) {
            return { std::move(*xml), std::nullopt, inflated };
        }
        return { std::nullopt, xml.error().message };
    }
    if (bytes.size() >= 2 && bytes[0] == 'P' && bytes[1] == 'K') {
        return { std::nullopt,
            "Visio (.vsdx) files are not supported; open them in draw.io and save as .drawio" };
    }
    std::string text(bytes);
    if (text.rfind("\xEF\xBB\xBF", 0) == 0) {
        text.erase(0, 3);
    }
    if (auto attr = svg_content_attribute(text)) {
        std::string content = decode_entities(*attr);
        if (content.rfind("%3C", 0) == 0) {
            content = safe_decode_uri(content);
        }
        std::string_view head = js_trim(content);
        if (!head.empty() && head.front() == '<') {
            return { content, std::nullopt };
        }
        std::size_t inflated = 0;
        auto xml = inflate_page(content, limit, &inflated);
        if (xml) {
            return { std::move(*xml), std::nullopt, inflated };
        }
        if (is_too_large(xml.error())) {
            return { std::nullopt,
                "The SVG's draw.io diagram could not be decompressed: " + xml.error().message };
        }
        return { std::nullopt, "SVG has a content attribute that is not a draw.io diagram" };
    }
    if (contains_tag(text, "<svg") && text.find("<mxfile") == std::string::npos
        && text.find("<mxGraphModel") == std::string::npos) {
        return { std::nullopt, "SVG has no embedded draw.io diagram" };
    }
    if (contains_tag(text, "<mxlibrary")) {
        return { std::nullopt, "This is a draw.io shape library, not a diagram" };
    }
    return { text, std::nullopt };
}

} // namespace dd::io
