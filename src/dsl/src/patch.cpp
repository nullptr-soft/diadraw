// Port of packages/dsl/src/patch.ts.

#include "diadraw/dsl/patch.hpp"

#include <algorithm>
#include <cstdint>
#include <iterator>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <tuple>
#include <type_traits>
#include <utility>
#include <variant>

#include "diadraw/base/overloaded.hpp"
#include "diadraw/base/text.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/model/views.hpp"

namespace dd::dsl {

namespace {

constexpr std::string_view kBodyIndent = "  ";

/// Plans return no edits when the operation cannot be expressed as a local patch.
using Plan = std::optional<std::vector<TextEdit>>;

std::uint32_t u32(std::size_t n) { return static_cast<std::uint32_t>(n); }

std::size_t line_start(std::string_view src, std::size_t pos) {
  // src.lastIndexOf('\n', pos - 1) + 1; a negative fromIndex searches from 0 in JavaScript.
  if (src.empty()) return 0;
  auto i = src.rfind('\n', pos == 0 ? 0 : pos - 1);
  return i == std::string_view::npos ? 0 : i + 1;
}

std::size_t line_end(std::string_view src, std::size_t pos) {
  auto i = src.find('\n', pos);
  return i == std::string_view::npos ? src.size() : i;
}

std::string indent_of(std::string_view src, std::size_t pos) {
  std::size_t start = line_start(src, pos);
  std::size_t end = start;
  while (end < src.size() && (src[end] == ' ' || src[end] == '\t')) ++end;
  return std::string(src.substr(start, end - start));
}

/// /^\s*(\/\/.*)?$/
bool blank_or_comment(std::string_view s) {
  std::size_t i = 0;
  std::size_t len = 0;
  while (i < s.size() && is_js_space(s, i, &len)) i += len;
  return i == s.size() || s.compare(i, 2, "//") == 0;
}

/// Whether `s` holds nothing but blanks, `// line` and `/* block */` comments.
bool blanks_and_comments(std::string_view s) {
  std::size_t i = 0;
  std::size_t len = 0;
  while (i < s.size()) {
    if (is_js_space(s, i, &len)) {
      i += len;
    } else if (s.compare(i, 2, "//") == 0) {
      const std::size_t eol = s.find('\n', i);
      i = eol == std::string_view::npos ? s.size() : eol + 1;
    } else if (s.compare(i, 2, "/*") == 0) {
      const std::size_t end = s.find("*/", i + 2);
      if (end == std::string_view::npos) return false;
      i = end + 2;
    } else {
      return false;
    }
  }
  return true;
}

/// Deleting a statement removes its whole line when nothing else is on it (a trailing `//`
/// comment goes with it); otherwise just the statement and one neighbouring space.
TextEdit deletion(std::string_view src, Span span) {
  std::size_t ls = line_start(src, span.from);
  std::size_t le = line_end(src, span.to);
  auto before = src.substr(ls, span.from - ls);
  auto after = src.substr(span.to, le - span.to);
  if (trim(before).empty() && blank_or_comment(after))
    return {u32(ls), u32(std::min(le + 1, src.size())), ""};
  if (span.to < src.size() && src[span.to] == ' ') return {span.from, span.to + 1, ""};
  if (span.from > 0 && src[span.from - 1] == ' ') return {span.from - 1, span.to, ""};
  return {span.from, span.to, ""};
}

/// Merges overlapping or touching deletions; drops ones inside others.
std::vector<TextEdit> merge_edits(std::vector<TextEdit> edits) {
  std::stable_sort(edits.begin(), edits.end(), [](const TextEdit& a, const TextEdit& b) {
    return a.from != b.from ? a.from < b.from : a.to > b.to;
  });
  std::vector<TextEdit> out;
  for (auto& e : edits) {
    if (!out.empty() && e.from <= out.back().to && out.back().insert.empty() && e.insert.empty()) {
      out.back().to = std::max(out.back().to, e.to);
    } else {
      out.push_back(std::move(e));
    }
  }
  return out;
}

/// Inserts a statement as the last item of a `{ … }` body. Multi-line bodies get a new line at
/// the body's indentation; one-line bodies get the statement before the closing brace.
TextEdit insert_into_body(std::string_view src, Span body, const std::string& statement) {
  std::size_t close = body.to - 1;
  std::size_t ls = line_start(src, close);
  if (trim(src.substr(ls, close - ls)).empty() && ls > body.from) {
    std::string indent = indent_of(src, close) + std::string(kBodyIndent);
    auto lines = split_lines(statement);
    for (auto& l : lines)
      if (!l.empty()) l = indent + l;
    return {u32(ls), u32(ls), join(lines, "\n") + "\n"};
  }
  if (statement.find('\n') != std::string::npos) {
    // Turn a one-line body into a multi-line one.
    std::string indent = indent_of(src, body.from);
    auto inner = trim(src.substr(body.from + 1, close - body.from - 1));
    std::vector<std::string> lines;
    if (!inner.empty()) lines.emplace_back(inner);
    for (auto& l : split_lines(statement)) lines.push_back(std::move(l));
    for (auto& l : lines)
      if (!l.empty()) l = indent + std::string(kBodyIndent) + l;
    return {body.from, body.to, "{\n" + join(lines, "\n") + "\n" + indent + "}"};
  }
  std::string pad = close > 0 && src[close - 1] == ' ' ? "" : " ";
  return {u32(close), u32(close), pad + statement + " "};
}

/// The declaration of a new element.
std::string element_text(const Element& element, const Model& model) {
  return print_element_head(element, {}, &model);
}

/// Where top-level model statements go: the first model block, created when there is none.
TextEdit insert_top_level(std::string_view src, const ParseResult& parsed, const std::string& statement) {
  if (parsed.source_map.model) return insert_into_body(src, *parsed.source_map.model, statement);
  auto lines = split_lines(statement);
  for (auto& l : lines)
    if (!l.empty()) l = std::string(kBodyIndent) + l;
  return {0, 0, "model {\n" + join(lines, "\n") + "\n}\n" + (trim(src).empty() ? "" : "\n")};
}

Plan plan_add_element(std::string_view src, const ParseResult& parsed, const Element& element) {
  const auto& map = parsed.source_map;
  if (element.parent && element.id != *element.parent + "." + local_name(element)) return std::nullopt;
  if (!element.parent && element.id.find('.') != std::string::npos) return std::nullopt;
  std::string text = element_text(element, parsed.model);
  if (element.group) {
    auto g = map.groups.find(*element.group);
    if (g == map.groups.end()) return std::nullopt;
    return std::vector<TextEdit>{insert_into_body(src, g->second.body, text)};
  }
  if (element.parent) {
    auto p = map.elements.find(*element.parent);
    if (p == map.elements.end()) return std::nullopt;
    const auto& parent = p->second;
    if (parent.body) return std::vector<TextEdit>{insert_into_body(src, *parent.body, text)};
    std::string indent = indent_of(src, parent.decl.from);
    auto lines = split_lines(text);
    for (auto& l : lines)
      if (!l.empty()) l = indent + std::string(kBodyIndent) + l;
    return std::vector<TextEdit>{
        {parent.decl.to, parent.decl.to, " {\n" + join(lines, "\n") + "\n" + indent + "}"}};
  }
  return std::vector<TextEdit>{insert_top_level(src, parsed, text)};
}

bool hint_names_any(const LayoutHint& hint, const std::vector<ElementId>& ids) {
  auto in = [&](const std::string& id) { return std::find(ids.begin(), ids.end(), id) != ids.end(); };
  if (const auto* h = std::get_if<PinHint>(&hint)) return in(h->element) || in(h->reference);
  if (const auto* h = std::get_if<PinAtHint>(&hint)) return in(h->element);
  if (const auto* h = std::get_if<SizeHint>(&hint)) return in(h->element);
  if (const auto* h = std::get_if<RotateHint>(&hint)) return in(h->element);
  if (const auto* h = std::get_if<DirectionHint>(&hint)) return in(h->element);
  if (const auto* h = std::get_if<AlignHint>(&hint))
    return std::any_of(h->elements.begin(), h->elements.end(), in);
  if (const auto* h = std::get_if<OrderHint>(&hint))
    return std::any_of(h->elements.begin(), h->elements.end(), in);
  return false;
}

/// The `style` blocks that name one of these elements or relationships by id (not a kind in use,
/// which the block styles instead), as RemoveElement and RemoveRelationship drop them.
std::vector<Span> rules_naming(const ParseResult& parsed, const std::vector<std::string>& ids) {
  std::vector<Span> out;
  const auto& rules = parsed.model.styles;
  for (std::size_t i = 0; i < rules.size() && i < parsed.source_map.styles.size(); ++i) {
    const auto& kind = rules[i].kind;
    if (names_by_id(rules[i]) && std::find(ids.begin(), ids.end(), *kind) != ids.end() &&
        !kind_in_use(parsed.model, *kind))
      out.push_back(parsed.source_map.styles[i].decl);
  }
  return out;
}

/// Whether a line ends on one of the lines `ids`, or an element is attached to one.
bool touches_lines_on(const Model& model, const std::set<std::string, std::less<>>& ids) {
  return named_by(model, [&](std::string_view id) { return ids.contains(id); }).has_value();
}

/// Whether `op` ends a line on a line or puts an element on one, in a batch too.
bool puts_on_a_line(const Operation& op) {
  return std::visit(
      [](const auto& o) {
        using T = std::decay_t<decltype(o)>;
        auto on_line = [](const Relationship& r) { return r.source.relationship || r.target.relationship; };
        if constexpr (std::is_same_v<T, op::Batch>)
          return std::any_of(o.operations.begin(), o.operations.end(), puts_on_a_line);
        else if constexpr (std::is_same_v<T, op::AddRelationship>)
          return on_line(o.relationship);
        else if constexpr (std::is_same_v<T, op::UpdateRelationship>)
          return on_line(o.relationship);
        else if constexpr (std::is_same_v<T, op::ReconnectRelationship>)
          return o.source.relationship.has_value() || o.target.relationship.has_value();
        else if constexpr (std::is_same_v<T, op::AddElement> || std::is_same_v<T, op::UpdateElement>)
          return o.element.on_relationship.has_value();
        else
          return false;
      },
      static_cast<const Operation::variant&>(op));
}

/// Whether every element is on the same element or line in `a` as in `b`.
bool same_attachments(const Model& a, const Model& b) {
  if (a.elements.size() != b.elements.size()) return false;
  for (const auto& e : b.elements) {
    const Element* other = a.elements.find(e.id);
    if (!other || other->on != e.on || other->on_relationship != e.on_relationship) return false;
  }
  return true;
}

/// Why an element of `b` is not on the same element or line in `a`, which read `b`'s text back: the
/// name its `on` is written by can read as another element there. Nothing when all are.
std::optional<std::string> other_attachments(const Model& a, const Model& b) {
  for (const auto& e : b.elements) {
    const Element* other = a.elements.find(e.id);
    if (other && other->on == e.on && other->on_relationship == e.on_relationship) continue;
    if (other && e.on && other->on)
      return quote(*e.on) + " in the `on` of " + quote(e.id) + " would read as " + quote(*other->on) +
             " where it is written, so rename it or what takes its name";
    return "what " + quote(e.id) + " is on would read back differently";
  }
  return std::nullopt;
}

/// Why an element of `b` is not in the same groups in `a`, which read `b`'s text back: a group's
/// printed name can read as another element in the scope it is written from. Nothing when all are.
std::optional<std::string> other_memberships(const Model& a, const Model& b) {
  for (const auto& e : b.elements) {
    const Element* other = a.elements.find(e.id);
    if (other && other->member_of == e.member_of) continue;
    if (other && other->member_of.size() == e.member_of.size()) {
      const auto [want, got] = std::ranges::mismatch(e.member_of, other->member_of);
      return quote(*want) + " in the `in` of " + quote(e.id) + " would read as " + quote(*got) + " where it is written";
    }
    return "the groups of " + quote(e.id) + " would read back differently";
  }
  return std::nullopt;
}

/// A removal that takes lines on lines with it, in steps the patcher writes one at a time: each
/// element on a removed line is taken off it, the lines on removed lines are removed, the lines
/// on them first, then the removal itself. Nothing when the removal takes no line on a line.
std::optional<std::vector<Operation>> cascade_steps(const Model& model, const Operation& op) {
  if (!std::holds_alternative<op::RemoveRelationship>(op) && !std::holds_alternative<op::RemoveElement>(op))
    return std::nullopt;
  // Most models have no line on a line and nothing on one: one pass, no allocation.
  if (!named_by(model, [](std::string_view) { return true; })) return std::nullopt;
  std::set<std::string, std::less<>> lines;  // the lines the removal takes
  std::set<std::string, std::less<>> removed;  // the elements it takes
  if (const auto* o = std::get_if<op::RemoveRelationship>(&op)) {
    lines.insert(o->id);
  } else if (const auto* e = std::get_if<op::RemoveElement>(&op)) {
    for (auto& id : removed_with(model, e->id)) removed.insert(std::move(id));
    for (const auto& r : model.relationships)
      if (removed.contains(r.source.element) || removed.contains(r.target.element)) lines.insert(r.id);
  } else {
    return std::nullopt;
  }
  if (lines.empty() || !touches_lines_on(model, lines)) return std::nullopt;
  std::vector<RelationshipId> on = lines_on(model, lines);
  lines.insert(on.begin(), on.end());
  std::vector<Operation> steps;
  for (const auto& e : model.elements)
    if (e.on_relationship && lines.contains(*e.on_relationship) && !removed.contains(e.id)) {
      Element bare = e;
      bare.on_relationship.reset();
      steps.emplace_back(op::UpdateElement{std::move(bare)});
    }
  // The lines on lines, each before the lines it ends on.
  const std::set<std::string, std::less<>> on_set(on.begin(), on.end());
  const auto order = ends_first(model, [&](std::string_view id) { return on_set.contains(id); });
  for (auto it = order.rbegin(); it != order.rend(); ++it) steps.emplace_back(op::RemoveRelationship{(*it)->id});
  steps.push_back(op);
  return steps;
}

Plan plan_remove_element(std::string_view src, const ParseResult& parsed, const ElementId& id) {
  const auto& model = parsed.model;
  const auto& map = parsed.source_map;
  auto ids = removed_with(model, id);
  const std::set<std::string_view, std::less<>> removed(ids.begin(), ids.end());
  auto has = [&](std::string_view x) { return removed.contains(x); };
  std::vector<Span> spans;
  std::vector<std::string> gone;
  auto decl = map.elements.find(id);
  if (decl == map.elements.end()) return std::nullopt;
  spans.push_back(decl->second.decl);
  // An element attached to a removed one (`on`) goes too, with its body, where it is declared.
  for (const auto& other : ids) {
    const Element* e = model.elements.find(other);
    if (other == id || !e || (e->parent && has(*e->parent))) continue;
    auto other_decl = map.elements.find(other);
    if (other_decl == map.elements.end()) return std::nullopt;
    spans.push_back(other_decl->second.decl);
  }
  for (const auto& r : model.relationships) {
    if (has(r.source.element) || has(r.target.element)) {
      auto source = map.relationships.find(r.id);
      if (source == map.relationships.end()) return std::nullopt;
      spans.push_back(source->second.decl);
      gone.push_back(r.id);
    }
  }
  // What is `in` a removed element and stays is not patched: the whole document is printed again.
  auto in_removed = [&](const std::vector<ElementId>& groups) {
    return std::any_of(groups.begin(), groups.end(), [&](const auto& g) { return has(g); });
  };
  for (const auto& e : model.elements)
    if (!has(e.id) && in_removed(e.member_of)) return std::nullopt;
  for (const auto& r : model.relationships)
    if (!has(r.source.element) && !has(r.target.element) && in_removed(r.member_of)) return std::nullopt;
  // A line on a removed line goes too, and what hangs from one stays, unattached: the whole
  // document is printed again.
  if (!gone.empty() && touches_lines_on(model, {gone.begin(), gone.end()})) return std::nullopt;
  // A scenario declared in a removed element goes with its declaration. Steps in the others that
  // name a removed element are not patched: the whole document is printed again.
  auto declared_in_removed = [&](const ElementId& s) {
    auto dot = s.rfind('.');
    return dot != std::string::npos && has(s.substr(0, dot));
  };
  for (const auto& s : model.scenarios) {
    if (declared_in_removed(s.id)) continue;
    for (const auto& p : sequence_participants(s.steps))
      if (has(p)) return std::nullopt;
  }
  std::vector<TextEdit> edits;
  for (const auto& view : model.views) {
    auto vs_it = map.views.find(view.id);
    if (vs_it == map.views.end()) return std::nullopt;
    const auto& vs = vs_it->second;
    if ((view.scope && has(*view.scope)) || (view.scenario && declared_in_removed(*view.scenario))) {
      spans.push_back(vs.decl);
      continue;
    }
    for (std::size_t i = 0; i < view.hints.size() && i < vs.hints.size(); ++i) {
      const auto& hint = view.hints[i];
      if (const RelationshipId* line = hint_line(hint)) {
        if (std::find(gone.begin(), gone.end(), *line) != gone.end()) spans.push_back(vs.hints[i]);
        continue;
      }
      if (hint_names_any(hint, ids)) spans.push_back(vs.hints[i]);
    }
    // Notes and boxes attached to a removed element go with it.
    for (std::size_t i = 0; i < view.decorations.size() && i < vs.decorations.size(); ++i) {
      const auto& d = view.decorations[i];
      bool named = (d.reference && has(*d.reference)) ||
                   std::any_of(d.around.begin(), d.around.end(), [&](const auto& e) { return has(e); });
      if (named) spans.push_back(vs.decorations[i]);
    }
    // Selectors: drop the token, or the whole statement when it was the last one.
    std::vector<std::pair<std::uint32_t, std::vector<const SelectorSource*>>> statements;
    for (const auto& sel : vs.selectors) {
      auto it = std::find_if(statements.begin(), statements.end(),
                             [&](const auto& s) { return s.first == sel.statement.from; });
      if (it == statements.end())
        statements.push_back({sel.statement.from, {&sel}});
      else
        it->second.push_back(&sel);
    }
    for (const auto& [_, sels] : statements) {
      std::vector<const SelectorSource*> doomed;
      for (const auto* s : sels)
        if (has(s->selector)) doomed.push_back(s);
      if (doomed.empty()) continue;
      if (doomed.size() == sels.size()) {
        // `include x` with x gone would turn into "include everything"; that needs a reprint.
        if (sels[0]->include) return std::nullopt;
        spans.push_back(sels[0]->statement);
      } else {
        for (const auto* s : doomed) edits.push_back(deletion(src, s->span));
      }
    }
  }
  // Style blocks that name a removed element or line go with it, as the operation removes them.
  std::vector<std::string> named = ids;
  // A line's name that an element left in place has too names that element: its block stays.
  for (const auto& rid : gone)
    if (!model.elements.contains(rid) || has(rid)) named.push_back(rid);
  for (const Span& block : rules_naming(parsed, named)) spans.push_back(block);
  std::vector<TextEdit> all;
  for (const auto& s : spans) all.push_back(deletion(src, s));
  for (auto& e : edits) all.push_back(std::move(e));
  return merge_edits(std::move(all));
}

/// Where the line break before `line_start` begins: its `\r\n` or `\n`.
std::size_t break_before(std::string_view src, std::size_t line_start) {
  std::size_t at = line_start - 1;
  return at > 0 && src[at - 1] == '\r' ? at - 1 : at;
}

/// The line comment that runs up to `line_break`, the end of its line, or null (comments are
/// the parse's, in source order).
const Comment* comment_ending_line(const std::vector<Comment>& comments, std::size_t line_break) {
  auto it = std::lower_bound(comments.begin(), comments.end(), line_break,
                             [](const Comment& c, std::size_t at) { return c.to < at; });
  return it != comments.end() && !it->block && it->from < line_break ? &*it : nullptr;
}

/// Whether `e` is a brace move: it joins a body's `{` to the line above (see clause_deletion).
bool is_brace_move(std::string_view src, const TextEdit& e) {
  return e.insert == " " && e.to < src.size() && src[e.to] == '{' && (src[e.from] == '\n' || src[e.from] == '\r');
}

/// Whether a clause span lies in one of `edits`' deletions or brace moves: the clause goes.
bool removed_by(std::string_view src, const std::vector<TextEdit>& edits, Span s) {
  return std::any_of(edits.begin(), edits.end(), [&](const TextEdit& e) {
    return (e.insert.empty() || is_brace_move(src, e)) && e.from <= s.from && s.to <= e.to;
  });
}

/// A deletion of one clause of a declaration and the blanks before it (or after it, when it
/// starts a line). A clause alone on its line goes with its line; when a body's `{` follows it,
/// the `{` moves up to the end of the line before (a brace move; settle_edits keeps it on its own
/// line when a comment ends that line).
TextEdit clause_deletion(std::string_view src, Span span) {
  std::size_t from = span.from;
  while (from > 0 && (src[from - 1] == ' ' || src[from - 1] == '\t')) --from;
  if (from > 0 && src[from - 1] != '\n') return {u32(from), span.to, ""};
  std::size_t to = span.to;
  while (to < src.size() && (src[to] == ' ' || src[to] == '\t' || src[to] == '\r')) ++to;
  if (to == src.size() || src[to] == '\n') return {u32(from), u32(std::min(to + 1, src.size())), ""};
  if (src[to] == '{' && from > 0) return {u32(break_before(src, from)), u32(to), " "};
  return {span.from, u32(to), ""};
}

/// Removing every member line above a body's `{` joins the `{` to the line above them all: a
/// deletion of a whole member line and a later edit that moves the `{` up into that line become
/// one edit from the newline before the deleted line.
void join_brace_moves(std::string_view src, std::vector<TextEdit>& edits) {
  for (bool changed = true; changed;) {
    changed = false;
    for (auto& brace : edits) {
      if (!is_brace_move(src, brace)) continue;
      for (auto& line : edits) {
        if (&line == &brace || !line.insert.empty() || line.from == 0 || line.from == line.to) continue;
        if (!(line.from <= brace.from && brace.from < line.to) || src[line.from - 1] != '\n') continue;
        brace.from = u32(break_before(src, line.from));
        line = {line.from, line.from, ""};  // emptied, and dropped below
        changed = true;
      }
    }
  }
  std::erase_if(edits, [](const TextEdit& e) { return e.from == e.to && e.insert.empty(); });
}

/// Makes a declaration's edits disjoint, as an editor transaction needs them: brace moves take
/// the member lines deleted above them, and an insertion where an edit starts goes into it,
/// before its text. A `{` that would move onto a line a comment ends stays on a line of its own,
/// at `indent` (the declaration's).
void settle_edits(std::string_view src, const std::vector<Comment>& comments, std::string_view indent,
                  std::vector<TextEdit>& edits) {
  join_brace_moves(src, edits);
  for (auto& e : edits) {
    if (!is_brace_move(src, e) || !comment_ending_line(comments, e.from)) continue;
    std::size_t next_line = src.find('\n', e.from) + 1;  // a brace move starts at a line break
    e = {u32(next_line), e.to, std::string(indent)};
  }
  for (auto& ins : edits) {
    if (ins.from != ins.to || ins.insert.empty()) continue;
    for (auto& e : edits) {
      if (&e == &ins || e.from == e.to || e.from != ins.from) continue;
      e.insert = ins.insert + e.insert;
      ins.insert.clear();
      break;
    }
  }
  std::erase_if(edits, [](const TextEdit& e) { return e.from == e.to && e.insert.empty(); });
}

/// What a declaration's clauses say: the parts of an element or a relationship the clause edits
/// below work on. Relationships have no shape or description.
struct ClauseValues {
  std::vector<std::string> classifiers;
  std::optional<std::string> shape;
  std::optional<std::string> description;
  std::optional<Style> style;
  std::vector<std::string> tags;
  Properties properties;
  std::vector<Compartment> compartments;
  /// The id of the element an element is attached to (or `\1` and a line's name), and how its
  /// clause is written.
  std::optional<std::string> on;
  std::string on_text;
  /// The whole `in a b` clause of an element or a relationship.
  std::optional<std::string> in;
  /// The facts, and where element values are written from (print_fact).
  Facts facts;
  const Model* model = nullptr;
  std::string scope;
};

ClauseValues clause_values(const Element& e, const Model& model) {
  return {.classifiers = e.classifiers,
          .shape = e.shape,
          .description = e.description,
          .style = e.style,
          .tags = e.tags,
          .properties = e.properties,
          .compartments = e.compartments,
          // A line's name is marked apart from an element's id, so moving from one to the other
          // rewrites the clause.
          .on = e.on ? e.on : e.on_relationship ? std::optional<std::string>('\1' + *e.on_relationship) : std::nullopt,
          .on_text = e.on ? "on " + name_in_scope(model, scope_prefixes(e.parent.value_or("")), *e.on, NameUse::Reference)
                     : e.on_relationship ? "on " + *e.on_relationship
                                         : std::string(),
          .in = print_in(e.member_of, &model, e.parent ? std::string_view(*e.parent) : std::string_view()),
          .facts = e.facts,
          .model = &model,
          .scope = e.parent.value_or("")};
}

ClauseValues clause_values(const Relationship& r) {
  return {.classifiers = r.classifiers,
          .shape = std::nullopt,
          .description = std::nullopt,
          .style = r.style,
          .tags = r.tags,
          .properties = r.properties,
          .compartments = {},
          .on = std::nullopt,
          .on_text = {},
          .in = print_in(r.member_of),
          .facts = r.facts,
          .model = nullptr,
          .scope = {}};
}

/// Edits that turn a declaration's clauses from `before`'s into `after`'s: changed clauses are
/// rewritten in place, removed ones deleted, and new ones added to `appended` (the caller puts it
/// after the last clause), so the rest of the line (comments, the order the person wrote things
/// in, a body) stays as it was. `indent` is the declaration line's, for a description that spans
/// lines.
void clause_edits(std::string_view src, const std::vector<ClauseSource>& clauses, const ClauseValues& before,
                  const ClauseValues& after, std::vector<TextEdit>& edits, std::string& appended,
                  std::string_view indent, std::string* appended_members = nullptr) {
  using K = ClauseSource::Kind;
  // A compartment's lines are the Member clauses with its word.
  auto clauses_of = [&](K kind, std::string_view compartment = {}) {
    std::vector<const ClauseSource*> out;
    for (const auto& c : clauses)
      if (c.kind == kind && c.compartment == compartment) out.push_back(&c);
    return out;
  };

  // Single-valued clauses: the last one wins, so it is the one rewritten.
  auto single = [&](K kind, const std::optional<std::string>& was, const std::optional<std::string>& now,
                    const std::string& clause) {
    if (was == now) return;
    auto existing = clauses_of(kind);
    if (!now) {
      for (const auto* c : existing) edits.push_back(clause_deletion(src, c->span));
    } else if (!existing.empty()) {
      edits.push_back({existing.back()->span.from, existing.back()->span.to, clause});
    } else {
      appended += " " + clause;
    }
  };
  // Lists keep their order: entries still there in the same order stay, the rest are deleted, and
  // the new ones go at the end. With `in_place`, a list of the same length has its changed entries
  // rewritten where they are, as a single-valued clause would be.
  auto list = [&](K kind, const std::vector<std::string>& was, const std::vector<std::string>& now,
                  std::string_view keyword, bool in_place, std::string_view before_new = " ") {
    if (was == now) return;
    auto existing = clauses_of(kind, kind == K::Member ? keyword : std::string_view{});
    if (in_place && existing.size() == now.size()) {
      for (std::size_t i = 0; i < now.size(); ++i)
        if (existing[i]->key != now[i])
          edits.push_back({existing[i]->span.from, existing[i]->span.to, std::string(keyword) + " " + quote(now[i])});
      return;
    }
    std::size_t next = 0;
    for (const auto* c : existing) {
      if (next < now.size() && c->key == now[next])
        ++next;
      else
        edits.push_back(clause_deletion(src, c->span));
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
    std::optional<std::string> was = before.style ? std::optional(print_style_text(*before.style)) : std::nullopt;
    std::optional<std::string> now = after.style ? std::optional(print_style_text(*after.style)) : std::nullopt;
    single(K::Style, was, now, now ? "style " + quote(*now) : "");
  }

  list(K::Tag, before.tags, after.tags, "tag", false);
  single(K::On, before.on, after.on, after.on_text);

  // Properties by key.
  if (!(before.properties == after.properties)) {
    for (const auto* c : clauses_of(K::Prop)) {
      const std::string* now = after.properties.find(c->key);
      if (!now)
        edits.push_back(clause_deletion(src, c->span));
      else if (const std::string* was = before.properties.find(c->key); !was || *was != *now)
        edits.push_back({c->span.from, c->span.to, "prop " + quote(c->key) + " " + quote(*now)});
    }
    for (const auto& [k, v] : after.properties)
      if (!before.properties.find(k)) appended += " prop " + quote(k) + " " + quote(v);
  }

  // Facts by name: a changed fact's clauses are rewritten where they are, one for each value,
  // the clauses it no longer needs deleted and the values it gains added at the end, or before an
  // `in` already written: its list of groups would go on to them.
  std::string fact_appended;
  if (before.facts != after.facts) {
    std::vector<std::string_view> names;
    for (const auto* facts : {&before.facts, &after.facts})
      for (const auto& f : *facts)
        if (std::find(names.begin(), names.end(), f.name) == names.end()) names.push_back(f.name);
    for (std::string_view name : names) {
      const Fact* was = find_fact(before.facts, name);
      const Fact* now = find_fact(after.facts, name);
      if (was && now && *was == *now) continue;
      std::vector<const ClauseSource*> existing;
      for (const auto& c : clauses)
        if (c.kind == K::Fact && c.key == name) existing.push_back(&c);
      std::vector<std::string> texts;
      if (now)
        for (const auto& v : now->values) {
          Fact one{now->name, {v}, now->value_kind};
          texts.push_back(print_fact(one, after.model, after.scope).substr(1));
        }
      std::size_t i = 0;
      for (; i < existing.size() && i < texts.size(); ++i) {
        const Span& at = existing[i]->span;
        if (src.substr(at.from, at.to - at.from) != texts[i]) edits.push_back({at.from, at.to, texts[i]});
      }
      for (std::size_t j = i; j < existing.size(); ++j) edits.push_back(clause_deletion(src, existing[j]->span));
      for (; i < texts.size(); ++i) fact_appended += " " + texts[i];
    }
  }

  bool in_written = false;
  if (!fact_appended.empty()) {
    const auto existing_in = clauses_of(K::In);
    // An `in` written on an end's line ends that end's facts: a line's fact goes on the head.
    const bool after_an_end = std::ranges::any_of(clauses, [&](const ClauseSource& c) {
      return (c.kind == K::SourceEnd || c.kind == K::TargetEnd) && !existing_in.empty() &&
             c.span.from < existing_in.front()->span.from;
    });
    if (!existing_in.empty() && after.in && !after_an_end) {
      // The new facts go where the first `in` starts, which stays; one `in` that changes is
      // rewritten in the same edit.
      const Span& at = existing_in.front()->span;
      std::string facts = fact_appended.substr(1) + " ";
      if (before.in != after.in && existing_in.size() == 1) {
        edits.push_back({at.from, at.to, facts + *after.in});
        in_written = true;
      } else {
        edits.push_back({at.from, at.from, std::move(facts)});
      }
    } else {
      appended += fact_appended;
    }
  }
  if (!in_written) single(K::In, before.in, after.in, after.in.value_or(""));

  // New compartment lines go one to a line under the head, as the printer writes them.
  if (before.compartments == after.compartments) return;
  std::string member_line = "\n" + std::string(indent) + std::string(kBodyIndent);
  // They go after the last member, where the caller puts `appended_members`.
  std::string head_clauses = std::exchange(appended, std::string());
  static const std::vector<std::string> kNoLines;
  auto lines_in = [](const ClauseValues& v, std::string_view name) -> const std::vector<std::string>& {
    for (const auto& c : v.compartments)
      if (c.name == name) return c.lines;
    return kNoLines;
  };
  // The compartments as they were, then the new ones, in the order `after` has them.
  std::vector<std::string_view> names;
  for (const auto* v : {&before, &after})
    for (const auto& c : v->compartments)
      if (std::find(names.begin(), names.end(), c.name) == names.end()) names.push_back(c.name);
  for (std::string_view name : names)
    list(K::Member, lines_in(before, name), lines_in(after, name), name, true, member_line);
  if (appended_members) *appended_members += std::exchange(appended, std::string());
  appended = head_clauses + appended;
}

/// Edits that turn an element's declaration into `after`'s, clause by clause (see clause_edits).
Plan plan_update_element(std::string_view src, const ParseResult& parsed, const Element& after) {
  auto found = parsed.source_map.elements.find(after.id);
  const Element* before = parsed.model.elements.find(after.id);
  if (found == parsed.source_map.elements.end() || !before) return std::nullopt;
  const ElementSource& es = found->second;
  std::vector<TextEdit> edits;
  std::string appended;

  // Kind and name. A new label goes right after the kind, in the same edit.
  std::string kind_text = after.kind != before->kind ? after.kind : std::string();
  if (after.name != before->name && es.label) {
    edits.push_back({es.label->from, es.label->to, quote(after.name)});
  } else if (after.name != before->name) {
    if (kind_text.empty()) kind_text = before->kind;
    kind_text += " " + quote(after.name);
  }
  if (!kind_text.empty()) {
    std::string_view written = src.substr(es.kind.from, es.kind.to - es.kind.from);
    if (kind_text != written) edits.push_back({es.kind.from, es.kind.to, kind_text});
  }

  std::string appended_members;
  clause_edits(src, es.clauses, clause_values(*before, parsed.model), clause_values(after, parsed.model), edits,
               appended, indent_of(src, es.kind.from), &appended_members);

  // New clauses go after the head's last clause, and new members after the last member that
  // stays, as the printer writes them: members one to a line under the head.
  std::uint32_t head_end = es.label ? std::max(es.kind.to, es.label->to) : es.kind.to;
  std::uint32_t members_end = head_end;
  for (const auto& c : es.clauses) {
    bool member = c.kind == ClauseSource::Kind::Member;
    if (removed_by(src, edits, c.span)) continue;
    (member ? members_end : head_end) = std::max(member ? members_end : head_end, c.span.to);
  }
  members_end = std::max(members_end, head_end);
  // A comment that ends the line, right after the last member, stays on it: a new member line
  // goes after it.
  std::size_t le = line_end(src, members_end);
  if (le > members_end && src[le - 1] == '\r') --le;
  if (const Comment* c = comment_ending_line(parsed.tree.comments, le);
      c && c->from >= members_end && trim(src.substr(members_end, c->from - members_end)).empty())
    members_end = u32(le);
  if (members_end == head_end) {
    appended += appended_members;
    appended_members.clear();
  }
  if (!appended.empty()) edits.push_back({head_end, head_end, appended});
  if (!appended_members.empty()) edits.push_back({members_end, members_end, appended_members});
  settle_edits(src, parsed.tree.comments, indent_of(src, es.kind.from), edits);
  return merge_edits(std::move(edits));
}

// ── Styles and themes ──

/// Deletes a top-level statement with its lines, and one of the blank lines around it when it
/// sat between two, so the statements around it keep one blank line apart.
TextEdit statement_deletion(std::string_view src, Span span) {
  TextEdit e = deletion(src, span);
  bool whole_lines = (e.from == 0 || src[e.from - 1] == '\n') && (e.to == src.size() || src[e.to - 1] == '\n');
  if (!whole_lines || e.from == e.to) return e;
  bool blank_before = e.from == 0 || (e.from >= 2 && src[e.from - 2] == '\n');
  bool blank_after = e.to == src.size() || src[e.to] == '\n';
  if (blank_before && blank_after) {
    if (e.to < src.size())
      ++e.to;
    else if (e.from > 0)
      --e.from;
  }
  return e;
}

/// What a top-level statement is: `use`, `theme` (a theme statement), `themedef` (a declaration),
/// `kind`, `style`, `model` or `view`.
std::string_view statement_kind(std::string_view src, Span span) {
  auto text = src.substr(span.from, span.to - span.from);
  for (std::string_view kw : {"use", "kind", "style", "model", "view"})
    if (text.substr(0, kw.size()) == kw) return kw;
  if (text.substr(0, 5) == "theme") return !text.empty() && text.back() == '}' ? "themedef" : "theme";
  return "";
}

/// Inserts a top-level statement on its own, a blank line apart from its neighbours: after
/// `after`'s line when given, else before the first statement of one of the `before` kinds (and
/// the comment lines right above it), else at the end of the file.
TextEdit insert_statement(std::string_view src, const SourceMap& map, const std::string& text,
                          std::optional<Span> after, std::initializer_list<std::string_view> before) {
  if (after) {
    auto at = u32(line_end(src, after->to));
    return {at, at, "\n\n" + text};
  }
  for (const auto& statement : map.statements) {
    auto kind = statement_kind(src, statement);
    if (std::find(before.begin(), before.end(), kind) == before.end()) continue;
    std::size_t at = line_start(src, statement.from);
    if (!trim(src.substr(at, statement.from - at)).empty()) break;
    while (at > 0) {
      std::size_t prev = line_start(src, at - 1);
      auto line = trim(src.substr(prev, at - 1 - prev));
      if (line.substr(0, 2) != "//") break;
      at = prev;
    }
    return {u32(at), u32(at), text + "\n\n"};
  }
  auto trimmed = trim_end(src);
  if (trimmed.empty()) return {0, u32(src.size()), text + "\n"};
  return {u32(trimmed.size()), u32(src.size()), "\n\n" + text + "\n"};
}

/// Inserts a statement before the one at `next`, on its own line. `blank` separates them by an
/// empty line.
Plan insert_before(std::string_view src, Span next, const std::string& text, bool blank) {
  std::size_t ls = line_start(src, next.from);
  if (!trim(src.substr(ls, next.from - ls)).empty()) return std::nullopt;
  return std::vector<TextEdit>{{u32(ls), u32(ls), text + (blank ? "\n\n" : "\n")}};
}

/// Whether two statements are written with an empty line between them.
bool blank_between(std::string_view src, Span a, Span b) {
  auto gap = src.substr(a.to, b.from > a.to ? b.from - a.to : 0);
  return gap.find("\n\n") != std::string_view::npos || gap.find("\n \n") != std::string_view::npos ||
         std::count(gap.begin(), gap.end(), '\n') >= 2;
}

/// Where a new item of a run of top-level statements (style blocks, theme declarations) goes, at
/// `index` among `existing`; nothing when the run is empty.
std::optional<Plan> insert_in_run(std::string_view src, const std::vector<Span>& existing, std::size_t index,
                                  const std::string& text) {
  if (existing.empty()) return std::nullopt;
  std::size_t at = std::min(index, existing.size());
  bool blank = existing.size() < 2 || blank_between(src, existing[0], existing[1]);
  if (at < existing.size()) return insert_before(src, existing[at], text, blank);
  auto end = u32(line_end(src, existing.back().to));
  return Plan{std::vector<TextEdit>{{end, end, (blank ? "\n\n" : "\n") + text}}};
}

/// Appends `key value` entries (or `node` blocks) to a body: one per line in a multi-line body,
/// side by side in a one-line one. An empty `{}` alone at the end of its line has no layout of its
/// own to keep: its entries go one per line, as the printer writes a block.
TextEdit append_entries(std::string_view src, Span body, const std::vector<std::string>& lines) {
  auto inside = src.substr(body.from, body.to - body.from);
  // Only a written `{…}` is a block whose layout can be kept or replaced.
  const bool closed = inside.size() >= 2 && inside.front() == '{' && inside.back() == '}';
  const bool empty = closed && inside.find('\n') == std::string_view::npos &&
                     trim(inside.substr(1, inside.size() - 2)).empty() &&
                     blank_or_comment(src.substr(body.to, line_end(src, body.to) - body.to));
  if (empty) {
    const std::string indent = indent_of(src, body.from) + std::string(kBodyIndent);
    std::string out = "{\n";
    for (const auto& entry : lines)
      for (const auto& line : split_lines(entry)) out += (line.empty() ? "" : indent) + line + "\n";
    return {body.from, body.to, out + indent_of(src, body.from) + "}"};
  }
  // A body the parser recovered without its `}` has none to insert before: the entries go after it.
  if (!closed) return {body.to, body.to, " " + join(lines, " ")};
  bool multi = inside.find('\n') != std::string_view::npos ||
               std::any_of(lines.begin(), lines.end(), [](const auto& l) { return l.find('\n') != std::string::npos; });
  return insert_into_body(src, body, join(lines, multi ? "\n" : " "));
}

/// Edits that turn a body's `key value` entries from `before` into `after`: a changed value is
/// rewritten where it is written (the last entry of a key, which wins), a dropped key's entries
/// are deleted, and new keys are returned in `added` for the caller to append.
void patch_entries(std::string_view src, const std::vector<EntrySource>& entries, const Style& before,
                   const Style& after, std::vector<TextEdit>& edits, std::vector<std::string>& added) {
  for (std::size_t i = 0; i < entries.size(); ++i) {
    const auto& entry = entries[i];
    const std::string* now = after.find(entry.key);
    if (!now) {
      edits.push_back(deletion(src, entry.span));
      continue;
    }
    bool last = std::none_of(entries.begin() + static_cast<std::ptrdiff_t>(i) + 1, entries.end(),
                             [&](const EntrySource& e) { return e.key == entry.key; });
    const std::string* was = before.find(entry.key);
    if (last && (!was || *was != *now)) edits.push_back({entry.span.from, entry.span.to, print_style_entry(entry.key, *now)});
  }
  for (const auto& [k, v] : after)
    if (std::none_of(entries.begin(), entries.end(), [&](const EntrySource& e) { return e.key == k; }))
      added.push_back(print_style_entry(k, v));
}

std::vector<Span> decls(const std::vector<StyleSource>& styles) {
  std::vector<Span> out;
  for (const auto& s : styles) out.push_back(s.decl);
  return out;
}

std::vector<Span> decls(const std::vector<ThemeSource>& themes) {
  std::vector<Span> out;
  for (const auto& t : themes) out.push_back(t.decl);
  return out;
}

/// The last `use` statement, the anchor for statements that come after the uses.
std::optional<Span> last_use(const SourceMap& map) {
  std::optional<Span> out;
  for (const auto& [_, s] : map.libraries)
    if (!out || s.from > out->from) out = s;
  return out;
}

Plan plan_add_style(std::string_view src, const ParseResult& parsed, const StyleRule& rule, std::optional<std::size_t> index) {
  const auto& map = parsed.source_map;
  if (map.styles.size() != parsed.model.styles.size()) return std::nullopt;
  std::string text = print_style_rule(rule);
  if (auto run = insert_in_run(src, decls(map.styles), index.value_or(map.styles.size()), text)) return *run;
  // Styles come after the kinds they may name, as the printer writes them.
  std::optional<Span> after;
  if (!map.kinds.empty()) after = map.kinds.back().decl;
  if (!after) after = map.theme;
  if (!after && !map.themes.empty()) after = map.themes.back().decl;
  if (!after) after = last_use(map);
  return std::vector<TextEdit>{insert_statement(src, map, text, after, {"model", "view"})};
}

Plan plan_update_style(std::string_view src, const ParseResult& parsed, std::size_t index, const StyleRule& rule) {
  const auto& map = parsed.source_map;
  if (map.styles.size() != parsed.model.styles.size() || index >= map.styles.size()) return std::nullopt;
  const StyleSource& ss = map.styles[index];
  const StyleRule& before = parsed.model.styles[index];
  std::vector<TextEdit> edits;
  if (before.target != rule.target || before.kind != rule.kind || before.tag != rule.tag)
    edits.push_back({ss.selector.from, ss.selector.to, print_style_selector(rule)});
  std::vector<std::string> added;
  patch_entries(src, ss.entries, before.style, rule.style, edits, added);
  if (!added.empty()) edits.push_back(append_entries(src, ss.body, added));
  return merge_edits(std::move(edits));
}

Plan plan_set_theme(std::string_view src, const ParseResult& parsed, const op::SetTheme& o) {
  const auto& map = parsed.source_map;
  std::optional<Span> written;
  if (o.view) {
    auto v = map.views.find(*o.view);
    if (v == map.views.end()) return std::nullopt;
    written = v->second.theme;
    if (!written) {
      if (!o.theme) return std::vector<TextEdit>{};
      return std::vector<TextEdit>{insert_into_body(src, v->second.body, "theme " + *o.theme)};
    }
  } else {
    written = map.theme;
    if (!written) {
      if (!o.theme) return std::vector<TextEdit>{};
      std::optional<Span> after;
      if (!map.themes.empty()) after = map.themes.back().decl;
      if (!after) after = last_use(map);
      return std::vector<TextEdit>{insert_statement(src, map, "theme " + *o.theme, after, {"kind", "style", "model", "view"})};
    }
  }
  if (!o.theme) return std::vector<TextEdit>{o.view ? deletion(src, *written) : statement_deletion(src, *written)};
  return std::vector<TextEdit>{{written->from, written->to, "theme " + *o.theme}};
}

Plan plan_set_notation(std::string_view src, const ParseResult& parsed, const op::SetNotation& o) {
  auto v = parsed.source_map.views.find(o.view);
  if (v == parsed.source_map.views.end()) return std::nullopt;
  const std::optional<Span>& written = v->second.notation;
  if (!written) {
    if (!o.notation) return std::vector<TextEdit>{};
    return std::vector<TextEdit>{insert_into_body(src, v->second.body, "notation " + *o.notation)};
  }
  if (!o.notation) return std::vector<TextEdit>{deletion(src, *written)};
  return std::vector<TextEdit>{{written->from, written->to, "notation " + *o.notation}};
}

std::optional<std::size_t> theme_index(const ParseResult& parsed, std::string_view name) {
  if (parsed.source_map.themes.size() != parsed.model.themes.size()) return std::nullopt;
  const auto& themes = parsed.model.themes;
  for (std::size_t i = 0; i < themes.size(); ++i)
    if (themes[i].name == name) return i;
  return std::nullopt;
}

Plan plan_add_theme(std::string_view src, const ParseResult& parsed, const ThemeDef& theme, std::optional<std::size_t> index) {
  const auto& map = parsed.source_map;
  if (map.themes.size() != parsed.model.themes.size()) return std::nullopt;
  std::string text = print_theme_def(theme);
  if (auto run = insert_in_run(src, decls(map.themes), index.value_or(map.themes.size()), text)) return *run;
  return std::vector<TextEdit>{insert_statement(src, map, text, last_use(map), {"theme", "kind", "style", "model", "view"})};
}

Plan plan_update_theme(std::string_view src, const ParseResult& parsed, const ThemeDef& after) {
  auto index = theme_index(parsed, after.name);
  if (!index) return std::nullopt;
  const ThemeSource& ts = parsed.source_map.themes[*index];
  const ThemeDef& before = parsed.model.themes[*index];
  std::vector<TextEdit> edits;
  if (before.base != after.base) {
    if (!after.base)
      edits.push_back(clause_deletion(src, *ts.base));
    else if (ts.base)
      edits.push_back({ts.base->from, ts.base->to, "extends " + *after.base});
    else
      edits.push_back({ts.name.to, ts.name.to, " extends " + *after.base});
  }
  std::vector<std::string> added;
  patch_entries(src, ts.entries, before.values, after.values, edits, added);

  // Its rules: a rule whose selector is in both lists, in the same order, stays where it is and
  // has its entries patched, so editing or removing one rule leaves the others as written. Between
  // two such rules, the old ones left over are rewritten in place (a changed selector) or deleted,
  // and new ones are written before the next rule that stays, or at the end.
  if (ts.rules.size() != before.rules.size()) return std::nullopt;
  auto same_selector = [](const StyleRule& a, const StyleRule& b) {
    return a.target == b.target && a.kind == b.kind && a.tag == b.tag;
  };
  auto patch_rule = [&](std::size_t i, const StyleRule& now) {
    const StyleRule& was = before.rules[i];
    const StyleSource& block = ts.rules[i];
    if (!same_selector(was, now)) edits.push_back({block.selector.from, block.selector.to, print_style_selector(now)});
    std::vector<std::string> rule_added;
    patch_entries(src, block.entries, was.style, now.style, edits, rule_added);
    if (!rule_added.empty()) edits.push_back(append_entries(src, block.body, rule_added));
  };
  std::size_t next_before = 0;  // the first old rule not yet kept, rewritten or deleted
  std::vector<const StyleRule*> pending;  // new rules since the last kept one
  // Settles the old rules before `stop` and the new ones pending: pairs rewritten in place, the
  // rest deleted or inserted before the rule at `stop` (appended when it is the end).
  auto settle = [&](std::size_t stop) -> bool {
    std::size_t k = 0;
    for (; next_before < stop && k < pending.size(); ++next_before, ++k) patch_rule(next_before, *pending[k]);
    for (; next_before < stop; ++next_before) edits.push_back(deletion(src, ts.rules[next_before].decl));
    if (k == pending.size()) {
      pending.clear();
      return true;
    }
    std::vector<std::string> rest;
    for (; k < pending.size(); ++k) rest.push_back(print_style_rule(*pending[k]));
    pending.clear();
    if (stop == before.rules.size()) {
      added.insert(added.end(), rest.begin(), rest.end());
      return true;
    }
    const Span& next = ts.rules[stop].decl;
    std::size_t ls = line_start(src, next.from);
    if (!trim(src.substr(ls, next.from - ls)).empty()) return false;  // a one-line body
    std::string indent = indent_of(src, next.from);
    std::string text;
    for (const auto& rule : rest)
      for (const auto& line : split_lines(rule)) text += (line.empty() ? "" : indent) + line + "\n";
    edits.push_back({u32(ls), u32(ls), std::move(text)});
    return true;
  };
  for (const StyleRule& now : after.rules) {
    std::size_t i = next_before;
    while (i < before.rules.size() && !same_selector(before.rules[i], now)) ++i;
    if (i == before.rules.size()) {
      pending.push_back(&now);
      continue;
    }
    if (!settle(i)) return std::nullopt;
    patch_rule(i, now);
    next_before = i + 1;
  }
  if (!settle(before.rules.size())) return std::nullopt;
  if (!added.empty()) edits.push_back(append_entries(src, ts.body, added));
  return merge_edits(std::move(edits));
}

/// The text of a hint that replaces `before`, written as `src[span]`. When both pin or route the
/// same thing, the head is kept as written (`pin db` in a scoped view, a route by name or by its
/// ends, which `route_ref` spans) and only the coordinates after it are new.
std::string replacement_hint(std::string_view src, Span span, const LayoutHint& before, const LayoutHint& after,
                             const Model& model, std::optional<Span> route_ref = std::nullopt) {
  const auto* route_before = std::get_if<RouteHint>(&before);
  const auto* route_after = std::get_if<RouteHint>(&after);
  if (route_before && route_after && route_before->relationship == route_after->relationship) {
    // The coordinates after the line's name, printed for a stand-in name: no line is looked up.
    RouteHint coordinates = *route_after;
    coordinates.relationship = "x";
    const std::string tail = print_hint(coordinates, model).substr(std::string_view("route x").size());
    if (route_ref && route_ref->from >= span.from && route_ref->to <= span.to)
      return std::string(src.substr(span.from, route_ref->to - span.from)) + tail;
    return "route " + route_reference(model, route_after->relationship) + tail;
  }
  // A connector for the same line keeps the line as written; only its label is new.
  const auto* cut_before = std::get_if<ConnectorHint>(&before);
  const auto* cut_after = std::get_if<ConnectorHint>(&after);
  if (cut_before && cut_after && cut_before->relationship == cut_after->relationship && route_ref &&
      route_ref->from >= span.from && route_ref->to <= span.to)
    return "connector " + quote(cut_after->label) + " " +
           std::string(src.substr(route_ref->from, route_ref->to - route_ref->from)) +
           std::string(src.substr(route_ref->to, span.to - route_ref->to));
  std::string text = print_hint(after, model);
  std::string_view written = src.substr(span.from, span.to - span.from);
  // An `order` or an `align` rewritten (a drag reordered or took out one of its elements) keeps each
  // name it already had as written (`web` in a scoped view, not `shop.web`), and an `align` its axis
  // word; a name it did not have is printed.
  auto names_of = [](const LayoutHint& h) -> const std::vector<ElementId>* {
    if (const auto* o = std::get_if<OrderHint>(&h)) return &o->elements;
    if (const auto* a = std::get_if<AlignHint>(&h)) return &a->elements;
    return nullptr;
  };
  const auto* names_before = names_of(before);
  const auto* names_after = names_of(after);
  const bool same_list = names_before && names_after && before.index() == after.index() &&
                         (!std::holds_alternative<AlignHint>(before) ||
                          std::get<AlignHint>(before).axis == std::get<AlignHint>(after).axis);
  if (same_list) {
    const std::size_t keyword = written.find_first_of(" \t");
    if (keyword == std::string_view::npos) return text;
    // The words after the keyword, each with where it ends, up to a comment or the line's end.
    std::vector<std::pair<std::string_view, std::size_t>> words;
    for (std::size_t i = keyword; i < written.size();) {
      i = written.find_first_not_of(" \t", i);
      if (i == std::string_view::npos || written[i] == '/' || written[i] == '\n') break;
      const std::size_t end = std::min(written.find_first_of(" \t\n", i), written.size());
      words.emplace_back(written.substr(i, end - i), end);
      i = end;
    }
    if (std::holds_alternative<AlignHint>(before) && !words.empty() &&
        (words.back().first == "horizontally" || words.back().first == "vertically"))
      words.pop_back();
    // A name written with blanks round its dot or colon is not one word: printed afresh.
    auto split = [](std::string_view w) {
      return w.front() == '.' || w.back() == '.' || w.front() == ':' || w.back() == ':';
    };
    if (words.empty() || words.size() != names_before->size() ||
        std::ranges::any_of(words, [&](const auto& w) { return split(w.first); }))
      return text;
    std::string out(written.substr(0, keyword));
    for (const auto& id : *names_after) {
      auto at = std::ranges::find(*names_before, id);
      out += ' ';
      if (at != names_before->end())
        out += words[static_cast<std::size_t>(at - names_before->begin())].first;
      else
        out += id;
    }
    out += written.substr(words.back().second);
    return out;
  }
  // The element a `pin … at`, `size` or `rotate` is about, and its keyword.
  auto subject = [](const LayoutHint& h) -> std::optional<std::pair<std::string_view, std::string_view>> {
    if (const auto* p = std::get_if<PinAtHint>(&h)) return std::pair{std::string_view("pin"), std::string_view(p->element)};
    if (const auto* p = std::get_if<SizeHint>(&h)) return std::pair{std::string_view("size"), std::string_view(p->element)};
    if (const auto* p = std::get_if<RotateHint>(&h))
      return std::pair{std::string_view("rotate"), std::string_view(p->element)};
    if (const auto* p = std::get_if<DirectionHint>(&h))
      return std::pair{std::string_view("layout of"), std::string_view(p->element)};
    return std::nullopt;
  };
  auto subject_before = subject(before);
  auto subject_after = subject(after);
  if (!(subject_before && subject_after && *subject_before == *subject_after)) return text;
  std::size_t printed_head = subject_after->first.size() + 1 + subject_after->second.size();
  // The written head: the keyword's words, each after blanks, then the subject's name.
  const auto words = static_cast<std::size_t>(std::count(subject_after->first.begin(), subject_after->first.end(), ' ')) + 1;
  std::size_t i = 0;
  for (std::size_t w = 0; w <= words; ++w) {
    while (i < written.size() && (written[i] == ' ' || written[i] == '\t')) ++i;
    while (i < written.size() && written[i] != ' ' && written[i] != '\t' && written[i] != '\n') ++i;
  }
  return std::string(written.substr(0, i)) + text.substr(printed_head);
}

bool renumber_routes_by_ends(const ParseResult& parsed, const Relationship* changed, std::string_view removed,
                             std::vector<TextEdit>& edits);

/// Edits that turn a relationship's declaration into `after`'s: the arrow and the label where
/// they are written, the clauses as for elements (see clause_edits).
Plan plan_update_relationship(std::string_view src, const ParseResult& parsed, const Relationship& after) {
  auto found = parsed.source_map.relationships.find(after.id);
  const Relationship* before = parsed.model.relationships.find(after.id);
  if (found == parsed.source_map.relationships.end() || !before) return std::nullopt;
  const RelationshipSource& rs = found->second;
  std::vector<TextEdit> edits;
  std::string appended;

  if (after.kind != before->kind || after.bidirectional != before->bidirectional)
    edits.push_back({rs.arrow.from, rs.arrow.to, print_arrow(after)});

  // A new label goes right after the target, before the clauses.
  std::string new_label;
  if (after.label != before->label) {
    if (!after.label)
      edits.push_back({rs.target.to, rs.label->to, ""});
    else if (rs.label)
      edits.push_back({rs.label->from, rs.label->to, quote(*after.label)});
    else
      new_label = " " + quote(*after.label);
  }

  clause_edits(src, rs.clauses, clause_values(*before), clause_values(after), edits, appended,
               {});  // relationships have no description

  // The ends: a changed one is rewritten where it is written, a new one goes on a line of its
  // own under the head, as the printer writes them, a source before a target. The old
  // `multiplicity "…" "…"` goes once an end changes, so both ends are written then: an unchanged
  // one may be said only by that clause.
  using K = ClauseSource::Kind;
  std::string new_ends;
  const std::string indent = indent_of(src, rs.decl.from);
  const std::string end_indent = indent + std::string(kBodyIndent);
  // The old clause with both ends' values; one with fewer is the reader's to fix (its error asks
  // which end), so it stays.
  const bool old_spelling =
      std::ranges::any_of(rs.clauses, [](const ClauseSource& c) { return c.kind == K::Multiplicity && c.key == "2"; });
  const bool ends_changed = before->source_end != after.source_end || before->target_end != after.target_end;
  const ClauseSource* target_clause = nullptr;
  std::optional<std::string> new_source;
  for (const auto& c : rs.clauses)
    if (c.kind == K::TargetEnd) target_clause = &c;
  for (const auto& [kind, word, was_end, now_end] :
       {std::tuple{K::SourceEnd, "source", &before->source_end, &after.source_end},
        std::tuple{K::TargetEnd, "target", &before->target_end, &after.target_end}}) {
    if (*was_end == *now_end && !(old_spelling && ends_changed)) continue;
    auto now = print_end(word, *now_end);
    std::vector<const ClauseSource*> existing;
    for (const auto& c : rs.clauses)
      if (c.kind == kind) existing.push_back(&c);
    for (std::size_t i = 0; i < existing.size(); ++i) {
      if (now && i + 1 == existing.size())
        edits.push_back({existing[i]->span.from, existing[i]->span.to, *now});
      else
        edits.push_back(clause_deletion(src, existing[i]->span));
    }
    if (!now || !existing.empty()) continue;
    if (kind == K::SourceEnd)
      new_source = *now;  // placed once the target's own edits are known
    else
      new_ends += "\n" + end_indent + *now;
  }
  // A new source goes above a target that stays and starts its line, else before a new target.
  if (new_source) {
    if (target_clause && !removed_by(src, edits, target_clause->span) &&
        trim(src.substr(line_start(src, target_clause->span.from),
                        target_clause->span.from - line_start(src, target_clause->span.from)))
            .empty())
      edits.push_back({target_clause->span.from, target_clause->span.from, *new_source + "\n" + end_indent});
    else
      new_ends = "\n" + end_indent + *new_source + new_ends;
  }
  if (ends_changed && old_spelling)
    for (const auto& c : rs.clauses)
      if (c.kind == K::Multiplicity && c.key == "2") edits.push_back(clause_deletion(src, c.span));

  // New clauses go after the last clause that stays, except an end's: an end's facts run to the
  // end of its line, so a new clause there would read as part of the end's line. New ends go
  // after every clause that stays.
  // A clause written after an end (an `in` on the end's line) is not the head's: new clauses go
  // on the head, before the first end.
  const std::uint32_t head = rs.label ? rs.label->to : rs.target.to;
  std::uint32_t end = head;
  std::uint32_t ends_at = head;
  std::uint32_t first_end = std::numeric_limits<std::uint32_t>::max();
  for (const auto& c : rs.clauses)
    if (c.kind == K::SourceEnd || c.kind == K::TargetEnd) first_end = std::min(first_end, c.span.from);
  for (const auto& c : rs.clauses) {
    if (removed_by(src, edits, c.span)) continue;
    ends_at = std::max(ends_at, c.span.to);
    if (c.kind != K::SourceEnd && c.kind != K::TargetEnd && c.span.from < first_end) end = std::max(end, c.span.to);
  }
  if (!new_label.empty() && end == rs.target.to) {
    appended = new_label + appended;
  } else if (!new_label.empty()) {
    edits.push_back({rs.target.to, rs.target.to, new_label});
  }
  // A comment that ends the line stays on it: a new end line goes after it.
  if (!new_ends.empty()) {
    std::size_t le = line_end(src, ends_at);
    if (le > ends_at && src[le - 1] == '\r') --le;
    if (const Comment* c = comment_ending_line(parsed.tree.comments, le);
        c && c->from >= ends_at && trim(src.substr(ends_at, c->from - ends_at)).empty())
      ends_at = u32(le);
  }
  if (ends_at == end) {
    appended += new_ends;
    new_ends.clear();
  }
  if (!appended.empty()) edits.push_back({end, end, appended});
  if (!new_ends.empty()) edits.push_back({ends_at, ends_at, new_ends});
  // A line made two-way or one-way counts for routes from its target, or no longer does.
  // An update cannot reconnect a line (the operation refuses new ends), so only the direction counts.
  if (after.bidirectional != before->bidirectional) {
    Relationship turned = *before;
    turned.bidirectional = after.bidirectional;
    if (!renumber_routes_by_ends(parsed, &turned, {}, edits)) return std::nullopt;
  }
  settle_edits(src, parsed.tree.comments, indent_of(src, rs.decl.from), edits);
  return merge_edits(std::move(edits));
}

/// What became of the ends of the lines a `rewrite_routes` renames.
enum class RouteEnds {
  Kept,    ///< the same ends, in the same order: a route by its ends still names its line
  Follow,  ///< the caller rewrites the ends where they are written, routes' included
};

/// Appends an edit for every `route` or `connector` that names a relationship `renamed` gives a new id. A
/// new id that is a name is written as the route's name. A route by its ends (`a -> b`) keeps
/// its ends while they still name the line; a route by a name that goes, its line's ends (when
/// they are kept). False when a route cannot be rewritten here, so the caller prints the document.
template <class Renames>
bool rewrite_routes(const ParseResult& parsed, const Renames& renamed,
                    std::vector<TextEdit>& edits, RouteEnds ends) {
  if (renamed.empty()) return true;
  for (const auto& [view_id, vs] : parsed.source_map.views) {
    const View* view = parsed.model.views.find(view_id);
    if (!view) continue;
    for (std::size_t i = 0; i < view->hints.size() && i < vs.hints.size(); ++i) {
      const RelationshipId* line = hint_line(view->hints[i]);
      if (!line) continue;
      auto it = renamed.find(*line);
      if (it == renamed.end() || it->second == *line) continue;
      auto ref = vs.routes.find(i);
      if (ref == vs.routes.end()) return false;
      const Span& written = ref->second.ref;
      const bool by_ends = ref->second.ends.has_value();
      if (is_identifier(it->second)) {
        if (!(by_ends && ends == RouteEnds::Follow)) edits.push_back({written.from, written.to, it->second});
      } else if (!by_ends) {
        const Relationship* named = parsed.model.relationships.find(*line);
        if (ends != RouteEnds::Kept || !named) return false;
        edits.push_back({written.from, written.to, route_ends(parsed.model, *named)});
      }
    }
  }
  return true;
}

/// Edits that give relationships new ids: the `name =` in front of each line (written, rewritten
/// or deleted; a derived id that only renumbers needs none) and the `route` hints that name them.
Plan plan_rename_relationships(const ParseResult& parsed, const op::RenameRelationships& o) {
  const auto& map = parsed.source_map;
  std::map<std::string, std::string, std::less<>> renamed;
  std::vector<TextEdit> edits;
  for (const auto& r : o.renames) {
    auto found = map.relationships.find(r.from);
    if (found == map.relationships.end()) return std::nullopt;
    const RelationshipSource& rs = found->second;
    renamed.emplace(r.from, r.to);
    bool named = is_identifier(r.to);
    if (rs.id && named) {
      edits.push_back({rs.id->from, rs.id->to, r.to});
    } else if (rs.id) {
      edits.push_back({rs.id->from, rs.source.from, ""});  // `name = ` up to the source
    } else if (named) {
      edits.push_back({rs.source.from, rs.source.from, r.to + " = "});
    }
  }
  if (!rewrite_routes(parsed, renamed, edits, RouteEnds::Kept)) return std::nullopt;
  // An end or an `on` that names a renamed line names it by its new name, which it can only
  // while the line has one.
  for (const auto& ref : map.references) {
    if (!ref.target.relationship) continue;
    auto it = renamed.find(*ref.target.relationship);
    if (it == renamed.end()) continue;
    if (!is_identifier(it->second) || ref.count != 1) return std::nullopt;
    const Span& part = map.parts(ref)[0];
    edits.push_back({part.from, part.to, it->second});
  }
  // A style block that names a renamed relationship follows it.
  const auto& rules = parsed.model.styles;
  for (std::size_t i = 0; i < rules.size() && i < map.styles.size(); ++i) {
    const auto& kind = rules[i].kind;
    if (!names_by_id(rules[i])) continue;
    auto it = renamed.find(*kind);
    if (it == renamed.end() || parsed.model.elements.contains(*kind) || kind_in_use(parsed.model, *kind)) continue;
    if (!map.styles[i].kind || !is_identifier(it->second)) return std::nullopt;
    edits.push_back({map.styles[i].kind->from, map.styles[i].kind->to, it->second});
  }
  return merge_edits(std::move(edits));
}

/// What a dotted reference written in `scope` names, resolved as the lowering does: from the
/// innermost scope outwards.
std::optional<Endpoint> resolve_reference(const Model& model, const std::vector<std::string>& path,
                                          const std::vector<std::string>& scope) {
  for (std::size_t i = scope.size() + 1; i-- > 0;) {
    std::vector<std::string> full(scope.begin(), scope.begin() + static_cast<std::ptrdiff_t>(i));
    full.insert(full.end(), path.begin(), path.end());
    std::string id = join(full, ".");
    if (model.elements.contains(id)) return Endpoint{std::move(id)};
  }
  return std::nullopt;
}

/// How a declaration in `scope` refers to `end`: the shortest tail of its dotted id
/// that resolves to it from there, so `api` inside `shop { … }` and `shop.api` outside it.
std::optional<std::string> reference_to(const Model& model, const std::vector<std::string>& scope,
                                        const Endpoint& end) {
  std::vector<std::string> parts = split_dots(end.element);
  for (std::size_t k = 1; k <= parts.size(); ++k) {
    std::vector<std::string> path(parts.end() - static_cast<std::ptrdiff_t>(k), parts.end());
    if (resolve_reference(model, path, scope) == end) return join(path, ".");
  }
  return std::nullopt;
}

/// Rewrites every route written by its ends (`route a -> b`) whose ends, or the `#n` that picks
/// its line among others, change when the model's lines change (a `#n` reads as an error, but a
/// step may write one for a moment: update_source names the line after the steps): `changed` takes the place of the line with its id (reconnected, or
/// made one-way or two-way), and the line `removed` goes. Either shifts the number of the lines
/// between the same ends, named or not. Ends that still find the line are kept as written, short
/// in a scoped view and in the order written; others are written by the line's name, or from its
/// source as the view's scope reaches them. The routes of `removed` are the caller's. False when
/// a route cannot be rewritten here.
bool renumber_routes_by_ends(const ParseResult& parsed, const Relationship* changed, std::string_view removed,
                             std::vector<TextEdit>& edits) {
  RouteNumbers numbers;
  for (const auto& line : parsed.model.relationships) {
    if (line.id == removed) continue;
    numbers.add(changed && line.id == changed->id ? *changed : line);
  }
  for (const auto& [view_id, vs] : parsed.source_map.views) {
    const View* view = parsed.model.views.find(view_id);
    if (!view) continue;
    std::optional<std::vector<std::string>> scope;  // the view's, at the first moved route
    for (std::size_t i = 0; i < view->hints.size() && i < vs.hints.size(); ++i) {
      const RelationshipId* line = hint_line(view->hints[i]);
      if (!line || *line == removed) continue;
      auto ref = vs.routes.find(i);
      if (ref == vs.routes.end()) return false;
      const RouteSource& rs = ref->second;
      if (!rs.ends) continue;  // by its name
      const Relationship* before = parsed.model.relationships.find(*line);
      if (!before) continue;
      const Relationship& now = changed && changed->id == before->id ? *changed : *before;
      // The written ends still find the line when they are its ends, or its far end first on a
      // line that is still two-way.
      const bool kept = now.source == before->source && now.target == before->target &&
                        (!rs.reversed || (now.bidirectional && !(now.source == now.target)));
      if (kept) {
        const int n = rs.reversed ? numbers.back(now.id) : numbers.of(now.id);
        if (n == rs.written_number) continue;
        if (n == 1)
          edits.push_back({rs.ends->to, rs.number ? rs.number->to : rs.ends->to, ""});  // the `#n` goes
        else if (rs.number)
          edits.push_back({rs.number->from, rs.number->to, "#" + std::to_string(n)});
        else
          edits.push_back({rs.ends->to, rs.ends->to, " #" + std::to_string(n)});
        continue;
      }
      if (is_identifier(now.id)) {  // a named line: by its name, as print writes it
        edits.push_back({rs.ref.from, rs.ref.to, now.id});
        continue;
      }
      if (!scope) scope = view->scope ? split_dots(*view->scope) : std::vector<std::string>{};
      auto from = reference_to(parsed.model, *scope, now.source);
      auto to = reference_to(parsed.model, *scope, now.target);
      if (!from || !to) return false;
      std::string text = *from + " -> " + *to;
      if (int n = numbers.of(now.id); n > 1) text += " #" + std::to_string(n);
      edits.push_back({rs.ref.from, rs.ref.to, std::move(text)});
    }
  }
  return true;
}

/// Rewrites the ends that moved, where they are written, and the ids that change: a name in
/// `name = a -> b` in place, and every `route` naming a renamed relationship. Ids derived from
/// endpoints are not written anywhere but in routes; reading the text back derives them anew.
Plan plan_reconnect(const ParseResult& parsed, const op::ReconnectRelationship& o) {
  const auto& map = parsed.source_map;
  auto found = map.relationships.find(o.id);
  const Relationship* before = parsed.model.relationships.find(o.id);
  if (found == map.relationships.end() || !before) return std::nullopt;
  const RelationshipSource& rs = found->second;
  std::vector<TextEdit> edits;
  for (auto [was, now, span] : {std::tuple{&before->source, &o.source, rs.source},
                                std::tuple{&before->target, &o.target, rs.target}}) {
    if (*was == *now) continue;
    auto ref = reference_to(parsed.model, rs.scope, *now);
    if (!ref) return std::nullopt;
    edits.push_back({span.from, span.to, *ref});
  }
  for (const auto& [from, to] : o.renames) {
    if (from == to) continue;
    auto r = map.relationships.find(from);
    if (r == map.relationships.end()) return std::nullopt;
    if (r->second.id) {
      if (!is_identifier(to)) return std::nullopt;
      edits.push_back({r->second.id->from, r->second.id->to, to});
    }
  }
  // The routes by their ends: the moved line's, and those whose number the move shifts. A route
  // by a name stays, since reconnecting keeps a name.
  Relationship moved = *before;
  moved.source = o.source;
  moved.target = o.target;
  if (!renumber_routes_by_ends(parsed, &moved, {}, edits)) return std::nullopt;
  return merge_edits(std::move(edits));
}

/// Edits that give an element a new id: its declaration's name, the part of every reference that
/// names it or (in a descendant's dotted reference) its place, and every `route` naming a
/// relationship whose derived id changes with it. Groups are written by their labels, so the
/// group ids that change need no edit.
Plan plan_change_element_id(std::string_view src, const ParseResult& parsed, const op::ChangeElementId& o) {
  const auto& map = parsed.source_map;
  auto decl = map.elements.find(o.id);
  if (decl == map.elements.end()) return std::nullopt;
  auto dot = o.to.rfind('.');
  std::string local = dot == std::string::npos ? o.to : o.to.substr(dot + 1);
  if (!is_identifier(local)) return std::nullopt;
  // The renamed part's index in a dotted id.
  auto depth = static_cast<std::size_t>(std::count(o.id.begin(), o.id.end(), '.'));
  std::vector<TextEdit> edits{{decl->second.name.from, decl->second.name.to, local}};
  std::set<std::uint32_t> seen{decl->second.name.from};
  // Renamed to a clause's word, a group written by that name alone after the first group of an
  // `in` would end the list there: it is written by its full id instead, a path with a `.` as
  // print_in writes one (which writes the shortest that reads back).
  std::vector<Span> in_clauses;
  if (ends_a_group_list(local)) {
    auto collect = [&](const std::vector<ClauseSource>& clauses) {
      for (const auto& c : clauses)
        if (c.kind == ClauseSource::Kind::In) in_clauses.push_back(c.span);
    };
    for (const auto& [id, e] : map.elements) collect(e.clauses);
    for (const auto& [id, r] : map.relationships) collect(r.clauses);
  }
  auto after_the_first_group = [&](const Span& part) {
    for (const auto& c : in_clauses)
      if (c.from < part.from && part.to <= c.to) {
        // The clause's span starts at its keyword `in`; the first group follows it and its blanks:
        // anything written before this part is a group, resolved or not. (A hidden full id is
        // caught by update_source's check.)
        constexpr std::uint32_t kInLength = 2;
        const auto next = src.find_first_not_of(" \t", c.from + kInLength);
        return next != std::string_view::npos && next < part.from;
      }
    return false;
  };
  for (const auto& ref : map.references) {
    if (!is_within(ref.target.element, o.id)) continue;
    if (ref.count > ref.path_length()) return std::nullopt;
    // The renamed part is path part `depth`; written from inside the element, it is not written.
    if (ref.path_index(0) > depth) continue;
    const Span& part = map.parts(ref)[depth - ref.path_index(0)];
    const bool alone = ref.count == 1 && ref.target.element == o.id;
    if (seen.insert(part.from).second)
      edits.push_back({part.from, part.to, alone && after_the_first_group(part) ? o.to : local});
  }
  if (!rewrite_routes(parsed, o.relationships, edits, RouteEnds::Follow)) return std::nullopt;
  return merge_edits(std::move(edits));
}

/// Joins an insertion to the edit it touches (an insertion where a deletion starts or ends), so the
/// edits are disjoint, as an editor transaction needs them; nothing when two edits overlap.
Plan disjoint(std::vector<TextEdit> edits) {
  std::stable_sort(edits.begin(), edits.end(), [](const TextEdit& a, const TextEdit& b) {
    return a.from != b.from ? a.from < b.from : a.to < b.to;
  });
  std::vector<TextEdit> out;
  for (auto& e : edits) {
    if (!out.empty()) {
      TextEdit& last = out.back();
      if (e.from == last.to && (e.from == e.to || last.from == last.to)) {
        last.to = e.to;
        last.insert += e.insert;
        continue;
      }
      if (e.from < last.to) return std::nullopt;
    }
    out.push_back(std::move(e));
  }
  return out;
}

/// The start of the comment lines right above the line at `ls` (no blank line between): `//`
/// lines, and `/* … */` blocks that begin on a line of their own; `ls` when there are none.
std::size_t comments_above(std::string_view src, std::size_t ls) {
  while (ls > 0) {
    const std::size_t above = line_start(src, ls - 1);
    const std::string_view line = trim(src.substr(above, ls - 1 - above));
    if (line.starts_with("//")) {
      ls = above;
      continue;
    }
    if (!line.ends_with("*/")) break;
    const std::size_t close = src.rfind("*/", ls - 1);
    const std::size_t open = src.rfind("/*", close);
    // The block that ends this line: no `*/` between its `/*` and the line's (a `//` comment
    // that happens to end in `*/` is code's).
    if (open == std::string_view::npos || src.find("*/", open + 2) != close) break;
    const std::size_t from = line_start(src, open);
    if (!trim(src.substr(from, open - from)).empty()) break;
    ls = from;
  }
  return ls;
}

/// Edits that move an element's declaration into another element's body (or a group's, or the
/// model block): the declaration is cut where it stands and written again, re-indented, last in
/// its new body or in front of `before`. Every reference that names a moved element, or that is
/// written in the moved declaration, is written again as it resolves from where it now stands,
/// and so is any other that the moved name would now hide; references that still resolve are kept
/// as written. Routes follow the derived ids that change.
Plan plan_move_element(std::string_view src, const ParseResult& parsed, const op::MoveElement& o) {
  const auto& map = parsed.source_map;
  auto found = map.elements.find(o.id);
  if (found == map.elements.end()) return std::nullopt;
  const ElementSource& decl = found->second;
  auto dot = o.id.rfind('.');
  const std::string local = dot == std::string::npos ? o.id : o.id.substr(dot + 1);
  // Its name as written is its own last part (a model read from JSON may say otherwise).
  if (src.substr(decl.name.from, decl.name.to - decl.name.from) != local) return std::nullopt;
  auto applied = apply_operation(parsed.model, o);
  if (!applied) return std::nullopt;
  const Model& after = applied->model;
  const ElementId to = o.parent ? *o.parent + "." + local : local;
  const auto moved = renamed_ids(parsed.model, o.id, to);
  const std::vector<std::string> new_parent = o.parent ? split_dots(*o.parent) : std::vector<std::string>{};

  // Where a reference is written: the innermost element body around it (its declaration's own
  // line is in its parent's), or a view's body (from the view's scope); else the top level.
  auto scope_of = [&](const Span& at) -> std::vector<std::string> {
    const ElementId* inner = nullptr;
    std::uint32_t size = 0;
    for (const auto& [id, e] : map.elements)
      if (e.body && e.body->from <= at.from && at.to <= e.body->to && (!inner || e.body->to - e.body->from < size)) {
        inner = &id;
        size = e.body->to - e.body->from;
      }
    if (inner) return split_dots(*inner);
    for (const auto& [id, vs] : map.views)
      if (vs.body.from <= at.from && at.to <= vs.body.to) {
        const View* view = parsed.model.views.find(id);
        return view && view->scope ? split_dots(*view->scope) : std::vector<std::string>{};
      }
    return {};
  };
  const std::vector<std::string> old_scope_root = split_dots(o.id);

  // The comment lines right above it (no blank line between) go with it, as they describe it.
  const std::size_t decl_line = line_start(src, decl.decl.from);
  const bool own_line = trim(src.substr(decl_line, decl.decl.from - decl_line)).empty();
  std::size_t first_line = decl_line;
  if (own_line) first_line = comments_above(src, decl_line);
  TextEdit cut = deletion(src, decl.decl);
  if (cut.from != decl_line) first_line = decl_line;  // not a line of its own: the comments stay
  else cut.from = u32(first_line);
  std::vector<TextEdit> outer{cut};
  std::vector<TextEdit> inner;
  for (const auto& ref : map.references) {
    if (ref.target.relationship) continue;  // a line by its name: names are not scoped
    auto parts = map.parts(ref);
    if (parts.empty()) continue;
    const Span whole{parts.front().from, parts.back().to};
    const bool inside = decl.decl.from <= whole.from && whole.to <= decl.decl.to;
    auto now = moved.find(ref.target.element);
    const bool target_moved = now != moved.end();
    // Others keep resolving as before, unless the moved name now hides what they name: a path is
    // looked up whole under each scope around it, so any of its names can be the moved one.
    const bool names_local =
        std::ranges::any_of(parts, [&](const Span& p) { return src.substr(p.from, p.to - p.from) == local; });
    if (!inside && !target_moved && !names_local) continue;
    std::vector<std::string> path;
    path.reserve(parts.size());
    for (const auto& part : parts) path.emplace_back(src.substr(part.from, part.to - part.from));
    const ElementId& target = target_moved ? now->second : ref.target.element;
    if (!after.elements.contains(target)) {
      if (inside || target_moved) return std::nullopt;  // a scenario, written from where it is
      continue;
    }
    std::vector<std::string> scope = scope_of(whole);
    if (inside) {
      // Inside the moved element its path follows it; on its own line it is in the new parent.
      const bool within = scope.size() >= old_scope_root.size() &&
                          std::equal(old_scope_root.begin(), old_scope_root.end(), scope.begin());
      if (within) {
        std::vector<std::string> rebased = split_dots(to);
        rebased.insert(rebased.end(), scope.begin() + static_cast<std::ptrdiff_t>(old_scope_root.size()), scope.end());
        scope = std::move(rebased);
      } else {
        scope = new_parent;
      }
    }
    auto resolved = resolve_reference(after, path, scope);
    if (resolved && resolved->element == target) continue;
    if (ref.count > ref.path_length()) return std::nullopt;
    auto text = reference_to(after, scope, Endpoint{target});
    if (!text) return std::nullopt;
    if (inside)
      inner.push_back({whole.from - decl.decl.from, whole.to - decl.decl.from, std::move(*text)});
    else
      outer.push_back({whole.from, whole.to, std::move(*text)});
  }
  if (!rewrite_routes(parsed, o.relationships, outer, RouteEnds::Follow)) return std::nullopt;

  // The declaration as it will read, flush left: its first line, then the others less its indent.
  std::string text = apply_edits(src.substr(decl.decl.from, decl.decl.to - decl.decl.from), std::move(inner));
  // A comment after it on its line goes with it, as the deletion takes the whole line.
  {
    const std::size_t ls = line_start(src, decl.decl.from);
    const std::size_t le = line_end(src, decl.decl.to);
    const auto rest = src.substr(decl.decl.to, le - decl.decl.to);
    if (trim(src.substr(ls, decl.decl.from - ls)).empty() && blank_or_comment(rest) && !trim(rest).empty())
      text.append(trim_end(rest));
  }
  if (first_line < decl_line) {
    std::string above(src.substr(first_line, decl_line - first_line));
    text = above.substr(indent_of(src, first_line).size()) + std::string(indent_of(src, decl.decl.from)) + text;
  }
  const std::string indent = indent_of(src, decl.decl.from);
  auto lines = split_lines(text);
  for (std::size_t i = 1; i < lines.size(); ++i)
    if (lines[i].starts_with(indent)) lines[i].erase(0, indent.size());
  text = join(lines, "\n");

  if (o.before) {
    auto next = map.elements.find(*o.before);
    if (next == map.elements.end()) return std::nullopt;
    std::size_t ls = line_start(src, next->second.decl.from);
    if (!trim(src.substr(ls, next->second.decl.from - ls)).empty()) return std::nullopt;
    // Above the comment lines that describe the element it goes in front of.
    ls = comments_above(src, ls);
    const std::string at = indent_of(src, next->second.decl.from);
    for (auto& l : lines)
      if (!l.empty()) l = at + l;
    outer.push_back({u32(ls), u32(ls), join(lines, "\n") + "\n"});
  } else if (o.group) {
    auto g = map.groups.find(*o.group);
    if (g == map.groups.end()) return std::nullopt;
    outer.push_back(insert_into_body(src, g->second.body, text));
  } else if (o.parent) {
    auto p = map.elements.find(*o.parent);
    if (p == map.elements.end()) return std::nullopt;
    const ElementSource& parent = p->second;
    if (parent.body) {
      outer.push_back(insert_into_body(src, *parent.body, text));
    } else {
      const std::string at = indent_of(src, parent.decl.from);
      for (auto& l : lines)
        if (!l.empty()) l = at + std::string(kBodyIndent) + l;
      outer.push_back({parent.decl.to, parent.decl.to, " {\n" + join(lines, "\n") + "\n" + at + "}"});
    }
  } else {
    outer.push_back(insert_top_level(src, parsed, text));
  }
  return disjoint(std::move(outer));
}

Plan plan(std::string_view src, const ParseResult& parsed, const Operation& operation) {
  const auto& map = parsed.source_map;
  using Edits = std::vector<TextEdit>;
  return std::visit(
      overloaded{
          [&](const op::AddElement& o) -> Plan { return plan_add_element(src, parsed, o.element); },
          [&](const op::RemoveElement& o) -> Plan { return plan_remove_element(src, parsed, o.id); },
          [&](const op::RenameElement& o) -> Plan {
            auto el = map.elements.find(o.id);
            if (el == map.elements.end()) return std::nullopt;
            if (el->second.label) return Edits{{el->second.label->from, el->second.label->to, quote(o.name)}};
            return Edits{{el->second.kind.to, el->second.kind.to, " " + quote(o.name)}};
          },
          [&](const op::ChangeElementId& o) -> Plan { return plan_change_element_id(src, parsed, o); },
          [&](const op::MoveElement& o) -> Plan { return plan_move_element(src, parsed, o); },
          [&](const op::UpdateElement& o) -> Plan { return plan_update_element(src, parsed, o.element); },
          [&](const op::AddRelationship& o) -> Plan {
            return Edits{insert_top_level(src, parsed, print_relationship(o.relationship, "", &parsed.model))};  // re-indented there
          },
          [&](const op::RemoveRelationship& o) -> Plan {
            auto r = map.relationships.find(o.id);
            if (r == map.relationships.end()) return std::nullopt;
            // The lines on it go too, and what hangs from it stays: printed again.
            if (named_by(parsed.model, o.id)) return std::nullopt;
            std::vector<TextEdit> edits{deletion(src, r->second.decl)};
            // A block of a name an element has too stays with the element.
            if (!map.elements.count(o.id))
              for (const Span& block : rules_naming(parsed, {o.id})) edits.push_back(deletion(src, block));
            for (const auto& [view_id, vs] : map.views) {
              const View* view = parsed.model.views.find(view_id);
              if (!view) continue;
              for (std::size_t i = 0; i < view->hints.size() && i < vs.hints.size(); ++i) {
                const RelationshipId* line = hint_line(view->hints[i]);
                if (line && *line == o.id) edits.push_back(deletion(src, vs.hints[i]));
              }
            }
            // The lines after it between the same ends move up a number.
            if (!renumber_routes_by_ends(parsed, nullptr, o.id, edits)) return std::nullopt;
            return merge_edits(std::move(edits));
          },
          [&](const op::ReconnectRelationship& o) -> Plan { return plan_reconnect(parsed, o); },
          [&](const op::SetRelationshipLabel& o) -> Plan {
            auto r = map.relationships.find(o.id);
            if (r == map.relationships.end()) return std::nullopt;
            const auto& rs = r->second;
            if (!o.label) {
              if (!rs.label) return Edits{};
              return Edits{{rs.target.to, rs.label->to, ""}};
            }
            if (rs.label) return Edits{{rs.label->from, rs.label->to, quote(*o.label)}};
            return Edits{{rs.target.to, rs.target.to, " " + quote(*o.label)}};
          },
          [&](const op::UpdateRelationship& o) -> Plan {
            return plan_update_relationship(src, parsed, o.relationship);
          },
          [&](const op::RenameRelationships& o) -> Plan { return plan_rename_relationships(parsed, o); },
          [&](const op::AddView& o) -> Plan {
            auto trimmed = trim_end(src);
            return Edits{{u32(trimmed.size()), u32(src.size()), "\n\n" + print_view(o.view, parsed.model) + "\n"}};
          },
          [&](const op::RemoveView& o) -> Plan {
            auto v = map.views.find(o.id);
            if (v == map.views.end()) return std::nullopt;
            return Edits{deletion(src, v->second.decl)};
          },
          [&](const op::RenameView& o) -> Plan {
            auto v = map.views.find(o.id);
            if (v == map.views.end()) return std::nullopt;
            return Edits{{v->second.name.from, v->second.name.to, o.to}};
          },
          [&](const op::ReplaceView& o) -> Plan {
            auto v = map.views.find(o.view.id);
            if (v == map.views.end()) return std::nullopt;
            return Edits{{v->second.decl.from, v->second.decl.to, print_view(o.view, parsed.model)}};
          },
          [&](const op::AddScenario& o) -> Plan {
            // A top-level one goes at the end of the model block; one in an element is reprinted.
            auto dot = o.scenario.id.rfind('.');
            if (dot != std::string::npos) return std::nullopt;
            if (!map.model) return std::nullopt;
            return Edits{insert_into_body(src, *map.model, print_scenario(o.scenario, 0))};
          },
          [&](const op::RemoveScenario& o) -> Plan {
            auto s = map.scenarios.find(o.id);
            if (s == map.scenarios.end()) return std::nullopt;
            std::vector<TextEdit> edits{deletion(src, s->second.decl)};
            for (const auto& v : parsed.model.views)
              if (v.scenario && *v.scenario == o.id) {
                auto vs = map.views.find(v.id);
                if (vs == map.views.end()) return std::nullopt;
                edits.push_back(deletion(src, vs->second.decl));
              }
            return merge_edits(std::move(edits));
          },
          [&](const op::ReplaceScenario& o) -> Plan {
            auto s = map.scenarios.find(o.scenario.id);
            if (s == map.scenarios.end()) return std::nullopt;
            // Printed flush left, then each further line at the declaration's own indent.
            std::string indent = indent_of(src, s->second.decl.from);
            auto lines = split_lines(print_scenario(o.scenario, 0, &parsed.model));
            for (std::size_t i = 1; i < lines.size(); ++i)
              if (!lines[i].empty()) lines[i] = indent + lines[i];
            return Edits{{s->second.decl.from, s->second.decl.to, join(lines, "\n")}};
          },
          [&](const op::SetLayout& o) -> Plan {
            auto v = map.views.find(o.view);
            const View* view = parsed.model.views.find(o.view);
            if (v == map.views.end() || !view) return std::nullopt;
            View changed = *view;
            changed.layout = o.layout;
            std::string text = print_layout(changed);
            if (v->second.layout) return Edits{{v->second.layout->from, v->second.layout->to, text}};
            return Edits{insert_into_body(src, v->second.body, text)};
          },
          [&](const op::AddHint& o) -> Plan {
            auto v = map.views.find(o.view);
            if (v == map.views.end()) return std::nullopt;
            const auto& vs = v->second;
            std::string text = print_hint(o.hint, parsed.model);
            std::size_t index = o.index.value_or(vs.hints.size());
            if (index >= vs.hints.size()) return Edits{insert_into_body(src, vs.body, text)};
            const Span& next = vs.hints[index];
            std::size_t ls = line_start(src, next.from);
            if (trim(src.substr(ls, next.from - ls)).empty())
              return Edits{{u32(ls), u32(ls), indent_of(src, next.from) + text + "\n"}};
            return Edits{{next.from, next.from, text + " "}};
          },
          [&](const op::RemoveHint& o) -> Plan {
            auto v = map.views.find(o.view);
            if (v == map.views.end() || o.index >= v->second.hints.size()) return std::nullopt;
            return Edits{deletion(src, v->second.hints[o.index])};
          },
          [&](const op::ReplaceHint& o) -> Plan {
            auto v = map.views.find(o.view);
            const View* view = parsed.model.views.find(o.view);
            if (v == map.views.end() || !view || o.index >= v->second.hints.size() || o.index >= view->hints.size())
              return std::nullopt;
            const Span& span = v->second.hints[o.index];
            auto ref = v->second.routes.find(o.index);
            const std::optional<Span> written =
                ref == v->second.routes.end() ? std::nullopt : std::optional<Span>(ref->second.ref);
            return Edits{
                {span.from, span.to, replacement_hint(src, span, view->hints[o.index], o.hint, parsed.model, written)}};
          },
          [&](const op::AddDecoration& o) -> Plan {
            auto v = map.views.find(o.view);
            if (v == map.views.end()) return std::nullopt;
            const auto& vs = v->second;
            std::string text = print_decoration(o.decoration);
            std::size_t index = o.index.value_or(vs.decorations.size());
            if (index >= vs.decorations.size()) return Edits{insert_into_body(src, vs.body, text)};
            const Span& next = vs.decorations[index];
            std::size_t ls = line_start(src, next.from);
            if (!trim(src.substr(ls, next.from - ls)).empty()) return std::nullopt;
            // Above the comment lines that describe the decoration it goes in front of.
            const std::string indent = indent_of(src, next.from);
            ls = comments_above(src, ls);
            return Edits{{u32(ls), u32(ls), indent + text + "\n"}};
          },
          [&](const op::RemoveDecoration& o) -> Plan {
            auto v = map.views.find(o.view);
            if (v == map.views.end() || o.index >= v->second.decorations.size()) return std::nullopt;
            return Edits{deletion(src, v->second.decorations[o.index])};
          },
          [&](const op::ReplaceDecoration& o) -> Plan {
            auto v = map.views.find(o.view);
            const View* view = parsed.model.views.find(o.view);
            if (v == map.views.end() || !view || o.index >= v->second.decorations.size() ||
                o.index >= view->decorations.size())
              return std::nullopt;
            const Span& span = v->second.decorations[o.index];
            const Decoration& before = view->decorations[o.index];
            const Decoration& after = o.decoration;
            const Span* look = nullptr;
            for (const Span& l : v->second.decoration_looks)
              if (l.from >= span.from && l.to <= span.to) look = &l;
            Decoration bare = after;
            bare.style.reset();
            const std::string bare_text = print_decoration(bare);
            std::string head = bare_text;
            // An anchor that stays is kept as written (`below db` in a view of `shop` is not
            // rewritten `below shop.db`): the part after the name and text, which print as before.
            auto anchorless = [](Decoration d) {
              d.placement.reset();
              d.reference.reset();
              d.around.clear();
              d.at.reset();
              d.width.reset();
              d.height.reset();
              d.style.reset();
              return d;
            };
            const bool same_anchor = before.placement == after.placement && before.reference == after.reference &&
                                     before.around == after.around && before.at == after.at &&
                                     before.width == after.width && before.height == after.height;
            if (same_anchor && (before.reference || !before.around.empty())) {
              const std::string_view written = trim(src.substr(span.from, (look ? look->from : span.to) - span.from));
              const std::string prefix = print_decoration(anchorless(before));
              if (written.starts_with(prefix) && written.size() > prefix.size() && written[prefix.size()] == ' ')
                head = print_decoration(anchorless(after)) + std::string(written.substr(prefix.size()));
            }
            // With the same look, only the part before it is rewritten, so the look stays as
            // written (its layout and its comments).
            if (look && before.style == after.style) return Edits{{span.from, look->from, head + " "}};
            // The printer writes a decoration's head, then its look: the look is what follows the
            // look-less print. (Were that ever not so, the decoration is printed whole.)
            const std::string whole = print_decoration(after);
            if (!whole.starts_with(bare_text)) return Edits{{span.from, span.to, whole}};
            return Edits{{span.from, span.to, head + whole.substr(bare_text.size())}};
          },
          [&](const op::UseLibrary& o) -> Plan {
            // After the last `use`, or at the top of the file.
            std::vector<Span> spans;
            for (const auto& [_, s] : map.libraries) spans.push_back(s);
            std::stable_sort(spans.begin(), spans.end(),
                             [](const Span& a, const Span& b) { return a.from < b.from; });
            std::size_t index = o.index.value_or(spans.size());
            std::string line = print_use(o.use);
            if (index < spans.size()) {
              auto at = u32(line_start(src, spans[index].from));
              return Edits{{at, at, line + "\n"}};
            }
            if (!spans.empty()) return Edits{{spans.back().to, spans.back().to, "\n" + line}};
            return Edits{{0, 0, line + "\n\n"}};
          },
          [&](const op::UnuseLibrary& o) -> Plan {
            auto use = map.libraries.find(o.alias);
            if (use == map.libraries.end()) return std::nullopt;
            return Edits{deletion(src, use->second)};
          },
          [&](const op::AddStyleRule& o) -> Plan { return plan_add_style(src, parsed, o.rule, o.index); },
          [&](const op::RemoveStyleRule& o) -> Plan {
            if (map.styles.size() != parsed.model.styles.size() || o.index >= map.styles.size()) return std::nullopt;
            return Edits{statement_deletion(src, map.styles[o.index].decl)};
          },
          [&](const op::UpdateStyleRule& o) -> Plan { return plan_update_style(src, parsed, o.index, o.rule); },
          [&](const op::SetTheme& o) -> Plan { return plan_set_theme(src, parsed, o); },
          [&](const op::SetNotation& o) -> Plan { return plan_set_notation(src, parsed, o); },
          [&](const op::AddTheme& o) -> Plan { return plan_add_theme(src, parsed, o.theme, o.index); },
          [&](const op::RemoveTheme& o) -> Plan {
            auto index = theme_index(parsed, o.name);
            if (!index) return std::nullopt;
            return Edits{statement_deletion(src, map.themes[*index].decl)};
          },
          [&](const op::UpdateTheme& o) -> Plan { return plan_update_theme(src, parsed, o.theme); },
          [&](const op::AddGroup&) -> Plan { return std::nullopt; },
          [&](const op::RemoveGroup& o) -> Plan {
            // An emptied group block goes with its lines, comments in it too, as an element's
            // body does. A statement still written in it (a line) leaves it to the printer:
            // unwrapping the block around what stays is a follow-up.
            auto g = map.groups.find(o.id);
            if (g == map.groups.end() || g->second.body.to < g->second.body.from + 2) return std::nullopt;
            const Span body = g->second.body;
            if (!blanks_and_comments(src.substr(body.from + 1, body.to - body.from - 2))) return std::nullopt;
            return Edits{deletion(src, g->second.decl)};
          },
          [&](const op::Batch&) -> Plan { return std::nullopt; },
      },
      static_cast<const Operation::variant&>(operation));
}

std::size_t error_count(const ParseResult& r) {
  return static_cast<std::size_t>(std::count_if(r.diagnostics.begin(), r.diagnostics.end(), [](const Diagnostic& d) {
    return d.severity == Severity::Error;
  }));
}

/// The end of a run of removals of one view's hints or decorations (`Removal`) from `i`, each
/// at a lower index than the one before, so each still names what it named in the first parse.
template <class Removal>
std::size_t falling_removals(const std::vector<Operation>& steps, std::size_t i, const Removal& first) {
  std::size_t end = i + 1;
  for (std::size_t last = first.index; end < steps.size(); ++end) {
    const auto* next = std::get_if<Removal>(&steps[end]);
    if (!next || next->view != first.view || next->index >= last) break;
    last = next->index;
  }
  return end;
}

/// Deletes `spans` (in any order): spans with only blanks between them on one line go as one, so
/// `deletion` sees what the line holds once they are all gone, and a line of nothing but removed
/// spans goes whole. (Lines of removed spans each go whole anyway, and `merge_edits` joins those
/// deletions.)
Plan delete_spans(std::string_view src, std::vector<Span> spans) {
  std::sort(spans.begin(), spans.end(), [](const Span& a, const Span& b) { return a.from < b.from; });
  std::vector<Span> groups;
  for (const Span& span : spans) {
    if (!groups.empty()) {
      auto gap = src.substr(groups.back().to, span.from - groups.back().to);
      if (gap.find('\n') == std::string_view::npos && trim(gap).empty()) {
        groups.back().to = span.to;
        continue;
      }
    }
    groups.push_back(span);
  }
  std::vector<TextEdit> edits;
  edits.reserve(groups.size());
  for (const Span& group : groups) edits.push_back(deletion(src, group));
  return merge_edits(std::move(edits));
}

/// Where the run of steps from `i` that can be planned against one parse ends (a group move or a
/// delete makes such runs): rewrites of different hints (every hint keeps its place), removals of
/// one view's hints, or of its decorations, in falling order (each index still names what it named
/// before the run), and hints appended to one view. Any other step is a run of its own.
std::size_t run_end(const std::vector<Operation>& steps, std::size_t i) {
  std::size_t end = i + 1;
  if (const auto* first = std::get_if<op::ReplaceHint>(&steps[i])) {
    std::set<std::pair<std::string_view, std::size_t>> seen{{first->view, first->index}};
    for (; end < steps.size(); ++end) {
      const auto* next = std::get_if<op::ReplaceHint>(&steps[end]);
      if (!next || !seen.insert({next->view, next->index}).second) break;
    }
  } else if (const auto* removal = std::get_if<op::RemoveHint>(&steps[i])) {
    end = falling_removals(steps, i, *removal);
  } else if (const auto* gone = std::get_if<op::RemoveDecoration>(&steps[i])) {
    end = falling_removals(steps, i, *gone);
  } else if (const auto* add = std::get_if<op::AddHint>(&steps[i]); add && !add->index) {
    for (; end < steps.size(); ++end) {
      const auto* next = std::get_if<op::AddHint>(&steps[end]);
      if (!next || next->index || next->view != add->view) break;
    }
  }
  return end;
}

/// The edits of steps [i, end), a run `run_end` found, planned against one parse. A run of more
/// than one step is all rewrites, all removals (of hints or of decorations) in falling order, or
/// all appends without an index.
Plan plan_run(std::string_view src, const ParseResult& parsed, const std::vector<Operation>& steps, std::size_t i,
              std::size_t end) {
  if (end == i + 1) return plan(src, parsed, steps[i]);
  if (const auto* removal = std::get_if<op::RemoveHint>(&steps[i])) {
    auto v = parsed.source_map.views.find(removal->view);
    if (v == parsed.source_map.views.end() || removal->index >= v->second.hints.size()) return std::nullopt;
    std::vector<Span> spans;
    spans.reserve(end - i);
    for (std::size_t s = i; s < end; ++s) spans.push_back(v->second.hints[std::get<op::RemoveHint>(steps[s]).index]);
    return delete_spans(src, std::move(spans));
  }
  if (const auto* removal = std::get_if<op::RemoveDecoration>(&steps[i])) {
    // The first removal has the highest index of the run.
    auto v = parsed.source_map.views.find(removal->view);
    if (v == parsed.source_map.views.end() || removal->index >= v->second.decorations.size()) return std::nullopt;
    std::vector<Span> spans;
    spans.reserve(end - i);
    for (std::size_t s = i; s < end; ++s)
      spans.push_back(v->second.decorations[std::get<op::RemoveDecoration>(steps[s]).index]);
    return delete_spans(src, std::move(spans));
  }
  if (const auto* add = std::get_if<op::AddHint>(&steps[i])) {
    auto v = parsed.source_map.views.find(add->view);
    if (v == parsed.source_map.views.end()) return std::nullopt;
    std::vector<std::string> lines;
    lines.reserve(end - i);
    // Worked out once for all the routes added, when one is by its ends.
    bool by_ends = false;
    for (std::size_t s = i; s < end && !by_ends; ++s) {
      const RelationshipId* line = hint_line(std::get<op::AddHint>(steps[s]).hint);
      by_ends = line && !is_identifier(*line);
    }
    const RouteNumbers numbers = by_ends ? RouteNumbers(parsed.model) : RouteNumbers();
    for (std::size_t s = i; s < end; ++s)
      lines.push_back(print_hint(std::get<op::AddHint>(steps[s]).hint, parsed.model, numbers));
    return std::vector<TextEdit>{insert_into_body(src, v->second.body, join(lines, "\n"))};
  }
  std::vector<TextEdit> edits;
  for (std::size_t s = i; s < end; ++s) {
    auto step = plan(src, parsed, steps[s]);
    if (!step) return std::nullopt;
    edits.insert(edits.end(), std::make_move_iterator(step->begin()), std::make_move_iterator(step->end()));
  }
  return edits;
}

/// `spans` (in source order) where they stand once `edits` (non-overlapping, against the same text)
/// are applied; a span an edit touches is gone.
std::vector<Span> shifted(std::vector<Span> spans, std::vector<TextEdit> edits) {
  std::sort(edits.begin(), edits.end(), [](const TextEdit& a, const TextEdit& b) { return a.from < b.from; });
  std::vector<Span> out;
  out.reserve(spans.size());
  std::size_t e = 0;
  std::int64_t delta = 0;
  for (const Span& s : spans) {
    // The edits wholly before the span move it; one that reaches into it removes it.
    while (e < edits.size() && edits[e].to <= s.from) {
      delta += static_cast<std::int64_t>(edits[e].insert.size()) - (edits[e].to - edits[e].from);
      ++e;
    }
    bool touched = false;
    for (std::size_t k = e; k < edits.size() && edits[k].from <= s.to; ++k)
      if (edits[k].from < s.to && edits[k].to > s.from) touched = true;
    if (touched) continue;
    out.push_back({static_cast<std::uint32_t>(s.from + delta), static_cast<std::uint32_t>(s.to + delta)});
  }
  return out;
}

/// Edits that let every route and connector of a line `routed` find it, where a step left its
/// ends joining other lines too (`a -> b #2`, as a step writes it, or `a -> b` that another line
/// joined): a line `names` gives a name gets it in front of its declaration and in each such
/// route; another, which its ends from its source single out, gets those (a two-way line's route
/// written from its far end). Routes of lines the edit does not route are the text's own errors
/// and stay. Nullopt when a line to name has no declaration in the text, or its ends cannot be
/// written from the view.
std::optional<std::vector<TextEdit>> name_lines_by_ends(const ParseResult& parsed, const op::RenameRelationships& names,
                                                        const std::set<std::string, std::less<>>& routed,
                                                        std::span<const Span> own) {
  std::map<std::string_view, std::string_view, std::less<>> name_of;
  for (const auto& r : names.renames)
    if (is_identifier(r.to)) name_of.emplace(r.from, r.to);
  std::vector<TextEdit> edits;
  std::set<std::string_view, std::less<>> declared;
  for (const UnnamedLineRef& ref : parsed.source_map.unnamed_line_refs) {
    // An error the text had before the edit stays the text's own.
    if (std::binary_search(own.begin(), own.end(), ref.ref,
                           [](const Span& a, const Span& b) { return a.from != b.from ? a.from < b.from : a.to < b.to; }))
      continue;
    auto it = name_of.find(ref.line);
    if (it == name_of.end()) {
      if (!routed.contains(ref.line)) continue;  // not a line this edit routes: the text's own error
      if (is_identifier(ref.line)) {  // a named line, by its name
        edits.push_back({ref.ref.from, ref.ref.to, ref.line});
        continue;
      }
      const Relationship* line = parsed.model.relationships.find(ref.line);
      if (!line || lines_between(parsed.model, *line) != 1) return std::nullopt;
      auto from = reference_to(parsed.model, ref.scope, line->source);
      auto to = reference_to(parsed.model, ref.scope, line->target);
      if (!from || !to) return std::nullopt;
      edits.push_back({ref.ref.from, ref.ref.to, *from + " -> " + *to});
      continue;
    }
    edits.push_back({ref.ref.from, ref.ref.to, std::string(it->second)});
    if (!declared.insert(it->first).second) continue;
    auto decl = parsed.source_map.relationships.find(it->first);
    if (decl == parsed.source_map.relationships.end() || decl->second.id) return std::nullopt;
    edits.push_back({decl->second.source.from, decl->second.source.from, std::string(it->second) + " = "});
  }
  return merge_edits(std::move(edits));
}

bool is_continuation(char c) { return (static_cast<unsigned char>(c) & 0xC0) == 0x80; }

}  // namespace

std::string apply_edits(std::string_view source, std::vector<TextEdit> edits) {
  std::string out(source);
  std::stable_sort(edits.begin(), edits.end(), [](const TextEdit& a, const TextEdit& b) { return b.from < a.from; });
  for (const auto& e : edits) out.replace(e.from, e.to - e.from, e.insert);
  return out;
}

std::vector<TextEdit> diff_edit(std::string_view before, std::string_view after) {
  if (before == after) return {};
  std::size_t start = 0;
  while (start < before.size() && start < after.size() && before[start] == after[start]) ++start;
  // Never split a UTF-8 sequence: editors address characters, not bytes.
  while (start > 0 && start < before.size() && is_continuation(before[start])) --start;
  while (start > 0 && start < after.size() && is_continuation(after[start])) --start;
  std::size_t end_b = before.size();
  std::size_t end_a = after.size();
  while (end_b > start && end_a > start && before[end_b - 1] == after[end_a - 1]) {
    --end_b;
    --end_a;
  }
  while (end_b < before.size() && is_continuation(before[end_b])) {
    ++end_b;
    ++end_a;
  }
  return {{u32(start), u32(end_b), std::string(after.substr(start, end_a - start))}};
}

Result<SourceUpdate> update_source(std::string_view source, const Operation& op,
                                   const ParseResult* parsed_in, const ParseOptions& given) {
  // Without options of its own, the edit is parsed as the text it patches was.
  const ParseOptions& options = given.libraries || !parsed_in ? given : parsed_in->options;
  ParseResult own;
  if (!parsed_in) own = parse(source, options);
  const ParseResult& parsed = parsed_in ? *parsed_in : own;

  auto applied = apply_operation(parsed.model, op);
  if (!applied) return applied.error();
  Model expected = std::move(applied->model);
  // A route or a connector that names a line among others between the same ends names it by its
  // name: the lines take one, in the model and, after the steps, in the text.
  op::RenameRelationships names = name_routed_lines(expected);
  if (!names.renames.empty() && !apply_in_place(expected, names, Inverse::Discarded)) names.renames.clear();
  std::vector<Operation> steps;
  if (const auto* batch = std::get_if<op::Batch>(&op)) {
    // A removal in a batch is written in steps too, worked out against the model as it is there,
    // after the steps before it. One scan first: when the model has no line on a line and nothing
    // on one (most), and no step puts one there, no step has steps, and no model is kept.
    if (!named_by(parsed.model, [](std::string_view) { return true; }) && !puts_on_a_line(op)) {
      steps = batch->operations;
    } else {
      Model at = parsed.model;  // shares its values: a copy costs less than the parse each step does
      for (const auto& step : batch->operations) {
        auto cascade = cascade_steps(at, step);
        // The whole batch applied above, and a batch applies step by step: so does each step here.
        [[maybe_unused]] auto applied_step = apply_in_place(at, step, Inverse::Discarded);
        if (cascade)
          steps.insert(steps.end(), std::make_move_iterator(cascade->begin()), std::make_move_iterator(cascade->end()));
        else
          steps.push_back(step);
      }
    }
  } else if (auto cascade = cascade_steps(parsed.model, op))
    steps = std::move(*cascade);
  else
    steps.push_back(op);

  std::string current(source);
  std::optional<ParseResult> current_parse;
  std::vector<TextEdit> edits;
  bool minimal = true;
  // The references by ends that were errors in the text already, where they stand after each
  // run: the text's own, which naming leaves alone.
  std::vector<Span> own_refs;
  own_refs.reserve(parsed.source_map.unnamed_line_refs.size());
  for (const auto& ref : parsed.source_map.unnamed_line_refs) own_refs.push_back(ref.ref);
  std::sort(own_refs.begin(), own_refs.end(),
            [](const Span& a, const Span& b) { return a.from != b.from ? a.from < b.from : a.to < b.to; });
  for (std::size_t i = 0; i < steps.size() && minimal;) {
    const ParseResult& base = current_parse ? *current_parse : parsed;
    // A group move's steps come in runs planned against one parse, so the text is parsed once per
    // run, not once per element.
    std::size_t end = run_end(steps, i);
    auto run_edits = plan_run(current, base, steps, i, end);
    if (!run_edits) {
      minimal = false;
      break;
    }
    std::vector<TextEdit> run = std::move(*run_edits);
    if (!own_refs.empty()) own_refs = shifted(std::move(own_refs), run);
    current = apply_edits(current, run);
    current_parse = parse(current, options);
    if (steps.size() == 1) edits = std::move(run);
    i = end;
  }
  bool named = false;
  const ParseResult& stepped = current_parse ? *current_parse : parsed;
  if (minimal && !stepped.source_map.unnamed_line_refs.empty()) {
    // The lines the views route, by their ids before any name: a route of one that a step left
    // among others between its ends is written again.
    std::map<std::string_view, std::string_view, std::less<>> was;
    for (const auto& r : names.renames) was.emplace(r.to, r.from);
    std::set<std::string, std::less<>> routed;
    for (const auto& view : expected.views)
      for (const auto& hint : view.hints)
        if (const RelationshipId* line = hint_line(hint)) {
          auto it = was.find(*line);
          routed.emplace(it == was.end() ? std::string_view(*line) : it->second);
        }
    auto naming = name_lines_by_ends(stepped, names, routed, own_refs);
    if (!naming) {
      minimal = false;
    } else if (!naming->empty()) {
      current = apply_edits(current, std::move(*naming));
      current_parse = parse(current, options);
      named = true;
    }
  }
  if (minimal) {
    if (steps.size() > 1 || named) edits = diff_edit(source, current);
    const ParseResult& final_parse = current_parse ? *current_parse : parsed;
    // The printer writes an `on` relative to its block, so its text cannot tell a line from an
    // element of that name: what each element is on is compared too.
    if (error_count(final_parse) > error_count(parsed) || print(final_parse.model) != print(expected) ||
        !same_attachments(final_parse.model, expected) || other_memberships(final_parse.model, expected))
      minimal = false;
  }
  if (!minimal) {
    current = print(expected);
    current_parse = parse(current, options);
    // An edit can make a group's name read as another element where a member writes it (a rename
    // or an added element that hides it): the text could not say the model, so it is refused.
    if (auto why = other_memberships(current_parse->model, expected))
      return Error{"The text could not keep this edit: " + *why};
    if (auto why = other_attachments(current_parse->model, expected))
      return Error{"The text could not keep this edit: " + *why};
    edits = diff_edit(source, current);
  }
  SourceUpdate out;
  out.source = std::move(current);
  out.edits = std::move(edits);
  out.result = current_parse ? std::move(*current_parse) : parse(out.source, options);
  out.model = std::move(expected);
  out.minimal = minimal;
  out.renamed_lines = std::move(names.renames);
  return out;
}

}  // namespace dd::dsl
