// Port of packages/import/src/plantuml/common.ts (and unsupportedConstruct from structural.ts).

#include <algorithm>
#include <set>
#include <variant>

#include "../aws_import.hpp"
#include "../gcp_import.hpp"
#include "diadraw/base/text.hpp"
#include "plantuml.hpp"
#include "scan.hpp"

namespace dd::io::plantuml {

using js::Regex;

std::string utf16_prefix(std::string_view s, std::size_t n)
{
    return std::string(s.substr(0, byte_offset(s, n)));
}

std::vector<std::string> split(std::string_view s, char sep)
{
    std::vector<std::string> out;
    std::size_t start = 0;
    for (std::size_t i = 0; i <= s.size(); ++i) {
        if (i == s.size() || s[i] == sep) {
            out.emplace_back(s.substr(start, i - start));
            start = i + 1;
        }
    }
    return out;
}

std::string first_word(std::string_view t)
{
    for (std::size_t i = 0; i < t.size();) {
        std::size_t start = i;
        if (is_js_whitespace(next_code_point(t, i))) {
            return std::string(t.substr(0, start));
        }
    }
    return std::string(t);
}

void Parser::drop(int line, const std::string& construct, const std::optional<std::string>& detail)
{
    b.drop(detail ? construct + ": " + utf16_prefix(*detail, 80) : "Not imported: " + construct,
        line, type + ":" + construct);
}

void Parser::style(int, const std::string& what)
{
    ++count(stats, "styling");
    ++count(unknown_styles, what);
}

Placement note_placement(std::string_view side)
{
    return ascii_iequals(side, "left")                              ? Placement::LeftOf
        : ascii_iequals(side, "top") || ascii_iequals(side, "over") ? Placement::Above
        : ascii_iequals(side, "bottom")                             ? Placement::Below
                                                                    : Placement::RightOf;
}

bool Parser::add_view(const std::string& name)
{
    std::set<ElementId, std::less<>> hidden_ids;
    for (const auto& n : hidden) {
        if (auto id = b.id(key(n)); id && !id->empty()) {
            hidden_ids.insert(*id);
        }
    }
    std::vector<std::string> shown;
    std::set<std::string_view, std::less<>> seen; // views into include, which outlives the loop
    for (const auto& k : include) {
        if (!seen.insert(k).second) {
            continue;
        }
        if (auto id = b.id(k); id && hidden_ids.contains(*id)) {
            continue;
        }
        shown.push_back(k);
    }
    if (shown.empty()) {
        return false;
    }
    ViewInit view;
    view.algorithm = type == "sequence" ? "sequence" : "layered";
    // A sequence has no direction: its messages run down.
    view.direction = view.algorithm == "sequence" ? Direction::Down : direction;
    view.include = std::move(shown);
    for (const auto& h : hints) {
        if (const auto* pin = std::get_if<PinHint>(&h)) {
            if (!b.model().elements.contains(pin->element)
                || !b.model().elements.contains(pin->reference)) {
                continue;
            }
        }
        view.hints.push_back(h);
    }
    view.sequence = std::move(sequence);
    view.autonumber = autonumber;
    view.decorations = std::move(decorations);
    b.add_view(name, std::move(view));
    return true;
}

bool Parser::has_library(std::string_view name) const
{
    return std::find(libraries.begin(), libraries.end(), name) != libraries.end();
}

std::string unquote(std::string_view s)
{
    std::string_view t = js_trim(s);
    if (t.size() >= 2
        && ((t.front() == '"' && t.back() == '"') || (t.front() == '\'' && t.back() == '\''))) {
        return std::string(t.substr(1, t.size() - 2));
    }
    return std::string(t);
}

void make_uml_element(ModelBuilder& b, ElementInit& init, std::string_view id)
{
    // Built aside: `id` may be a view of init.kind.
    std::string kind = b.use_library("uml", "*", "uml");
    kind += ':';
    kind += id;
    init.kind = std::move(kind);
    init.shape.reset();
}

std::string Parser::icon_shape(std::string_view icon)
{
    std::vector<std::string> libs;
    // Google Cloud's and AWS's icons are the gcp and aws libraries' kinds (gcp_kind, aws_kind),
    // which draw them.
    for (const auto& l : libraries) {
        if (l != "C4" && l != kGcpLibrary && l != kAwsLibrary) {
            libs.push_back(l);
        }
    }
    if (libs.size() != 1) {
        return "image";
    }
    static const Regex kNonId("[^A-Za-z0-9_]", "g");
    static const Regex kLeadingDollar("^\\$");
    static const Regex kLeadingDigit("^(\\d)");
    std::string alias
        = b.use_library("plantuml-" + libs[0], "*", kNonId.replace(libs[0], "_", true));
    std::string id = kLeadingDollar.replace(icon, "", false);
    id = kNonId.replace(id, "_", true);
    id = kLeadingDigit.replace(id, "_$1", false);
    return alias + ':' + id;
}

std::string plain_label(std::string_view text)
{
    static const Regex kNewline("\\\\n", "g");
    static const Regex kTags(
        "<\\/?(b|i|u|s|color[^>]*|size[^>]*|font[^>]*|back[^>]*|strike|w[^>]*|plain)>", "gi");
    static const Regex kOpenIcon("<&[\\w-]+>", "g");
    static const Regex kSprite("<\\$[\\w-]+(\\{[^}]*\\})?>", "g");
    static const Regex kBold("\\*\\*(.+?)\\*\\*", "g");
    static const Regex kItalic("\\/\\/(.+?)\\/\\/", "g");
    static const Regex kUnderline("__(.+?)__", "g");
    static const Regex kStrike("~~(.+?)~~", "g");
    std::string s = kNewline.replace(text, "\n", true);
    s = kTags.replace(s, "", true);
    s = kOpenIcon.replace(s, "", true);
    s = kSprite.replace(s, "", true);
    s = kBold.replace(s, "$1", true);
    s = kItalic.replace(s, "$1", true);
    s = kUnderline.replace(s, "$1", true);
    s = kStrike.replace(s, "$1", true);
    return trim(s);
}

std::string strip_comments(std::string_view source)
{
    // /\/'[\s\S]*?'\//g → only the line breaks of a block comment stay.
    std::string text;
    text.reserve(source.size());
    for (std::size_t i = 0; i < source.size();) {
        if (source.compare(i, 2, "/'") == 0) {
            std::size_t end = source.find("'/", i + 2);
            if (end != std::string_view::npos) {
                for (std::size_t k = i; k < end + 2; ++k) {
                    if (source[k] == '\n') {
                        text.push_back('\n');
                    }
                }
                i = end + 2;
                continue;
            }
        }
        text.push_back(source[i++]);
    }
    static const Regex kLines("\\r?\\n");
    std::vector<std::string> lines = kLines.split(text);
    static const Regex kLineComment("^\\s*'");
    for (auto& l : lines) {
        if (kLineComment.test(l)) {
            l.clear();
        }
    }
    return join(lines, "\n");
}

std::vector<Block> split_blocks(std::string_view source)
{
    static const Regex kLines("\\r?\\n");
    static const Regex kStart("^\\s*@start(\\w+)(?:\\s+(.+))?\\s*$");
    static const Regex kEnd("^\\s*@end(\\w+)");
    std::vector<std::string> lines = kLines.split(source);
    std::vector<Block> blocks;
    struct Current {
        std::string kind;
        std::optional<std::string> name;
        std::size_t start;
    };
    std::optional<Current> current;
    auto body = [&](std::size_t start, std::size_t end) {
        std::string out;
        for (std::size_t j = 0; j < lines.size(); ++j) {
            if (j) {
                out += "\n";
            }
            if (j > start && j < end) {
                out += lines[j];
            }
        }
        return out;
    };
    for (std::size_t i = 0; i < lines.size(); ++i) {
        const std::string& l = lines[i];
        auto start = kStart.exec(l);
        if (start && !current) {
            current = Current { js::to_lower(start->str(1)), std::nullopt, i };
            if (start->has(2) && !start->view(2).empty()) {
                current->name = trim(start->view(2));
            }
            continue;
        }
        auto end = kEnd.exec(l);
        if (end && current) {
            blocks.push_back({ current->kind, current->name, body(current->start, i),
                static_cast<int>(current->start) + 1 });
            current.reset();
        }
    }
    if (current) {
        blocks.push_back({ current->kind, current->name, body(current->start, lines.size()),
            static_cast<int>(current->start) + 1 });
    }
    if (blocks.empty() && !js_trim(source).empty()) {
        blocks.push_back({ "uml", std::nullopt, std::string(source), 1 });
    }
    return blocks;
}

namespace {

    /// How many lines look like the detector's type of diagram.
    int score(const std::vector<SourceLine>& lines, Detector d)
    {
        int n = 0;
        for (const auto& l : lines) {
            if (detects(d, l.text)) {
                ++n;
            }
        }
        return n;
    }

} // namespace

std::string detect_type(
    const std::vector<SourceLine>& lines, const std::vector<std::string>& libraries)
{
    using enum Detector;
    if (std::find(libraries.begin(), libraries.end(), "C4") != libraries.end()
        || std::ranges::any_of(
            lines, [](const SourceLine& l) { return detects(C4Call, l.text); })) {
        return "c4";
    }
    int activity = score(lines, Activity);
    int legacy = score(lines, Legacy);
    if (legacy > 0 && activity <= legacy) {
        return "activity-legacy";
    }
    int sequence_only = score(lines, SequenceOnly);
    if (activity > 0 && activity >= sequence_only) {
        return "activity";
    }
    std::vector<std::pair<std::string, int>> scores { { "state", score(lines, State) },
        { "class", score(lines, Class) }, { "object", score(lines, Object) },
        { "usecase", score(lines, Usecase) }, { "deployment", score(lines, Deployment) },
        { "component", score(lines, Component) } };
    int seq = score(lines, Sequence);
    // Sequence keywords like `actor` and `database` also appear elsewhere: they only win alone.
    std::stable_sort(scores.begin(), scores.end(),
        [](const auto& a, const auto& b) { return b.second < a.second; });
    const auto& best = scores.front();
    if (best.second > 0 && best.second >= seq / 2.0) {
        return best.first;
    }
    return "sequence";
}

const std::vector<std::pair<std::string, KeywordSpec>>& element_keywords()
{
    static const std::vector<std::pair<std::string, KeywordSpec>> kKeywords {
        { "actor", { "person", "actor" } }, { "person", { "person", std::nullopt } },
        { "agent", { "component", std::nullopt } }, { "artifact", { "component", "note" } },
        { "boundary", { "component", "circle" } }, { "card", { "component", "card" } },
        { "circle", { "component", "circle" } }, { "cloud", { "system", "cloud" } },
        { "collections", { "component", std::nullopt } },
        { "component", { "component", std::nullopt } }, { "control", { "component", "circle" } },
        { "database", { "database", std::nullopt } }, { "entity", { "component", "circle" } },
        { "file", { "component", "note" } }, { "folder", { "system", "folder" } },
        { "frame", { "system", std::nullopt } }, { "hexagon", { "component", "hexagon" } },
        { "interface", { "component", "interface" } }, { "label", { "process", "text" } },
        { "node", { "system", "cube" } }, { "package", { "system", "folder" } },
        { "queue", { "queue", std::nullopt } }, { "rectangle", { "system", std::nullopt } },
        { "stack", { "component", std::nullopt } }, { "storage", { "database", std::nullopt } },
        { "usecase", { "process", "ellipse" } }
    };
    return kKeywords;
}

const KeywordSpec* element_keyword(std::string_view keyword)
{
    for (const auto& [k, spec] : element_keywords()) {
        if (k == keyword) {
            return &spec;
        }
    }
    return nullptr;
}

std::size_t Parser::common(std::size_t i)
{
    const std::string& text = lines[i].text;
    const int line = lines[i].line;
    std::string t = trim(text);
    if (t.empty()) {
        return 1;
    }
    auto until = [&](const Regex& end) -> std::size_t {
        std::size_t j = i;
        while (j < lines.size() && !end.test(trim(lines[j].text))) {
            ++j;
        }
        return j - i + 1;
    };
    static const Regex kLeftRight("^LAYOUT_(LEFT_RIGHT|LANDSCAPE)(\\(\\))?$", "i");
    static const Regex kTopDown("^LAYOUT_TOP_DOWN(\\(\\))?$", "i");
    static const Regex kTitle("^title\\s+(.+)$", "i");
    static const Regex kTitleBlock("^title\\s*$", "i");
    static const Regex kEndTitle("^end\\s*title$", "i");
    static const Regex kHeaderEtc("^(header|footer|legend|caption)\\b", "i");
    static const Regex kHeaderBlock(
        "^(legend|header|footer)\\b\\s*(left|right|center|top|bottom)*\\s*$", "i");
    static const Regex kSprite("^sprite\\s+\\$?[\\w-]+", "i");
    static const Regex kBraceEnd("\\}\\s*$");
    static const Regex kSkinparam("^skinparam\\b", "i");
    static const Regex kCloseBrace("^\\}$");
    static const Regex kStyle("^<style>", "i");
    static const Regex kStyleEnd("<\\/style>", "i");
    static const Regex kLeftToRight("^left\\s+to\\s+right\\s+direction$", "i");
    static const Regex kTopToBottom("^top\\s+to\\s+bottom\\s+direction$", "i");
    static const Regex kHide("^(hide|remove)\\s+(.+)$", "i");
    static const Regex kHideTarget("^[\\w.\"]+$");
    static const Regex kHideStyling("^(empty|circle|stereotype|members|methods|fields|attributes|"
                                    "footbox|unlinked|@unlinked|<<.*>>)$",
        "i");
    static const Regex kMisc("^(show|scale|allowmixing|allow_mixing|newpage|mainframe|set\\s+"
                             "namespaceSeparator|set\\s+separator|hide\\s*$|"
                             "page\\s|footbox|!pragma)",
        "i");

    if (kLeftRight.test(t)) {
        direction = Direction::Right;
        return 1;
    }
    if (kTopDown.test(t)) {
        direction = Direction::Down;
        return 1;
    }
    if (auto m = kTitle.exec(t)) {
        title = plain_label(unquote(m->view(1)));
        return 1;
    }
    if (kTitleBlock.test(t)) {
        std::size_t n = until(kEndTitle);
        std::vector<std::string> parts;
        for (std::size_t k = i + 1; k < i + n - 1 && k < lines.size(); ++k) {
            parts.push_back(trim(lines[k].text));
        }
        title = plain_label(join(parts, " "));
        return n;
    }
    if (kHeaderEtc.test(t)) {
        std::string word = js::to_lower(first_word(t));
        if (kHeaderBlock.test(t)) {
            Regex end("^end\\s*" + word + "$", "i");
            std::size_t n = until(end);
            drop(line, word);
            return n;
        }
        drop(line, word);
        return 1;
    }
    if (kSprite.test(t)) {
        std::size_t n = t.find('{') != std::string::npos && t.find('}') == std::string::npos
            ? until(kBraceEnd)
            : 1;
        style(line, "sprite");
        return n;
    }
    if (kSkinparam.test(t)) {
        if (!t.empty() && t.back() == '{') {
            std::size_t n = until(kCloseBrace);
            style(line, "skinparam");
            return n;
        }
        style(line, "skinparam");
        return 1;
    }
    if (kStyle.test(t)) {
        std::size_t n = t.find("</style>") != std::string::npos ? 1 : until(kStyleEnd);
        style(line, "style block");
        return n;
    }
    if (kLeftToRight.test(t)) {
        direction = Direction::Right;
        return 1;
    }
    if (kTopToBottom.test(t)) {
        direction = Direction::Down;
        return 1;
    }
    if (auto m = kHide.exec(t)) {
        std::string target = trim(m->view(2));
        // `hide Foo` hides an element; `hide empty members`, `hide circle`, … are styling.
        if (kHideTarget.test(target) && !kHideStyling.test(target)) {
            hidden.insert(unquote(target));
        } else {
            style(line, js::to_lower(m->view(1)) + " " + first_word(target));
        }
        return 1;
    }
    if (kMisc.test(t)) {
        style(line, js::to_lower(first_word(t)));
        return 1;
    }
    return 0;
}

const Regex& arrow_regex()
{
    static const std::string kHeads
        = R"re(<\|?|\*|o|#|x|\}|\^|\+|0\)?|\)|\(0?|\|\||\|\{|\}\||\}o|o\{|\|o|o\||>|\|>|\\\\|//|<<|>>)re";
    static const Regex kArrow("((?:" + kHeads
        + R"re()?)([-.=~]+)(?:\[([^\]]*)\])?(up|down|left|right|u|d|l|r|le|ri|do)?(?:\[([^\]]*)\])?([-.=~]*)((?:)re"
        + kHeads + ")?)");
    return kArrow;
}

Arrow parse_arrow(const js::Match& m)
{
    static const Regex kDashed("dashed|dotted");
    static const Regex kHidden("hidden");
    Arrow a;
    std::string body = m.str(2) + m.str(6);
    std::string options = m.str(3) + "," + m.str(5);
    if (m.has(4)) {
        std::string dir = js::to_lower(m.view(4));
        a.direction = dir[0] == 'u' ? "up"
            : dir[0] == 'd'         ? "down"
            : dir[0] == 'l'         ? "left"
                                    : "right";
    }
    a.dashed = body.find('.') != std::string::npos || kDashed.test(options);
    a.left = m.str(1);
    a.right = m.str(7);
    a.hidden = kHidden.test(options);
    return a;
}

std::optional<HeadStyle> head_style(std::string_view head)
{
    if (head.empty()) {
        return std::nullopt;
    }
    if (head == ">" || head == "<" || head == ">>" || head == "<<") {
        return HeadStyle { "open", std::nullopt };
    }
    if (head == "|>" || head == "<|") {
        return HeadStyle { "block", "0" };
    }
    if (head == "*") {
        return HeadStyle { "diamond", std::nullopt };
    }
    if (head == "o") {
        return HeadStyle { "diamond", "0" };
    }
    if (head == "#" || head == "x" || head == "+" || head == "^") {
        return HeadStyle { "oval", "0" };
    }
    return HeadStyle { "open", std::nullopt };
}

std::optional<LayoutHint> direction_hint(
    const ElementId& from, const ElementId& to, const std::optional<std::string>& direction)
{
    if (!direction) {
        return std::nullopt;
    }
    Placement placement = *direction == "down" ? Placement::Below
        : *direction == "up"                   ? Placement::Above
        : *direction == "left"                 ? Placement::LeftOf
                                               : Placement::RightOf;
    return LayoutHint { PinHint { to, placement, from } };
}

std::string unsupported_construct(std::string_view t)
{
    static const Regex kWord("^[!@]?[A-Za-z_][\\w]*");
    static const Regex kArrowish("->|-->|\\.\\.>");
    if (auto m = kWord.exec(t)) {
        return js::to_lower(m->view(0));
    }
    if (kArrowish.test(t)) {
        return "arrow";
    }
    return utf16_prefix(t, 12);
}

} // namespace dd::io::plantuml
