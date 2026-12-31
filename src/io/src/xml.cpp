// Port of `parseXml` in packages/import/src/drawio.ts. The TypeScript version is one global
// regular expression with these alternatives, tried in order at each position:
//   <!--…-->   <?…?>   <![CDATA[…]]>   <!DOCTYPE…>   a start/end tag   a run of text
// Where none matches (a stray `<`), the search moves on by one character. This scanner does the
// same by hand, which keeps it linear and free of regex stack limits on large files.

#include "diadraw/io/xml.hpp"

#include <algorithm>
#include <functional>
#include <map>

#include "diadraw/io/builder.hpp"

namespace dd::io {

namespace {

    /// Whether the character can be in a name.
    bool is_name_char(char c)
    {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')
            || c == '_' || c == ':' || c == '.' || c == '-';
    }

    /// JavaScript `\s` over the ASCII range (XML markup is ASCII where it matters).
    bool is_space(char c)
    {
        return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v';
    }

    /// A tag's attributes in document order; a repeated one keeps its first place and takes the
    /// last value. Most tags have a handful, which a scan finds soonest. A tag with more gets an
    /// index, so a file cannot make the check for repeats cost the square of its attributes.
    class AttributeList {
    public:
        /// Past `kMaxXmlAttributes`, a new name is dropped; a repeat of a kept one still counts.
        void set(std::string_view name, std::string value)
        {
            if (const std::size_t at = find(name); at != items_.size()) {
                items_[at].second = std::move(value);
                return;
            }
            if (items_.size() == kMaxXmlAttributes) {
                return;
            }
            items_.emplace_back(std::string(name), std::move(value));
            if (items_.size() == kScanned + 1) {
                for (std::size_t i = 0; i < items_.size(); ++i) {
                    index_.emplace(items_[i].first, i);
                }
            } else if (items_.size() > kScanned) {
                index_.emplace(items_.back().first, items_.size() - 1);
            }
        }

        /// Gives the attributes away, in the order they were written.
        [[nodiscard]] std::vector<std::pair<std::string, std::string>> take() &&
        {
            return std::move(items_);
        }

    private:
        /// The position of `name`, or `items_.size()`.
        [[nodiscard]] std::size_t find(std::string_view name) const
        {
            if (items_.size() > kScanned) {
                const auto it = index_.find(name);
                return it == index_.end() ? items_.size() : it->second;
            }
            const auto it = std::find_if(
                items_.begin(), items_.end(), [&](const auto& item) { return item.first == name; });
            return static_cast<std::size_t>(it - items_.begin());
        }

        /// The most attributes a scan looks through. Up to here it is faster than the index, which
        /// allocates for every name.
        static constexpr std::size_t kScanned = 64;

        std::vector<std::pair<std::string, std::string>> items_;
        /// Positions in `items_` by name, once there are more than `kScanned`. Ordered, not hashed:
        /// names picked to collide cannot slow it down.
        std::map<std::string, std::size_t, std::less<>> index_;
    };

    struct Tag {
        bool closing = false;
        bool self_closing = false;
        std::string name;
        AttributeList attrs;
        std::size_t end = 0; ///< position after `>`
    };

    /// A start or end tag at `at`: `<` or `</`, a name, attributes that each have a quoted value,
    /// and `>` or `/>`.
    // <(\/?)([\w:.-]+)((?:\s+[\w:.-]+\s*=\s*(?:"[^"]*"|'[^']*'))*)\s*(\/?)>
    bool read_tag(std::string_view s, std::size_t at, Tag& tag)
    {
        std::size_t i = at + 1;
        if (i < s.size() && s[i] == '/') {
            tag.closing = true;
            ++i;
        }
        std::size_t name_start = i;
        while (i < s.size() && is_name_char(s[i])) {
            ++i;
        }
        if (i == name_start) {
            return false;
        }
        tag.name = std::string(s.substr(name_start, i - name_start));
        // Attributes: each needs leading whitespace, a name, `=` and a quoted value.
        while (true) {
            std::size_t j = i;
            while (j < s.size() && is_space(s[j])) {
                ++j;
            }
            if (j == i) {
                break;
            }
            std::size_t an = j;
            while (j < s.size() && is_name_char(s[j])) {
                ++j;
            }
            if (j == an) {
                break;
            }
            const std::string_view attr_name = s.substr(an, j - an);
            while (j < s.size() && is_space(s[j])) {
                ++j;
            }
            if (j >= s.size() || s[j] != '=') {
                break;
            }
            ++j;
            while (j < s.size() && is_space(s[j])) {
                ++j;
            }
            if (j >= s.size() || (s[j] != '"' && s[j] != '\'')) {
                break;
            }
            char quote = s[j];
            auto close = s.find(quote, j + 1);
            if (close == std::string_view::npos) {
                break;
            }
            tag.attrs.set(attr_name, decode_entities(s.substr(j + 1, close - j - 1)));
            i = close + 1;
        }
        while (i < s.size() && is_space(s[i])) {
            ++i;
        }
        if (i < s.size() && s[i] == '/') {
            tag.self_closing = true;
            ++i;
        }
        if (i >= s.size() || s[i] != '>') {
            return false;
        }
        tag.end = i + 1;
        return true;
    }

    /// What ends a construct (`-->`), looked for in a text read from start to end. Once it is not
    /// found, it is not there for anything later either: a file full of unclosed comments is
    /// searched to its end once, not once for each.
    class Terminator {
    public:
        /// Starts at the beginning of a text, which must outlive this.
        explicit Terminator(std::string_view text)
            : text_(text)
        {
        }

        /// The next one in `s`, the same text in every call, at or after `from`, or npos.
        std::size_t find(std::string_view s, std::size_t from)
        {
            if (from >= absent_from_) {
                return std::string_view::npos;
            }
            const std::size_t at = s.find(text_, from);
            if (at == std::string_view::npos) {
                absent_from_ = from;
            }
            return at;
        }

    private:
        std::string_view text_;
        std::size_t absent_from_ = std::string_view::npos; ///< there is none from here on
    };

    /// Whether `s` has `prefix` at `at`.
    bool starts(std::string_view s, std::size_t at, std::string_view prefix)
    {
        return s.size() >= at + prefix.size() && s.compare(at, prefix.size(), prefix) == 0;
    }

} // namespace

std::string_view local_name(std::string_view name)
{
    const auto colon = name.find(':');
    return colon == std::string_view::npos ? name : name.substr(colon + 1);
}

std::vector<const XmlNode*> XmlNode::local_children(std::string_view local) const
{
    std::vector<const XmlNode*> out;
    for (const auto& c : children) {
        if (local_name(c->name) == local) {
            out.push_back(c.get());
        }
    }
    return out;
}

const XmlNode* XmlNode::local_child(std::string_view local) const
{
    for (const auto& c : children) {
        if (local_name(c->name) == local) {
            return c.get();
        }
    }
    return nullptr;
}

std::string XmlNode::text_content() const
{
    std::string out = text;
    for (const auto& c : children) {
        out += c->text_content();
    }
    return out;
}

std::unique_ptr<XmlNode> parse_xml(std::string_view xml)
{
    auto root = std::make_unique<XmlNode>();
    root->name = "#document";
    std::vector<XmlNode*> stack { root.get() };
    std::size_t too_deep = 0; // open elements past kMaxXmlDepth: they and their text are dropped
    Terminator comment_end("-->");
    Terminator instruction_end("?>");
    Terminator cdata_end("]]>");
    Terminator doctype_end(">");
    std::size_t i = 0;
    while (i < xml.size()) {
        XmlNode* top = stack.back();
        if (xml[i] != '<') {
            auto next = xml.find('<', i);
            if (next == std::string_view::npos) {
                next = xml.size();
            }
            if (too_deep == 0) {
                top->text += decode_entities(xml.substr(i, next - i));
            }
            i = next;
            continue;
        }
        if (starts(xml, i, "<!--")) {
            auto end = comment_end.find(xml, i + 4);
            if (end != std::string_view::npos) {
                i = end + 3;
                continue;
            }
        }
        if (starts(xml, i, "<?")) {
            auto end = instruction_end.find(xml, i + 2);
            if (end != std::string_view::npos) {
                i = end + 2;
                continue;
            }
        }
        if (starts(xml, i, "<![CDATA[")) {
            auto end = cdata_end.find(xml, i + 9);
            if (end != std::string_view::npos) {
                if (too_deep == 0) {
                    top->text += xml.substr(i + 9, end - i - 9);
                }
                i = end + 3;
                continue;
            }
        }
        if (starts(xml, i, "<!DOCTYPE")) {
            auto end = doctype_end.find(xml, i);
            if (end != std::string_view::npos) {
                i = end + 1;
                continue;
            }
        }
        Tag tag;
        if (read_tag(xml, i, tag)) {
            const std::size_t start = i;
            i = tag.end;
            if (tag.closing) {
                if (too_deep > 0) {
                    --too_deep;
                } else if (stack.size() > 1) {
                    top->content_end = start;
                    stack.pop_back();
                }
                continue;
            }
            if (stack.size() > kMaxXmlDepth) {
                too_deep += tag.self_closing ? 0 : 1;
                continue;
            }
            auto node = std::make_unique<XmlNode>();
            node->name = std::move(tag.name);
            node->attrs = std::move(tag.attrs).take();
            // To the end of the text, for one that is never closed.
            node->content_begin = tag.end;
            node->content_end = tag.self_closing ? tag.end : xml.size();
            XmlNode* raw = node.get();
            top->children.push_back(std::move(node));
            if (!tag.self_closing) {
                stack.push_back(raw);
            }
            continue;
        }
        // A stray `<`: nothing matches here, so the search resumes at the next character.
        ++i;
    }
    return root;
}

} // namespace dd::io
