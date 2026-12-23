#include "scan.hpp"

#include <array>
#include <initializer_list>
#include <utility>

#include "diadraw/base/js_regex.hpp"
#include "diadraw/base/text.hpp"

namespace dd::io::plantuml {

// The helpers and readers have a namespace of their own: every PlantUML source shares
// dd::io::plantuml, and a unity build puts several of them in one translation unit.
namespace scan_detail {
    namespace {

        bool ident_start(char c)
        {
            return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_';
        }
        bool high(char c) { return static_cast<unsigned char>(c) >= 0x80; }

        // ASCII `\s` is is_ascii_space. A byte from 0x80 up may start a Unicode space: the scanners
        // hand that case to the regular expression they replace, so the two always agree.
        std::size_t skip_spaces(std::string_view s, std::size_t i)
        {
            while (i < s.size() && is_ascii_space(s[i])) {
                ++i;
            }
            return i;
        }

        /// A line the hand-written readers take: ASCII, one line. Elsewhere `\s`, `.` and `\b` need
        /// the pattern's own reading of Unicode and line ends.
        bool plain(std::string_view s)
        {
            for (char c : s) {
                if (high(c) || c == '\r' || c == '\n') {
                    return false;
                }
            }
            return true;
        }

        // The detectors' patterns, in Detector order. Lines a reader below cannot take go to these,
        // so a keyword added to or dropped from a pattern must change in its reader too, and the
        // other way round; plantuml_scan_test.cpp tries every keyword of every pattern.
        constexpr std::array<std::string_view, 11> kPatterns {
            R"re(^\s*(Person|System|Container|Component|Rel|BiRel|Lay|Boundary|System_Boundary|Container_Boundary|Enterprise_Boundary|Deployment_Node|Node|SystemDb|SystemQueue|ContainerDb|ContainerQueue|ComponentDb|ComponentQueue)(_\w+)?\s*\()re",
            R"re(^\s*(start|stop|kill|detach|endif|endwhile|end fork|end split|endswitch)\s*$|^\s*:[^:]*[;|<>\]}/]\s*$|^\s*(if\s*\(.*\)\s*(then|is)|while\s*\(.*\)|repeat\b|fork\s*$|partition\b|split\s*$|switch\s*\()|^\s*\|[^|]+\|\s*$)re",
            R"re(\(\*(top)?\))re",
            R"re(^\s*(participant|activate|deactivate|autonumber|alt\b|opt\b|loop\b|ref\s+over|note\s+over|return\b)|^\s*[\w"]+\s*-+>>?\s*[\w"]+\s*:)re",
            R"re(^\s*state\s+|\[\*\]|\[H\*?\]|<<(fork|join|choice|end|history|history\*|entryPoint|exitPoint|inputPin|outputPin|expansionInput|expansionOutput)>>)re",
            R"re(^\s*(abstract(\s+class)?|class|interface|enum|annotation|entity|struct|protocol|exception|metaclass|stereotype|record|dataclass|circle|diamond)\s+["\w]|<\|--|--\|>|<\|\.\.|\.\.\|>|\*--|--\*|o--|--o|\}\|--|\|\{)re",
            R"re(^\s*(object|map)\s+["\w])re",
            R"re(^\s*usecase\s+|\(\s*[^)*]+\s*\)\s*(as\s+\w+)?\s*$|^\s*\([^)*]+\)\s*(-|\.))re",
            R"re(^\s*(node|cloud|artifact|storage|stack|frame|card)\s+["\w])re",
            R"re(^\s*(component|database|folder|package|rectangle|queue|file|agent|collections|hexagon|interface|port|portin|portout|label|person)\s+["\w[]|^\s*\[[^\]]+\]|^\s*\(\)\s*)re",
            R"re(^\s*(participant|actor|boundary|control|entity|database|collections|queue)\s+["\w].*?(as\s+\w+)?(\s+order\s+\d+)?(\s*#\w+)?\s*$|^\s*(activate|deactivate|destroy|create|return|autonumber|alt|else|opt|loop|par|par2|break|critical|group|ref\s+over|note\s+over|end\s*$|==.*==|\.\.\.|\|\|\|))re",
        };

        using Words = std::initializer_list<std::string_view>;

        bool quote_or_word(char c) { return c == '"' || is_ascii_word(c); }
        bool starts_with(std::string_view s, std::size_t i, std::string_view lit)
        {
            return s.substr(i).starts_with(lit);
        }
        /// `lit\b` at `i`.
        bool keyword_at(std::string_view s, std::size_t i, std::string_view lit)
        {
            return starts_with(s, i, lit)
                && (i + lit.size() == s.size() || !is_ascii_word(s[i + lit.size()]));
        }
        /// Where trailing spaces start.
        std::size_t trimmed_end(std::string_view s)
        {
            std::size_t e = s.size();
            while (e > 0 && is_ascii_space(s[e - 1])) {
                --e;
            }
            return e;
        }
        /// `\s*$` from `i`.
        bool only_spaces_from(std::string_view s, std::size_t i)
        {
            return skip_spaces(s, i) == s.size();
        }
        /// `lit\s+` at `i`: the index after the spaces, or npos.
        std::size_t word_then_spaces(std::string_view s, std::size_t i, std::string_view lit)
        {
            if (!starts_with(s, i, lit)) {
                return std::string_view::npos;
            }
            const std::size_t j = i + lit.size();
            const std::size_t k = skip_spaces(s, j);
            return k > j ? k : std::string_view::npos;
        }
        /// `(w1|w2|...)\s+X` at `i`, where X is a character `next` accepts.
        template <class Next>
        bool keyword_spaces_then(std::string_view s, std::size_t i, Words words, Next next)
        {
            for (auto w : words) {
                const std::size_t k = word_then_spaces(s, i, w);
                if (k != std::string_view::npos && k < s.size() && next(s[k])) {
                    return true;
                }
            }
            return false;
        }
        bool any_prefix(std::string_view s, std::size_t i, Words words)
        {
            for (auto w : words) {
                if (starts_with(s, i, w)) {
                    return true;
                }
            }
            return false;
        }
        bool contains_any(std::string_view s, Words parts)
        {
            for (auto p : parts) {
                if (s.find(p) != std::string_view::npos) {
                    return true;
                }
            }
            return false;
        }
        /// `a\s+b` at `i` (no boundary after b).
        bool words_spaced(std::string_view s, std::size_t i, std::string_view a, std::string_view b)
        {
            const std::size_t k = word_then_spaces(s, i, a);
            return k != std::string_view::npos && starts_with(s, k, b);
        }
        /// `\(.*\)` from the `(` at `open`: a `)` after it (on one line, which a plain line is).
        bool closes_after(std::string_view s, std::size_t open)
        {
            return s.find(')', open + 1) != std::string_view::npos;
        }

        bool c4_call(std::string_view s)
        {
            const std::size_t i = skip_spaces(s, 0);
            std::size_t e = i;
            while (e < s.size() && is_ascii_word(s[e])) {
                ++e;
            }
            const std::string_view name = s.substr(i, e - i);
            const std::size_t q = skip_spaces(s, e);
            if (q >= s.size() || s[q] != '(') {
                return false;
            }
            for (std::string_view k : { "Person", "System", "Container", "Component", "Rel",
                     "BiRel", "Lay", "Boundary", "System_Boundary", "Container_Boundary",
                     "Enterprise_Boundary", "Deployment_Node", "Node", "SystemDb", "SystemQueue",
                     "ContainerDb", "ContainerQueue", "ComponentDb", "ComponentQueue" }) {
                // The name is the keyword, or the keyword, `_` and at least one more word
                // character.
                if (name == k
                    || (name.size() > k.size() + 1 && name.starts_with(k)
                        && name[k.size()] == '_')) {
                    return true;
                }
            }
            return false;
        }

        bool activity(std::string_view s)
        {
            const std::size_t i = skip_spaces(s, 0);
            const std::size_t end = trimmed_end(s);
            const std::string_view rest = i < end ? s.substr(i, end - i) : std::string_view();
            for (std::string_view k : { "start", "stop", "kill", "detach", "endif", "endwhile",
                     "end fork", "end split", "endswitch" }) {
                if (rest == k) {
                    return true;
                }
            }
            // `:text;` and its other endings, with no `:` inside.
            if (rest.size() >= 2 && rest.front() == ':'
                && std::string_view(";|<>]}/").find(rest.back()) != std::string_view::npos
                && rest.substr(1, rest.size() - 2).find(':') == std::string_view::npos) {
                return true;
            }
            // `|swimlane|`.
            if (rest.size() >= 3 && rest.front() == '|' && rest.back() == '|'
                && rest.substr(1, rest.size() - 2).find('|') == std::string_view::npos) {
                return true;
            }
            if (starts_with(s, i, "if")) {
                const std::size_t open = skip_spaces(s, i + 2);
                if (open < s.size() && s[open] == '(') {
                    for (std::size_t q = s.find(')', open + 1); q != std::string_view::npos;
                        q = s.find(')', q + 1)) {
                        const std::size_t k = skip_spaces(s, q + 1);
                        if (starts_with(s, k, "then") || starts_with(s, k, "is")) {
                            return true;
                        }
                    }
                }
            }
            if (starts_with(s, i, "while")) {
                const std::size_t open = skip_spaces(s, i + 5);
                if (open < s.size() && s[open] == '(' && closes_after(s, open)) {
                    return true;
                }
            }
            if (keyword_at(s, i, "repeat") || keyword_at(s, i, "partition")) {
                return true;
            }
            if ((starts_with(s, i, "fork") && only_spaces_from(s, i + 4))
                || (starts_with(s, i, "split") && only_spaces_from(s, i + 5))) {
                return true;
            }
            if (starts_with(s, i, "switch")) {
                const std::size_t open = skip_spaces(s, i + 6);
                if (open < s.size() && s[open] == '(') {
                    return true;
                }
            }
            return false;
        }

        bool sequence_only(std::string_view s)
        {
            const std::size_t i = skip_spaces(s, 0);
            if (any_prefix(s, i, { "participant", "activate", "deactivate", "autonumber" })) {
                return true;
            }
            for (std::string_view k : { "alt", "opt", "loop", "return" }) {
                if (keyword_at(s, i, k)) {
                    return true;
                }
            }
            if (words_spaced(s, i, "ref", "over") || words_spaced(s, i, "note", "over")) {
                return true;
            }
            // `A -> B :` and `A ->> B :`, names of word characters and quotes.
            std::size_t j = i;
            while (j < s.size() && quote_or_word(s[j])) {
                ++j;
            }
            if (j == i) {
                return false;
            }
            j = skip_spaces(s, j);
            const std::size_t dashes = j;
            while (j < s.size() && s[j] == '-') {
                ++j;
            }
            if (j == dashes || j >= s.size() || s[j] != '>') {
                return false;
            }
            ++j;
            if (j < s.size() && s[j] == '>') {
                ++j;
            }
            j = skip_spaces(s, j);
            const std::size_t name = j;
            while (j < s.size() && quote_or_word(s[j])) {
                ++j;
            }
            if (j == name) {
                return false;
            }
            j = skip_spaces(s, j);
            return j < s.size() && s[j] == ':';
        }

        bool state(std::string_view s)
        {
            if (word_then_spaces(s, skip_spaces(s, 0), "state") != std::string_view::npos) {
                return true;
            }
            if (contains_any(s, { "[*]", "[H]", "[H*]" })) {
                return true;
            }
            for (std::size_t open = s.find("<<"); open != std::string_view::npos;
                open = s.find("<<", open + 1)) {
                for (std::string_view k : { "fork", "join", "choice", "end", "history", "history*",
                         "entryPoint", "exitPoint", "inputPin", "outputPin", "expansionInput",
                         "expansionOutput" }) {
                    if (starts_with(s, open + 2, k) && starts_with(s, open + 2 + k.size(), ">>")) {
                        return true;
                    }
                }
            }
            return false;
        }

        bool class_line(std::string_view s)
        {
            if (keyword_spaces_then(s, skip_spaces(s, 0),
                    { "abstract", "class", "interface", "enum", "annotation", "entity", "struct",
                        "protocol", "exception", "metaclass", "stereotype", "record", "dataclass",
                        "circle", "diamond" },
                    quote_or_word)) {
                return true;
            }
            return contains_any(
                s, { "<|--", "--|>", "<|..", "..|>", "*--", "--*", "o--", "--o", "}|--", "|{" });
        }

        bool object_line(std::string_view s)
        {
            return keyword_spaces_then(s, skip_spaces(s, 0), { "object", "map" }, quote_or_word);
        }

        /// `\([^)*]+\)` with its `(` at `open`: the index after the `)`, or npos.
        std::size_t parenthesized(std::string_view s, std::size_t open)
        {
            const std::size_t close = s.find(')', open + 1);
            if (close == std::string_view::npos || close == open + 1) {
                return std::string_view::npos;
            }
            if (s.substr(open + 1, close - open - 1).find('*') != std::string_view::npos) {
                return std::string_view::npos;
            }
            return close + 1;
        }

        bool usecase(std::string_view s)
        {
            const std::size_t i = skip_spaces(s, 0);
            if (word_then_spaces(s, i, "usecase") != std::string_view::npos) {
                return true;
            }
            // `(name)`, then an `as alias` or nothing, at the end. Only the last `)` can be
            // followed by that, and the `(` is the nearest one before it with something between
            // them.
            const std::size_t close = s.rfind(')');
            if (close != std::string_view::npos) {
                std::size_t k = skip_spaces(s, close + 1);
                bool tail = k == s.size();
                if (!tail && starts_with(s, k, "as")) {
                    const std::size_t w = skip_spaces(s, k + 2);
                    std::size_t e = w;
                    while (e < s.size() && is_ascii_word(s[e])) {
                        ++e;
                    }
                    tail = w > k + 2 && e > w && only_spaces_from(s, e);
                }
                if (tail) {
                    for (std::size_t j = close; j-- > 0;) {
                        if (s[j] == ')' || s[j] == '*') {
                            break;
                        }
                        if (s[j] == '(' && j + 1 < close) {
                            return true;
                        }
                    }
                }
            }
            // `(name) -` or `(name) .` at the start.
            if (i < s.size() && s[i] == '(') {
                const std::size_t after = parenthesized(s, i);
                if (after != std::string_view::npos) {
                    const std::size_t k = skip_spaces(s, after);
                    if (k < s.size() && (s[k] == '-' || s[k] == '.')) {
                        return true;
                    }
                }
            }
            return false;
        }

        bool deployment(std::string_view s)
        {
            return keyword_spaces_then(s, skip_spaces(s, 0),
                { "node", "cloud", "artifact", "storage", "stack", "frame", "card" },
                quote_or_word);
        }

        bool component(std::string_view s)
        {
            const std::size_t i = skip_spaces(s, 0);
            if (keyword_spaces_then(s, i,
                    { "component", "database", "folder", "package", "rectangle", "queue", "file",
                        "agent", "collections", "hexagon", "interface", "port", "portin", "portout",
                        "label", "person" },
                    [](char c) { return quote_or_word(c) || c == '['; })) {
                return true;
            }
            if (i < s.size() && s[i] == '[') {
                const std::size_t close = s.find(']', i + 1);
                if (close != std::string_view::npos && close > i + 1) {
                    return true;
                }
            }
            return starts_with(s, i, "()");
        }

        bool sequence(std::string_view s)
        {
            const std::size_t i = skip_spaces(s, 0);
            // A participant declaration: everything after it fits `.*?(as ...)?(order
            // ...)?(#color)?\s*$` on a plain line, since `.*?` can take it all.
            if (keyword_spaces_then(s, i,
                    { "participant", "actor", "boundary", "control", "entity", "database",
                        "collections", "queue" },
                    quote_or_word)) {
                return true;
            }
            if (any_prefix(s, i,
                    { "activate", "deactivate", "destroy", "create", "return", "autonumber", "alt",
                        "else", "opt", "loop", "par", "break", "critical", "group", "...",
                        "|||" })) {
                return true;
            }
            if (words_spaced(s, i, "ref", "over") || words_spaced(s, i, "note", "over")) {
                return true;
            }
            if (starts_with(s, i, "end") && only_spaces_from(s, i + 3)) {
                return true;
            }
            return starts_with(s, i, "==") && s.find("==", i + 2) != std::string_view::npos;
        }

    } // namespace
} // namespace scan_detail

std::optional<CallStart> find_call(std::string_view s, std::size_t from)
{
    using scan_detail::high, scan_detail::ident_start, scan_detail::skip_spaces;
    for (std::size_t p = from; p < s.size();) {
        std::size_t w = p;
        if ((s[p] == '$' || s[p] == '%') && p + 1 < s.size() && ident_start(s[p + 1])) {
            w = p + 1;
        } else if (!ident_start(s[p])) {
            ++p;
            continue;
        }
        std::size_t e = w + 1;
        while (e < s.size() && is_ascii_word(s[e])) {
            ++e;
        }
        const std::size_t q = skip_spaces(s, e);
        if (q < s.size() && s[q] == '(') {
            return CallStart { p, e, q + 1 };
        }
        if (q < s.size() && high(s[q])) {
            static const js::Regex kCall(R"re(([$%][A-Za-z_]\w*|[A-Za-z_]\w*)\s*\()re");
            if (auto m = kCall.match_at(s, p)) {
                return CallStart { p, e, m->end() };
            }
        }
        // A match cannot start inside the same name: it would end where this one did.
        p = e;
    }
    return std::nullopt;
}

std::optional<WholeCall> whole_call(std::string_view s)
{
    using scan_detail::high, scan_detail::skip_spaces;
    auto fallback = [&]() -> std::optional<WholeCall> {
        static const js::Regex kProcedureCall(R"re(^\s*([$]?\w+)\s*\(([\s\S]*)\)\s*$)re");
        auto m = kProcedureCall.exec(s);
        if (!m) {
            return std::nullopt;
        }
        return WholeCall { m->view(1), m->view(2) };
    };
    std::size_t i = skip_spaces(s, 0);
    if (i < s.size() && high(s[i])) {
        return fallback();
    }
    const std::size_t name = i;
    if (i < s.size() && s[i] == '$') {
        ++i;
    }
    const std::size_t letters = i;
    while (i < s.size() && is_ascii_word(s[i])) {
        ++i;
    }
    if (i == letters) {
        return std::nullopt;
    }
    const std::size_t name_end = i;
    i = skip_spaces(s, i);
    if (i < s.size() && high(s[i])) {
        return fallback();
    }
    if (i >= s.size() || s[i] != '(') {
        return std::nullopt;
    }
    const std::size_t open = i;
    // The last `)` with only spaces after it.
    std::size_t close = s.size();
    while (close > open + 1 && is_ascii_space(s[close - 1])) {
        --close;
    }
    if (close > open + 1 && high(s[close - 1])) {
        return fallback();
    }
    if (close <= open + 1 || s[close - 1] != ')') {
        return std::nullopt;
    }
    return WholeCall { s.substr(name, name_end - name),
        s.substr(open + 1, close - 1 - (open + 1)) };
}

std::vector<std::string> expression_tokens(std::string_view expr)
{
    using scan_detail::ident_start, scan_detail::skip_spaces;
    std::vector<std::string> out;
    if (!scan_detail::plain(expr)) {
        static const js::Regex kToken(
            R"re("(?:[^"\\]|\\.)*"|'[^']*'|\d+(?:\.\d+)?|[$%]?[A-Za-z_][\w]*\s*\(|[$%]?[A-Za-z_][\w]*|==|!=|<=|>=|&&|\|\||[-+*/<>!(),?:])re",
            "g");
        for (const auto& m : kToken.match_all(expr)) {
            out.push_back(m.str());
        }
        return out;
    }
    auto digit = [](char c) { return c >= '0' && c <= '9'; };
    // Once a double-quoted string runs off the end, every later `"` is the second byte of an escape
    // on that path: a string from it walks the same bytes and cannot close either.
    bool open_string = false;
    for (std::size_t p = 0; p < expr.size();) {
        const char c = expr[p];
        std::size_t e = std::string_view::npos;
        if (c == '"') {
            // A double-quoted string with backslash escapes, closed.
            if (!open_string) {
                std::size_t i = p + 1;
                while (i < expr.size() && expr[i] != '"') {
                    i += expr[i] == '\\' ? 2 : 1;
                }
                if (i < expr.size()) {
                    e = i + 1;
                } else {
                    open_string = true;
                }
            }
        } else if (c == '\'') {
            const std::size_t close = expr.find('\'', p + 1);
            if (close != std::string_view::npos) {
                e = close + 1;
            }
        } else if (digit(c)) {
            e = p + 1;
            while (e < expr.size() && digit(expr[e])) {
                ++e;
            }
            if (e + 1 < expr.size() && expr[e] == '.' && digit(expr[e + 1])) {
                e += 2;
                while (e < expr.size() && digit(expr[e])) {
                    ++e;
                }
            }
        } else if (ident_start(c)
            || ((c == '$' || c == '%') && p + 1 < expr.size() && ident_start(expr[p + 1]))) {
            e = p + (ident_start(c) ? 1 : 2);
            while (e < expr.size() && is_ascii_word(expr[e])) {
                ++e;
            }
            // A name and its `(` are one token when only spaces are between them.
            const std::size_t q = skip_spaces(expr, e);
            if (q < expr.size() && expr[q] == '(') {
                e = q + 1;
            }
        } else if (expr.substr(p, 2) == "==" || expr.substr(p, 2) == "!="
            || expr.substr(p, 2) == "<=" || expr.substr(p, 2) == ">=" || expr.substr(p, 2) == "&&"
            || expr.substr(p, 2) == "||") {
            e = p + 2;
        } else if (std::string_view("-+*/<>!(),?:").find(c) != std::string_view::npos) {
            e = p + 1;
        }
        if (e == std::string_view::npos) {
            ++p;
            continue;
        }
        out.emplace_back(expr.substr(p, e - p));
        p = e;
    }
    return out;
}

static_assert(scan_detail::kPatterns.size() == static_cast<std::size_t>(Detector::Sequence) + 1,
    "one pattern per Detector");

std::string_view detector_pattern(Detector d)
{
    return scan_detail::kPatterns[static_cast<std::size_t>(d)];
}

bool detects(Detector d, std::string_view line)
{
    if (!scan_detail::plain(line)) {
        static const auto kRegexes = []<std::size_t... I>(std::index_sequence<I...>) {
            return std::array<js::Regex, sizeof...(I)> { js::Regex(scan_detail::kPatterns[I])... };
        }(std::make_index_sequence<scan_detail::kPatterns.size()>());
        return kRegexes[static_cast<std::size_t>(d)].test(line);
    }
    switch (d) {
    case Detector::C4Call:
        return scan_detail::c4_call(line);
    case Detector::Activity:
        return scan_detail::activity(line);
    case Detector::Legacy:
        return scan_detail::contains_any(line, { "(*)", "(*top)" });
    case Detector::SequenceOnly:
        return scan_detail::sequence_only(line);
    case Detector::State:
        return scan_detail::state(line);
    case Detector::Class:
        return scan_detail::class_line(line);
    case Detector::Object:
        return scan_detail::object_line(line);
    case Detector::Usecase:
        return scan_detail::usecase(line);
    case Detector::Deployment:
        return scan_detail::deployment(line);
    case Detector::Component:
        return scan_detail::component(line);
    case Detector::Sequence:
        return scan_detail::sequence(line);
    }
    return false;
}

} // namespace dd::io::plantuml
