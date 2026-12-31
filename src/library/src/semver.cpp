// Port of packages/library/src/semver.ts: versions and the npm ranges a dependency is written
// with.

#include "diadraw/library/library.hpp"

#include <algorithm>
#include <optional>
#include <string_view>

#include "diadraw/base/js_regex.hpp"
#include "diadraw/base/text.hpp"

namespace dd::library {

using js::Regex;

namespace {

    // ── semver internals
    // ───────────────────────────────────────────────────────────────────────────

    enum class Op { Lt, Le, Gt, Ge, Eq };
    struct Comparator {
        Op op;
        Version v;
    };

    /// A version by its numbers, with no prerelease.
    Version v3(double major, double minor = 0, double patch = 0)
    {
        return { major, minor, patch, { } };
    }

    struct Partial {
        std::optional<double> parts[3];
        std::string pre;
    };

    /// Reads a version that may be cut short or have an `x` for a number, as ranges allow.
    std::optional<Partial> partial(std::string_view text)
    {
        static const Regex kPartial(
            R"re(^v?(\d+|x|X|\*)?(?:\.(\d+|x|X|\*))?(?:\.(\d+|x|X|\*))?(?:-([0-9A-Za-z.-]+))?$)re");
        auto m = kPartial.exec(text);
        if (!m) {
            return std::nullopt;
        }
        Partial p;
        for (std::size_t i = 0; i < 3; ++i) {
            if (!m->has(i + 1)) {
                continue;
            }
            std::string s = m->str(i + 1);
            if (s == "x" || s == "X" || s == "*") {
                continue;
            }
            p.parts[i] = js_to_number(s);
        }
        p.pre = m->str(4);
        return p;
    }

    /// Fills a short version with zeros to three numbers.
    std::string fill(std::string_view text)
    {
        std::string t(text);
        if (!t.empty() && t[0] == 'v') {
            t.erase(0, 1);
        }
        std::vector<std::string> p;
        std::size_t start = 0;
        for (std::size_t i = 0; i <= t.size(); ++i) {
            if (i == t.size() || t[i] == '.') {
                p.push_back(t.substr(start, i - start));
                start = i + 1;
            }
        }
        while (p.size() < 3) {
            p.emplace_back("0");
        }
        std::string out;
        for (std::size_t i = 0; i < p.size(); ++i) {
            out += (i ? "." : "") + p[i];
        }
        return out;
    }

    /// The upper bound of a partial version: `<=1.2` means `<1.3.0`, `<1.2` means `<1.2.0`.
    std::vector<Comparator> upper(const std::optional<double> (&parts)[3], Op op)
    {
        const auto& a = parts[0];
        const auto& b = parts[1];
        const auto& c = parts[2];
        if (!a) {
            return { };
        }
        if (!b) {
            return { { Op::Lt, op == Op::Le ? v3(*a + 1) : v3(*a) } };
        }
        if (!c) {
            return { { Op::Lt, op == Op::Le ? v3(*a, *b + 1) : v3(*a, *b) } };
        }
        return { { op, v3(*a, *b, *c) } };
    }

    /// Reads one side of a range's `||` as comparisons that must all hold: `^1.2` becomes `>=1.2.0`
    /// and `<2.0.0`. Nothing when it is not valid.
    std::optional<std::vector<Comparator>> comparators(std::string_view term)
    {
        static const Regex kSpaces("\\s+");
        static const Regex kOp("^(\\^|~|>=|<=|>|<|=)?(.*)$");
        std::vector<std::string> tokens;
        for (auto& t : kSpaces.split(js_trim(term))) {
            if (!t.empty()) {
                tokens.push_back(t);
            }
        }
        std::vector<Comparator> out;
        // `1.2 - 2.3` hyphen ranges.
        if (tokens.size() == 3 && tokens[1] == "-") {
            auto lo = parse_version(fill(tokens[0]));
            auto hi = partial(tokens[2]);
            if (!lo || !hi) {
                return std::nullopt;
            }
            out.push_back({ Op::Ge, *lo });
            for (auto& c : upper(hi->parts, Op::Le)) {
                out.push_back(c);
            }
            return out;
        }
        for (const auto& token : tokens) {
            auto m = kOp.exec(token);
            if (!m) {
                return std::nullopt;
            }
            std::string op = m->str(1);
            auto p = partial(m->view(2));
            if (!p) {
                return std::nullopt;
            }
            const auto& a = p->parts[0];
            const auto& b = p->parts[1];
            const auto& c = p->parts[2];
            const bool exact = a && b && c;
            Version base = exact
                ? *parse_version(js_number_string(*a) + "." + js_number_string(*b) + "."
                      + js_number_string(*c) + (p->pre.empty() ? "" : "-" + p->pre))
                : v3(a.value_or(0), b.value_or(0), c.value_or(0));
            if (!a) {
                if (op == "<" || op == ">") {
                    return std::vector<Comparator> { { Op::Lt, v3(0) } }; // nothing
                }
                continue; // `*`
            }
            if (op == "^") {
                out.push_back({ Op::Ge, base });
                out.push_back({ Op::Lt,
                    *a > 0 || !b       ? v3(*a + 1)
                        : *b > 0 || !c ? v3(0, *b + 1)
                                       : v3(0, 0, *c + 1) });
            } else if (op == "~") {
                out.push_back({ Op::Ge, base });
                out.push_back({ Op::Lt, !b ? v3(*a + 1) : v3(*a, *b + 1) });
            } else if (op == ">=" || op == ">") {
                if (exact || op == ">=") {
                    out.push_back({ op == ">=" ? Op::Ge : Op::Gt, base });
                } else {
                    out.push_back({ Op::Ge, !b ? v3(*a + 1) : v3(*a, *b + 1) });
                }
            } else if (op == "<") {
                out.push_back({ Op::Lt, base });
            } else if (op == "<=") {
                for (auto& u : upper(p->parts, Op::Le)) {
                    out.push_back(u);
                }
            } else if (exact) {
                out.push_back({ Op::Eq, base });
            } else {
                out.push_back({ Op::Ge, base });
                for (auto& u : upper(p->parts, Op::Le)) {
                    out.push_back(u);
                }
            }
        }
        return out;
    }

    /// Whether a version passes one comparison.
    bool test(const Comparator& c, const Version& x)
    {
        int d = compare_versions(x, c.v);
        switch (c.op) {
        case Op::Lt:
            return d < 0;
        case Op::Le:
            return d <= 0;
        case Op::Gt:
            return d > 0;
        case Op::Ge:
            return d >= 0;
        case Op::Eq:
            return d == 0;
        }
        return false;
    }

    /// The parts of `s` between the separators, empty ones too.
    std::vector<std::string> split_on(std::string_view s, std::string_view sep)
    {
        std::vector<std::string> out;
        std::size_t start = 0;
        for (;;) {
            auto at = s.find(sep, start);
            if (at == std::string_view::npos) {
                out.emplace_back(s.substr(start));
                return out;
            }
            out.emplace_back(s.substr(start, at - start));
            start = at + sep.size();
        }
    }

} // namespace

// ── semver ─────────────────────────────────────────────────────────────────────────────────────

std::optional<Version> parse_version(std::string_view text)
{
    static const Regex kVersion(
        R"re(^v?(\d+)\.(\d+)\.(\d+)(?:-([0-9A-Za-z.-]+))?(?:\+[0-9A-Za-z.-]+)?$)re");
    static const Regex kDigits("^\\d+$");
    auto m = kVersion.exec(js_trim(text));
    if (!m) {
        return std::nullopt;
    }
    Version v { js_to_number(m->view(1)), js_to_number(m->view(2)), js_to_number(m->view(3)), { } };
    if (m->has(4) && !m->view(4).empty()) {
        for (const auto& p : split_on(m->view(4), ".")) {
            if (kDigits.test(p)) {
                v.pre.emplace_back(js_to_number(p));
            } else {
                v.pre.emplace_back(p);
            }
        }
    }
    return v;
}

bool is_version(std::string_view text) { return parse_version(text).has_value(); }

int compare_versions(const Version& a, const Version& b)
{
    if (a.major != b.major) {
        return a.major < b.major ? -1 : 1;
    }
    if (a.minor != b.minor) {
        return a.minor < b.minor ? -1 : 1;
    }
    if (a.patch != b.patch) {
        return a.patch < b.patch ? -1 : 1;
    }
    // A pre-release sorts before its release.
    if (a.pre.empty() || b.pre.empty()) {
        auto d = static_cast<long>(b.pre.size()) - static_cast<long>(a.pre.size());
        return d < 0 ? -1 : d > 0 ? 1 : 0;
    }
    for (std::size_t i = 0; i < std::max(a.pre.size(), b.pre.size()); ++i) {
        if (i >= a.pre.size()) {
            return -1;
        }
        if (i >= b.pre.size()) {
            return 1;
        }
        const auto& x = a.pre[i];
        const auto& y = b.pre[i];
        if (x == y) {
            continue;
        }
        const double* xn = std::get_if<double>(&x);
        const double* yn = std::get_if<double>(&y);
        if (xn && yn) {
            return *xn < *yn ? -1 : 1;
        }
        if (xn) {
            return -1;
        }
        if (yn) {
            return 1;
        }
        return std::get<std::string>(x) < std::get<std::string>(y) ? -1 : 1;
    }
    return 0;
}

bool is_valid_range(std::string_view range)
{
    for (const auto& term : split_on(range, "||")) {
        if (!comparators(term)) {
            return false;
        }
    }
    return true;
}

bool satisfies(std::string_view version, std::string_view range)
{
    auto x = parse_version(version);
    if (!x) {
        return false;
    }
    for (const auto& term : split_on(range, "||")) {
        auto cs = comparators(term);
        if (!cs) {
            continue;
        }
        // Pre-releases only match a range that names a pre-release of the same version.
        if (!x->pre.empty() && std::none_of(cs->begin(), cs->end(), [&](const Comparator& c) {
                return !c.v.pre.empty() && c.v.major == x->major && c.v.minor == x->minor
                    && c.v.patch == x->patch;
            })) {
            continue;
        }
        if (std::all_of(cs->begin(), cs->end(), [&](const Comparator& c) { return test(c, *x); })) {
            return true;
        }
    }
    return false;
}

std::optional<std::string> max_satisfying(
    const std::vector<std::string>& versions, std::string_view range)
{
    std::vector<std::string> ok;
    for (const auto& v : versions) {
        if (satisfies(v, range)) {
            ok.push_back(v);
        }
    }
    if (ok.empty()) {
        return std::nullopt;
    }
    std::stable_sort(ok.begin(), ok.end(), [](const std::string& a, const std::string& b) {
        return compare_versions(*parse_version(a), *parse_version(b)) < 0;
    });
    return ok.back();
}

} // namespace dd::library
