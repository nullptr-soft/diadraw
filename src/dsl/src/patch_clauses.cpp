// The clause edits of the source patcher: an element's or a line's clauses rewritten in place when
// the item changes, with the comments and braces around them settled.

#include "patching.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "diadraw/dsl/print.hpp"

namespace dd::dsl::patching {

namespace {

    /// Where the line break before `line_start` begins: its `\r\n` or `\n`.
    std::size_t break_before(std::string_view src, std::size_t line_start)
    {
        std::size_t at = line_start - 1;
        return at > 0 && src[at - 1] == '\r' ? at - 1 : at;
    }

} // namespace

const Comment* comment_ending_line(const std::vector<Comment>& comments, std::size_t line_break)
{
    auto it = std::lower_bound(comments.begin(), comments.end(), line_break,
        [](const Comment& c, std::size_t at) { return c.to < at; });
    return it != comments.end() && !it->block && it->from < line_break ? &*it : nullptr;
}

namespace {

    /// Whether `e` is a brace move: it joins a body's `{` to the line above (see clause_deletion).
    bool is_brace_move(std::string_view src, const TextEdit& e)
    {
        return e.insert == " " && e.to < src.size() && src[e.to] == '{'
            && (src[e.from] == '\n' || src[e.from] == '\r');
    }

} // namespace

bool removed_by(std::string_view src, const std::vector<TextEdit>& edits, Span s)
{
    return std::any_of(edits.begin(), edits.end(), [&](const TextEdit& e) {
        return (e.insert.empty() || is_brace_move(src, e)) && e.from <= s.from && s.to <= e.to;
    });
}

TextEdit clause_deletion(std::string_view src, Span span)
{
    std::size_t from = span.from;
    while (from > 0 && (src[from - 1] == ' ' || src[from - 1] == '\t')) {
        --from;
    }
    if (from > 0 && src[from - 1] != '\n') {
        return { u32(from), span.to, "" };
    }
    std::size_t to = span.to;
    while (to < src.size() && (src[to] == ' ' || src[to] == '\t' || src[to] == '\r')) {
        ++to;
    }
    if (to == src.size() || src[to] == '\n') {
        return { u32(from), u32(std::min(to + 1, src.size())), "" };
    }
    if (src[to] == '{' && from > 0) {
        return { u32(break_before(src, from)), u32(to), " " };
    }
    return { span.from, u32(to), "" };
}

namespace {

    /// Removing every member line above a body's `{` joins the `{` to the line above them all: a
    /// deletion of a whole member line and a later edit that moves the `{` up into that line become
    /// one edit from the newline before the deleted line.
    void join_brace_moves(std::string_view src, std::vector<TextEdit>& edits)
    {
        for (bool changed = true; changed;) {
            changed = false;
            for (auto& brace : edits) {
                if (!is_brace_move(src, brace)) {
                    continue;
                }
                for (auto& line : edits) {
                    if (&line == &brace || !line.insert.empty() || line.from == 0
                        || line.from == line.to) {
                        continue;
                    }
                    if (!(line.from <= brace.from && brace.from < line.to)
                        || src[line.from - 1] != '\n') {
                        continue;
                    }
                    brace.from = u32(break_before(src, line.from));
                    line = { line.from, line.from, "" }; // emptied, and dropped below
                    changed = true;
                }
            }
        }
        std::erase_if(edits, [](const TextEdit& e) { return e.from == e.to && e.insert.empty(); });
    }

} // namespace

void settle_edits(std::string_view src, const std::vector<Comment>& comments,
    std::string_view indent, std::vector<TextEdit>& edits)
{
    join_brace_moves(src, edits);
    for (auto& e : edits) {
        if (!is_brace_move(src, e) || !comment_ending_line(comments, e.from)) {
            continue;
        }
        std::size_t next_line = src.find('\n', e.from) + 1; // a brace move starts at a line break
        e = { u32(next_line), e.to, std::string(indent) };
    }
    for (auto& ins : edits) {
        if (ins.from != ins.to || ins.insert.empty()) {
            continue;
        }
        for (auto& e : edits) {
            if (&e == &ins || e.from == e.to || e.from != ins.from) {
                continue;
            }
            e.insert = ins.insert + e.insert;
            ins.insert.clear();
            break;
        }
    }
    std::erase_if(edits, [](const TextEdit& e) { return e.from == e.to && e.insert.empty(); });
}

/// What the clauses of an element say, in the form clause_edits compares.
ClauseValues clause_values(const Element& e, const Model& model)
{
    return { .classifiers = e.classifiers,
        .shape = e.shape,
        .description = e.description,
        .style = e.style,
        .tags = e.tags,
        .properties = e.properties,
        .compartments = e.compartments,
        // A line's name is marked apart from an element's id, so moving from one to the other
        // rewrites the clause.
        .on = e.on              ? e.on
            : e.on_relationship ? std::optional<std::string>('\1' + *e.on_relationship)
                                : std::nullopt,
        .on_text = e.on ? "on "
                + model.name_in_scope(
                    scope_prefixes(e.parent.value_or("")), *e.on, NameUse::Reference)
            : e.on_relationship ? "on " + *e.on_relationship
                                : std::string(),
        .in = Printer(model).in(
            e.member_of, e.parent ? std::string_view(*e.parent) : std::string_view()),
        .facts = e.facts,
        .model = &model,
        .scope = e.parent.value_or("") };
}

/// The same for a line, which has fewer clauses.
ClauseValues clause_values(const Relationship& r)
{
    return { .classifiers = r.classifiers,
        .shape = std::nullopt,
        .description = std::nullopt,
        .style = r.style,
        .tags = r.tags,
        .properties = r.properties,
        .compartments = { },
        .on = std::nullopt,
        .on_text = { },
        .in = Printer().in(r.member_of),
        .facts = r.facts,
        .model = nullptr,
        .scope = { } };
}

void clause_edits(std::string_view src, const std::vector<ClauseSource>& clauses,
    const ClauseValues& before, const ClauseValues& after, std::vector<TextEdit>& edits,
    std::string& appended, std::string_view indent, std::string* appended_members)
{
    using K = ClauseSource::Kind;
    // A compartment's lines are the Member clauses with its word.
    auto clauses_of = [&](K kind, std::string_view compartment = { }) {
        std::vector<const ClauseSource*> out;
        for (const auto& c : clauses) {
            if (c.kind == kind && c.compartment == compartment) {
                out.push_back(&c);
            }
        }
        return out;
    };

    // Single-valued clauses: the last one wins, so it is the one rewritten.
    auto single = [&](K kind, const std::optional<std::string>& was,
                      const std::optional<std::string>& now, const std::string& clause) {
        if (was == now) {
            return;
        }
        auto existing = clauses_of(kind);
        if (!now) {
            for (const auto* c : existing) {
                edits.push_back(clause_deletion(src, c->span));
            }
        } else if (!existing.empty()) {
            edits.push_back({ existing.back()->span.from, existing.back()->span.to, clause });
        } else {
            appended += " " + clause;
        }
    };
    // Lists keep their order: entries still there in the same order stay, the rest are deleted, and
    // the new ones go at the end. With `in_place`, a list of the same length has its changed
    // entries rewritten where they are, as a single-valued clause would be.
    auto list
        = [&](K kind, const std::vector<std::string>& was, const std::vector<std::string>& now,
              std::string_view keyword, bool in_place, std::string_view before_new = " ") {
              if (was == now) {
                  return;
              }
              auto existing = clauses_of(kind, kind == K::Member ? keyword : std::string_view { });
              if (in_place && existing.size() == now.size()) {
                  for (std::size_t i = 0; i < now.size(); ++i) {
                      if (existing[i]->key != now[i]) {
                          edits.push_back({ existing[i]->span.from, existing[i]->span.to,
                              std::string(keyword) + " " + quote(now[i]) });
                      }
                  }
                  return;
              }
              std::size_t next = 0;
              for (const auto* c : existing) {
                  if (next < now.size() && c->key == now[next]) {
                      ++next;
                  } else {
                      edits.push_back(clause_deletion(src, c->span));
                  }
              }
              for (; next < now.size(); ++next) {
                  appended += before_new;
                  appended += keyword;
                  appended += ' ';
                  appended += quote(now[next]);
              }
          };
    list(K::Classifier, before.classifiers, after.classifiers, "classifier", true);

    single(K::Shape, before.shape, after.shape, after.shape ? "shape " + *after.shape : "");
    single(K::Description, before.description, after.description,
        after.description ? "description " + quote_lines(*after.description, indent) : "");
    if (before.style != after.style) {
        std::optional<std::string> was
            = before.style ? std::optional(print_style_text(*before.style)) : std::nullopt;
        std::optional<std::string> now
            = after.style ? std::optional(print_style_text(*after.style)) : std::nullopt;
        single(K::Style, was, now, now ? "style " + quote(*now) : "");
    }

    list(K::Tag, before.tags, after.tags, "tag", false);
    single(K::On, before.on, after.on, after.on_text);

    // Properties by key.
    if (!(before.properties == after.properties)) {
        for (const auto* c : clauses_of(K::Prop)) {
            const std::string* now = after.properties.find(c->key);
            if (!now) {
                edits.push_back(clause_deletion(src, c->span));
            } else if (const std::string* was = before.properties.find(c->key);
                !was || *was != *now) {
                edits.push_back(
                    { c->span.from, c->span.to, "prop " + quote(c->key) + " " + quote(*now) });
            }
        }
        for (const auto& [k, v] : after.properties) {
            if (!before.properties.find(k)) {
                appended += " prop " + quote(k) + " " + quote(v);
            }
        }
    }

    // Facts by name: a changed fact's clauses are rewritten where they are, one for each value,
    // the clauses it no longer needs deleted and the values it gains added at the end, or before an
    // `in` already written: its list of groups would go on to them.
    std::string fact_appended;
    if (before.facts != after.facts) {
        std::vector<std::string_view> names;
        for (const auto* facts : { &before.facts, &after.facts }) {
            for (const auto& f : *facts) {
                if (std::find(names.begin(), names.end(), f.name) == names.end()) {
                    names.push_back(f.name);
                }
            }
        }
        for (std::string_view name : names) {
            const Fact* was = find_fact(before.facts, name);
            const Fact* now = find_fact(after.facts, name);
            if (was && now && *was == *now) {
                continue;
            }
            std::vector<const ClauseSource*> existing;
            for (const auto& c : clauses) {
                if (c.kind == K::Fact && c.key == name) {
                    existing.push_back(&c);
                }
            }
            std::vector<std::string> texts;
            if (now) {
                for (const auto& v : now->values) {
                    Fact one { now->name, { v }, now->value_kind };
                    texts.push_back(Printer(after.model).fact(one, after.scope).substr(1));
                }
            }
            std::size_t i = 0;
            for (; i < existing.size() && i < texts.size(); ++i) {
                const Span& at = existing[i]->span;
                if (src.substr(at.from, at.to - at.from) != texts[i]) {
                    edits.push_back({ at.from, at.to, texts[i] });
                }
            }
            for (std::size_t j = i; j < existing.size(); ++j) {
                edits.push_back(clause_deletion(src, existing[j]->span));
            }
            for (; i < texts.size(); ++i) {
                fact_appended += " " + texts[i];
            }
        }
    }

    bool in_written = false;
    if (!fact_appended.empty()) {
        const auto existing_in = clauses_of(K::In);
        // An `in` written on an end's line ends that end's facts: a line's fact goes on the head.
        const bool after_an_end = std::ranges::any_of(clauses, [&](const ClauseSource& c) {
            return (c.kind == K::SourceEnd || c.kind == K::TargetEnd) && !existing_in.empty()
                && c.span.from < existing_in.front()->span.from;
        });
        if (!existing_in.empty() && after.in && !after_an_end) {
            // The new facts go where the first `in` starts, which stays; one `in` that changes is
            // rewritten in the same edit.
            const Span& at = existing_in.front()->span;
            std::string facts = fact_appended.substr(1) + " ";
            if (before.in != after.in && existing_in.size() == 1) {
                edits.push_back({ at.from, at.to, facts + *after.in });
                in_written = true;
            } else {
                edits.push_back({ at.from, at.from, std::move(facts) });
            }
        } else {
            appended += fact_appended;
        }
    }
    if (!in_written) {
        single(K::In, before.in, after.in, after.in.value_or(""));
    }

    // New compartment lines go one to a line under the head, as the printer writes them.
    if (before.compartments == after.compartments) {
        return;
    }
    std::string member_line = "\n" + std::string(indent) + std::string(kBodyIndent);
    // They go after the last member, where the caller puts `appended_members`.
    std::string head_clauses = std::exchange(appended, std::string());
    static const std::vector<std::string> kNoLines;
    auto lines_in
        = [](const ClauseValues& v, std::string_view name) -> const std::vector<std::string>& {
        for (const auto& c : v.compartments) {
            if (c.name == name) {
                return c.lines;
            }
        }
        return kNoLines;
    };
    // The compartments as they were, then the new ones, in the order `after` has them.
    std::vector<std::string_view> names;
    for (const auto* v : { &before, &after }) {
        for (const auto& c : v->compartments) {
            if (std::find(names.begin(), names.end(), c.name) == names.end()) {
                names.push_back(c.name);
            }
        }
    }
    for (std::string_view name : names) {
        list(K::Member, lines_in(before, name), lines_in(after, name), name, true, member_line);
    }
    if (appended_members) {
        *appended_members += std::exchange(appended, std::string());
    }
    appended = head_clauses + appended;
}

} // namespace dd::dsl::patching
