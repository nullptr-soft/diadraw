// Port of packages/dsl/src/lower.ts: the syntax tree lowered into model operations.

#include <algorithm>
#include <array>
#include <bitset>
#include <cctype>
#include <charconv>
#include <cmath>
#include <initializer_list>
#include <limits>
#include <map>
#include <mutex>
#include <ranges>
#include <set>
#include <span>
#include <system_error>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>

#include "diadraw/base/text.hpp"
#include "diadraw/dsl/names.hpp"
#include "diadraw/dsl/parse.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/library/builtin.hpp"
#include "diadraw/library/library.hpp"
#include "diadraw/model/views.hpp"
#include "diadraw/model/views_dynamic.hpp"
#include "diadraw/render/svg.hpp"

namespace dd::dsl {

// ── Text helpers ─────────────────────────────────────────────────────────────────────────────

namespace {

bool is_blank(std::string_view line) { return line.find_first_not_of(" \t") == std::string_view::npos; }

/// Escapes resolved, appended to `out`: `\n` a newline, `\x` → `x`.
void append_unescaped(std::string_view inner, std::string& out) {
  for (std::size_t i = 0; i < inner.size(); ++i) {
    // `.` in /\\(.)/ does not match a newline, so a backslash before one is kept.
    if (inner[i] == '\\' && i + 1 < inner.size() && inner[i + 1] != '\n' && inner[i + 1] != '\r') {
      ++i;
      out.push_back(inner[i] == 'n' ? '\n' : inner[i]);
    } else {
      out.push_back(inner[i]);
    }
  }
}

/// The text of a block string's inside: a blank first line (the rest of the line `"""` opens) and
/// a blank last line (the one `"""` closes) dropped, the indentation the other non-blank lines
/// share removed, blank lines emptied and `\r\n` read as `\n`.
std::string block_text(std::string_view inner) {
  std::vector<std::string_view> lines;
  lines.reserve(static_cast<std::size_t>(std::ranges::count(inner, '\n')) + 1);
  for (std::size_t start = 0;;) {
    std::size_t nl = inner.find('\n', start);
    std::string_view line = inner.substr(start, nl == std::string_view::npos ? std::string_view::npos : nl - start);
    if (line.ends_with('\r')) line.remove_suffix(1);
    lines.push_back(line);
    if (nl == std::string_view::npos) break;
    start = nl + 1;
  }
  std::span<const std::string_view> kept(lines);
  if (kept.size() > 1 && is_blank(kept.front())) kept = kept.subspan(1);
  if (kept.size() > 1 && is_blank(kept.back())) kept = kept.first(kept.size() - 1);
  std::size_t common = std::string_view::npos;
  for (auto line : kept)
    if (!is_blank(line)) common = std::min(common, line.find_first_not_of(" \t"));
  // Escapes are resolved per line, after the indentation is gone: a backslash before a line break
  // is kept, as in a one-line string.
  std::string out;
  out.reserve(inner.size());
  for (std::size_t i = 0; i < kept.size(); ++i) {
    if (i) out.push_back('\n');
    if (!is_blank(kept[i])) append_unescaped(kept[i].substr(common), out);
  }
  return out;
}

/// `true` and `false` as draw.io writes them, `1` and `0`; any other value as it is.
std::string style_truth(std::string value) {
  if (value == "true") return "1";
  if (value == "false") return "0";
  return value;
}

}  // namespace

std::string unquote(std::string_view literal) {
  if (literal.size() >= 2 * kBlockQuote.size() && literal.starts_with(kBlockQuote) && literal.ends_with(kBlockQuote))
    return block_text(literal.substr(kBlockQuote.size(), literal.size() - 2 * kBlockQuote.size()));
  std::string_view inner = literal.size() >= 2 ? literal.substr(1, literal.size() - 2) : literal;
  std::string out;
  out.reserve(inner.size());
  append_unescaped(inner, out);
  return out;
}

std::string quote_lines(std::string_view text, std::string_view indent) {
  if (text.find('\n') == std::string_view::npos || text.find(kBlockQuote) != std::string_view::npos ||
      text.find('\r') != std::string_view::npos)
    return quote(text);
  std::string out(kBlockQuote);
  out.reserve(text.size() + 2 * kBlockQuote.size() +
              (static_cast<std::size_t>(std::ranges::count(text, '\n')) + 2) * (indent.size() + 3));
  bool flush_left = false;  // a line without leading blanks, so the shared indentation is the block's
  for (std::size_t start = 0;;) {
    std::size_t nl = text.find('\n', start);
    std::string_view line = text.substr(start, nl == std::string_view::npos ? std::string_view::npos : nl - start);
    out.push_back('\n');
    if (!line.empty()) {
      // Blank-only lines read back empty, so they cannot be written in a block.
      if (is_blank(line)) return quote(text);
      flush_left = flush_left || (line[0] != ' ' && line[0] != '\t');
      out.append(indent).append("  ");
      for (char c : line) {
        if (c == '\\') out.push_back('\\');
        out.push_back(c);
      }
    }
    if (nl == std::string_view::npos) break;
    start = nl + 1;
  }
  if (!flush_left) return quote(text);
  out.push_back('\n');
  out.append(indent).append(kBlockQuote);
  return out;
}

std::string quote(std::string_view text) {
  std::string out = "\"";
  for (char c : text) {
    if (c == '\\')
      out += "\\\\";
    else if (c == '"')
      out += "\\\"";
    else if (c == '\n')
      out += "\\n";
    else
      out.push_back(c);
  }
  out.push_back('"');
  return out;
}

Style parse_style_text(std::string_view text) {
  Style style;
  std::size_t start = 0;
  while (start <= text.size()) {
    auto end = text.find(';', start);
    if (end == std::string_view::npos) end = text.size();
    auto part = text.substr(start, end - start);
    if (!part.empty()) {
      auto eq = part.find('=');
      if (eq == std::string_view::npos)
        style.set(std::string(part), "");
      else
        style.set(std::string(part.substr(0, eq)), style_truth(std::string(part.substr(eq + 1))));
    }
    start = end + 1;
  }
  return style;
}

std::string print_style_text(const Style& style) {
  std::string out;
  bool first = true;
  for (const auto& [k, v] : style) {
    if (!first) out.push_back(';');
    first = false;
    out += v.empty() ? k : k + "=" + v;
  }
  return out;
}

std::string print_style_entry(std::string_view key, std::string_view value) {
  std::string out(key);
  out += ' ';
  if (boolean_style_key(key) && (value == "1" || value == "0"))
    out += value == "1" ? "true" : "false";
  else
    out += print_style_value(value);
  return out;
}

std::string print_style_entries(const Style& style) {
  std::string out;
  for (const auto& [k, v] : style) {
    if (!out.empty()) out += ' ';
    out += print_style_entry(k, v);
  }
  return out;
}

std::string print_style_value(std::string_view value) {
  auto word = [](std::string_view v) {
    if (v.empty() || !((v[0] >= 'a' && v[0] <= 'z') || (v[0] >= 'A' && v[0] <= 'Z') || v[0] == '_')) return false;
    return std::all_of(v.begin(), v.end(), [](char c) {
      return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
    });
  };
  auto number = [](std::string_view v) {
    std::size_t i = !v.empty() && v[0] == '-' ? 1 : 0;
    std::size_t digits = 0;
    while (i < v.size() && v[i] >= '0' && v[i] <= '9') ++i, ++digits;
    if (digits == 0) return false;
    if (i == v.size()) return true;
    if (v[i] != '.' || i + 1 == v.size()) return false;
    ++i;
    while (i < v.size() && v[i] >= '0' && v[i] <= '9') ++i;
    return i == v.size();
  };
  return word(value) || number(value) ? std::string(value) : quote(value);
}

std::string relationship_id(const Endpoint& source, const Endpoint& target, int index) {
  // A line on a line names the line: `note->enrol`.
  auto end = [](const Endpoint& e) -> const std::string& { return e.relationship ? *e.relationship : e.element; };
  std::string base = end(source) + "->" + end(target);
  return index == 1 ? base : base + "#" + std::to_string(index);
}

namespace {

bool is_builtin_kind(std::string_view kind) { return kind_shape(kind).has_value(); }

/// One bit for each NodeType, which is a byte.
using NodeTypeSet = std::bitset<std::size_t{1} << (8 * sizeof(NodeType))>;

/// Words people use for a style key that DiaDraw spells otherwise.
std::optional<std::string_view> style_key_synonym(std::string_view key) {
  static constexpr std::pair<std::string_view, std::string_view> kSynonyms[] = {
      {"color", "fontColor (text) or fill"}, {"colour", "fontColor (text) or fill"},
      {"textColor", "fontColor"},            {"textColour", "fontColor"},
      {"fontColour", "fontColor"},           {"background", "fill"},
      {"backgroundColor", "fill"},           {"backgroundColour", "fill"},
      {"bg", "fill"},                        {"border", "stroke"},
      {"borderColor", "stroke"},             {"borderColour", "stroke"},
      {"lineColor", "stroke"},               {"lineColour", "stroke"},
      {"borderWidth", "strokeWidth"},        {"lineWidth", "strokeWidth"},
      {"weight", "fontStyle (1 is bold) or bold"}, {"fontWeight", "bold"},
  };
  for (const auto& [from, to] : kSynonyms)
    if (ascii_iequals(from, key)) return to;
  return std::nullopt;
}

bool is_number_text(std::string_view v) {
  std::size_t i = !v.empty() && v[0] == '-' ? 1 : 0;
  std::size_t digits = 0;
  while (i < v.size() && ((v[i] >= '0' && v[i] <= '9') || v[i] == '.')) ++i, ++digits;
  return digits > 0 && i == v.size();
}

/// The family of outlines a shape means in a notation: a decision is a rhombus whatever its size,
/// a start a rounded end. Empty for outlines that are decoration.
std::string_view outline_family_of_shape(std::string_view base) {
  if (base == "person" || base == "actor") return "person";
  if (base == "rhombus") return "decision";
  if (base == "stadium" || base == "circle" || base == "ellipse") return "terminal";
  return {};
}

bool is_word_char(char c) {
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
}
bool is_alnum(char c) { return is_word_char(c) && c != '_'; }

/// /^(@[a-z0-9][\w.-]*\/)?[a-z0-9][\w.-]*$/i
bool is_library_name(std::string_view name) {
  auto segment = [](std::string_view s) {
    if (s.empty() || !is_alnum(s.front())) return false;
    return std::all_of(s.begin() + 1, s.end(),
                       [](char c) { return is_word_char(c) || c == '.' || c == '-'; });
  };
  if (!name.empty() && name.front() == '@') {
    auto slash = name.find('/');
    if (slash == std::string_view::npos) return false;
    return segment(name.substr(1, slash - 1)) && segment(name.substr(slash + 1));
  }
  return segment(name);
}

double to_number(std::string_view s) {
  double d = 0;
  (void)from_chars_double(s.data(), s.data() + s.size(), d);
  return d;
}


std::vector<std::string> with(std::vector<std::string> scope, const std::string& more) {
  scope.push_back(more);
  return scope;
}

Span span(const Node& n) { return {n.from, n.to}; }

/// Where an element's look goes: `style id { key value }`.
std::string element_look_message(std::string_view id, std::string_view entry) {
  return library::look_message(id, false, entry);
}

class Lowering {
 public:
  Lowering(std::string_view source, const ParseOptions& options) : src_(source), options_(options) {
    line_starts_.push_back(0);
    for (std::size_t i = 0; i < source.size(); ++i)
      if (source[i] == '\n') line_starts_.push_back(static_cast<std::uint32_t>(i + 1));
    result_.tree = parse_syntax(source);
    result_.options = options;
  }

  /// Asks `options_for` for the options of the text's libraries once its `use` lines are read.
  void ask_options(OptionsForUses options_for) { options_for_ = std::move(options_for); }

  ParseResult run() {
    const Node& top = result_.tree.root;
    for (const Node* use : top.all(NodeType::UseDecl)) use_decl(*use);
    syntax_errors();  // after the uses: a hint knows a library's alias (`uml : class`)
    dotted_library_names(top);
    // The host's options for these libraries, before anything reads a manifest.
    if (options_for_ && model().libraries && !model().libraries->empty())
      if (auto given = options_for_(*model().libraries)) {
        options_ = std::move(*given);
        result_.options = options_;
      }
    // Known before any declaration is lowered: items with only `prop` clauses are recorded for
    // resolve_facts only when a prop could be a fact.
    props_may_be_facts_ = known_libraries_declare_facts();
    for (const Node* def : top.all(NodeType::ThemeDef)) theme_def(*def);
    theme_cycles();
    for (const Node* def : top.all(NodeType::KindDef)) kind_def(*def);
    kind_bases();
    for (const auto& child : top.children) {
      switch (child.type) {
        case NodeType::UseDecl:
        case NodeType::ThemeDecl:
        case NodeType::ThemeDef:
        case NodeType::KindDef:
        case NodeType::StyleBlock:
        case NodeType::ModelBlock:
        case NodeType::ViewBlock: result_.source_map.statements.push_back(span(child)); break;
        default: break;
      }
      if (child.type == NodeType::ThemeDecl) theme_decl(child);
      if (child.type == NodeType::StyleBlock) style_block(child);
    }
    for (const Node* block : top.all(NodeType::ModelBlock)) {
      const Node* body = block->child(NodeType::ModelBody);
      if (!body) continue;
      if (!result_.source_map.model) result_.source_map.model = span(*body);
      model_body(*body, {}, std::nullopt);
    }
    // A line's name is known before any line is lowered, so an end or an `on` may name a line
    // declared after it.
    // Views into the source, sorted once: no allocation per name, as most files name none.
    for (const auto& p : pending_)
      if (const Node* name = p.node->child(NodeType::Name)) line_names_.push_back(text(*name));
    std::sort(line_names_.begin(), line_names_.end());
    line_names_.erase(std::unique(line_names_.begin(), line_names_.end()), line_names_.end());
    for (const auto& in : pending_in_) resolve_in(in);
    check_owned_kinds();
    lower_lines();
    check_bpmn_lines_on_lines();
    // After the lines, which an `on` may name; nothing before reads what an element is on.
    for (const auto& on : pending_on_) resolve_on(on);
    for (const auto& cut : pending_cut_short_) resolve_cut_short(cut);  // after the lines add theirs
    for (const auto& s : scenarios_) scenario(*s.node, s.scope);
    resolve_facts();
    resolve_bpmn_props();
    // Reported once every name is known, so that the hint's alias is one the document has free.
    for (const auto& [at, kind] : unknown_kinds_) report(Severity::Warning, at, unknown_kind(kind));
    check_names_are_not_kinds(kinds_in_use());
    check_selector_kinds(kinds_in_use());
    check_tag_blocks();
    for (const Node* view : top.all(NodeType::ViewBlock)) view_block(*view);
    check_closed_definitions();
    check_lines_into_loops();
    std::stable_sort(result_.diagnostics.begin(), result_.diagnostics.end(),
                     [](const Diagnostic& a, const Diagnostic& b) { return a.span.from < b.span.from; });
    return std::move(result_);
  }

 private:
  struct Pending {
    const Node* node;
    std::vector<std::string> scope;
  };

  // ── Helpers ──

  [[nodiscard]] std::string_view text(const Node& n) const { return src_.substr(n.from, n.to - n.from); }
  [[nodiscard]] Model& model() { return result_.model; }

  void report(Severity severity, Span at, std::string message) {
    auto it = std::upper_bound(line_starts_.begin(), line_starts_.end(), at.from);
    std::size_t line = static_cast<std::size_t>(it - line_starts_.begin()) - 1;
    std::uint32_t start = line_starts_[line];
    Diagnostic d;
    d.span = {at.from, std::max(at.to, at.from)};
    d.severity = severity;
    d.message = std::move(message);
    d.line = static_cast<int>(line + 1);
    d.column = static_cast<int>(utf16_length(src_.substr(start, at.from - start))) + 1;
    result_.diagnostics.push_back(std::move(d));
  }

  bool apply(Operation op, Span at) {
    auto inverse = apply_in_place(model(), op, Inverse::Discarded);
    if (!inverse) {
      report(Severity::Error, at, inverse.error().message);
      return false;
    }
    result_.operations.push_back(std::move(op));
    return true;
  }

  // ── Syntax errors ──

  /// 0-based line of an offset.
  [[nodiscard]] std::size_t line_of(std::uint32_t at) const {
    return static_cast<std::size_t>(std::upper_bound(line_starts_.begin(), line_starts_.end(), at) - line_starts_.begin()) - 1;
  }

  /// The token that starts at or after `at`, or null at the end of the text.
  const Lexeme* token_at(std::uint32_t at) {
    if (!tokens_) tokens_ = lex_source(src_).tokens;
    auto it = std::lower_bound(tokens_->begin(), tokens_->end(), at,
                               [](const Lexeme& t, std::uint32_t a) { return t.to <= a; });
    return it == tokens_->end() ? nullptr : &*it;
  }
  [[nodiscard]] std::string_view token_text(const Lexeme* t) const {
    return t ? src_.substr(t->from, t->to - t->from) : std::string_view{};
  }

  /// A token as a message names it: `"word"`, `text "…"`, `the end of the file`.
  [[nodiscard]] std::string describe(const Lexeme* t) const {
    if (!t) return "the end of the file";
    std::string_view written = token_text(t);
    if (t->kind == Lexeme::Kind::String) {
      std::string inner = unquote(written);
      if (auto nl = inner.find('\n'); nl != std::string::npos) inner = inner.substr(0, nl) + "…";
      // Cut at a code point: 30 UTF-16 units, not 30 bytes.
      if (utf16_length(inner) > 30) inner = inner.substr(0, byte_offset(inner, 30)) + "…";
      return "text \"" + inner + "\"";
    }
    if (t->kind == Lexeme::Kind::Invalid && written.starts_with('"')) return "an unclosed string";
    return "\"" + std::string(written) + "\"";
  }

  /// What a top-level statement is called in a message.
  [[nodiscard]] std::string block_name(const Node* top) const {
    if (!top) return "a block";
    auto named = [&](std::string_view what) {
      const Node* n = top->child(NodeType::Name);
      return std::string(what) + (n ? " \"" + std::string(text(*n)) + "\"" : "");
    };
    switch (top->type) {
      case NodeType::ModelBlock: return "the model block";
      case NodeType::ViewBlock: return named("view");
      case NodeType::ThemeDef: return named("theme");
      case NodeType::KindDef: return named("kind");
      case NodeType::StyleBlock: return "the style block";
      default: return "a block";
    }
  }

  static bool is_body(NodeType t) {
    return t == NodeType::ModelBody || t == NodeType::ViewBody || t == NodeType::SeqBody || t == NodeType::StyleBody ||
           t == NodeType::ThemeBody || t == NodeType::KindBody;
  }

  /// A hint for a habit from another language, by the token it stumbles on; empty when none fits.
  [[nodiscard]] std::string habit_hint(const Node& parent, const Lexeme* found) const {
    std::string_view t = token_text(found);
    bool in_style = parent.type == NodeType::StyleBody || parent.type == NodeType::ThemeBody ||
                    parent.type == NodeType::KindBody || parent.type == NodeType::StyleDecl;
    if (t == ":") {
      // A word, a colon and a word, spaced (`uml : class`): a library's name written apart.
      const Lexeme* begin = tokens_ ? tokens_->data() : nullptr;
      const Lexeme* end = begin ? begin + tokens_->size() : nullptr;
      if (found && begin && found != begin && found + 1 != end && (found - 1)->kind == Lexeme::Kind::Identifier &&
          (found + 1)->kind == Lexeme::Kind::Identifier && used_alias(token_text(found - 1)))
        return "a library's name is written alias:name, with no space: " + std::string(token_text(found - 1)) +
               ':' + std::string(token_text(found + 1));
      return in_style ? "write key value without a colon, as fill \"#ffffff\""
                      : "a label needs no colon: a -> b \"label\"";
    }
    if (t.starts_with('#'))
      return in_style ? "quote a colour, as fill \"#438dd5\"" : "comments start with // or /*";
    if (t == ";") return "statements need no ;";
    if (t == ",") return parent.type == NodeType::ViewBody || parent.type == NodeType::Include ||
                                 parent.type == NodeType::Exclude
                             ? "names in a list are separated by spaces: include a b"
                             : "";
    if (t == "<" || t == "-") return "write a <- b as b -> a";
    return "";
  }

  /// What a statement cut short at child `index` of `parent` still needs; empty when unknown.
  [[nodiscard]] std::string expected(const Node& parent, std::size_t index, const Lexeme* found = nullptr) const {
    const Node* prev = index > 0 ? &parent.children[index - 1] : nullptr;
    auto prev_is = [&](std::string_view word) { return prev && text(*prev) == word; };
    switch (parent.type) {
      case NodeType::ElementDecl:
        return prev_is("=") ? "an element kind after =, such as container" : "= and an element kind";
      case NodeType::Relationship:
        if (!parent.child(NodeType::Arrow))
          return "an arrow (->, ->>, <-> or -[kind]->) after \"" + std::string(prev ? text(*prev) : "") + "\"";
        return "an element after the arrow";
      case NodeType::Message:
        return parent.child(NodeType::MessageArrow) ? "a participant after the arrow"
                                                    : "an arrow (->, ->> or -->) after the participant";
      case NodeType::QualifiedName: return "a name after \".\"";
      case NodeType::Coord:
        if (prev && prev->type == NodeType::Number) return "\",\" and a second number (x, y)";
        return "a number";
      case NodeType::Pin: return "below, above, left of, right of or at after the element";
      case NodeType::Include:
      case NodeType::Exclude:
        if (found && (found->kind == Lexeme::Kind::Identifier || token_text(found) == "*") &&
            line_of(found->from) != line_of(parent.from))
          return "*, an element, a kind or tag \"…\" on the line of " + std::string(text(*parent.first_child())) +
                 " (a list of names ends with its line)";
        return "*, an element, a kind or tag \"…\"";
      case NodeType::LayoutStmt:
        return prev_is("of") ? "the container whose children it lays out, as `layout of api direction right`"
                             : "a layout: layered, tree, grid, radial, force, fixed or sequence, or `of` and a container";
      case NodeType::UseDecl: return prev_is("as") ? "a name after as" : "a library in quotes, such as \"aws-icons@^1\"";
      case NodeType::ThemeDecl:
      case NodeType::ThemeBase: return "a theme name";
      case NodeType::NotationDecl: return "a library's notation, such as er:chen";
      case NodeType::ThemeDef: return "the theme's name";
      case NodeType::KindDef: return "the kind's name";
      case NodeType::KindBase: return "the kind it is a kind of after =, such as process";
      case NodeType::ViewBlock: return prev_is("of") ? "the element the view is of" : "the view's name";
      case NodeType::StyleBlock:
      case NodeType::StyleSelector: return "what the block styles: *, a kind, relationship or tag \"…\"";
      case NodeType::StyleDecl: return "a value after the key, as fill \"#ffffff\"";
      case NodeType::Classifier:
      case NodeType::Tag:
      case NodeType::Description:
      case NodeType::StyleProp:
        return "text in quotes after " + std::string(text(*parent.first_child()));
      case NodeType::Prop: return "a key and a value in quotes, as prop \"owner\" \"Ann\"";
      case NodeType::Shape: return "a shape after shape, such as cylinder";
      case NodeType::Group: return "a label in quotes after group";
      case NodeType::Port: return "the port's name";
      case NodeType::Route: return "the line to route: a -> b or a relationship's name";
      case NodeType::Connector:
        return parent.child(NodeType::String)
                   ? "the line drawn as connectors: a -> b or a relationship's name"
                   : "the connectors' label in quotes, then their line: connector \"A\" a -> b";
      case NodeType::Align:
      case NodeType::Order:
        if (found && found->kind == Lexeme::Kind::Identifier && line_of(found->from) != line_of(parent.from))
          return "two elements or more on the line of " + std::string(text(*parent.first_child())) +
                 " (a list of names ends with its line)";
        return "two elements or more";
      case NodeType::Around:
        if (found && found->kind == Lexeme::Kind::Identifier && line_of(found->from) != line_of(parent.from))
          return "the elements on the line of around (a list of names ends with its line)";
        return "the elements the box goes around";
      case NodeType::Resize: return "a width and a height, as size a 160, 80";
      case NodeType::Rotate: return "an angle in degrees, as rotate a 30";
      // The text comes first: note "…" over a, ref "…" over a b.
      case NodeType::SeqNote:
        // In the old order the position is there and the text is what is missing.
        return prev_is("note") || parent.child(NodeType::NoteOver) || parent.child(NodeType::NoteSide)
                   ? "the note's text in quotes, as note \"…\" over a"
                   : "over, left of or right of";
      case NodeType::Activate:
      case NodeType::Deactivate:
      case NodeType::Destroy: return "a participant";
      case NodeType::TimeConstraint:
        return prev_is("at") ? "a message's name" : "";
      case NodeType::DurationConstraint:
        return prev_is("from") || prev_is("to") ? "a message's name" : "";
      case NodeType::GeneralOrder:
        return prev_is("before") ? "a message's name" : "";
      case NodeType::Ref:
        return prev_is("ref") || (parent.child(NodeType::QualifiedName) && !parent.child(NodeType::Label))
                   ? "the label in quotes, as ref \"…\" over a b"
                   : "over and the participants";
      case NodeType::ViewNote:
      case NodeType::ViewText: return "the text in quotes";
      case NodeType::ViewBox: return "around and the elements, or at x, y size w, h";
      case NodeType::ViewLegend: return "an element, as legend below a";
      case NodeType::Placement: return "of and an element, as left of a";
      case NodeType::Size: return "a width and a height";
      default: return "";
    }
  }

  /// The message for a statement cut short: what it still needs and what came instead.
  /// `look_owner` is the id a look written here belongs to, empty for the model's own body, or
  /// nothing where a look belongs to no element (a group's body).
  std::string missing_message(const Node& parent, std::size_t index, const Node* outer, const Node* top,
                              const Lexeme* found, const std::optional<std::string>& look_owner) {
    std::string_view word = token_text(found);
    if (is_body(parent.type)) {
      bool opened = !parent.children.empty() && parent.children.front().type == NodeType::Punct &&
                    text(parent.children.front()) == "{";
      if (!opened) {
        if (outer && outer->type == NodeType::Frame)
          return "Expected { after the frame, found " + describe(found) + "; frames use braces: alt \"ok\" { … } else \"failed\" { … }";
        if (found && found->kind == Lexeme::Kind::String && top && top->type == NodeType::ViewBlock)
          return "A view has no title; write it in the view as text " + std::string(word) + " (expected {)";
        return "Expected { to open the block, found " + describe(found);
      }
      std::string out = block_name(top) + " is not closed: add } " + (found ? "before " + describe(found) : "at the end");
      out[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(out[0])));
      return out;
    }
    if (parent.type == NodeType::Relationship && !parent.child(NodeType::Arrow)) {
      const Node* first = parent.child(NodeType::QualifiedName);
      std::string w = first ? std::string(text(*first)) : "";
      std::optional<std::string> clause = clause_meant(w, found && found->kind == Lexeme::Kind::String);
      if (clause) return "Unknown clause \"" + w + "\"; did you mean " + *clause + "?";
      if (is_builtin_kind(w) && found && found->kind == Lexeme::Kind::Identifier)
        return "A declaration starts with its name: " + std::string(word) + " = " + w + " \"…\"";
      // `a = process { fill "#f00" }`, a decoration's block written on an element: a body holds
      // children, and the element's look goes in a style rule (principle 1). Only a key with its
      // value on the same line, so that a half-typed declaration is not read as a look.
      if (look_owner && first && found && found->kind != Lexeme::Kind::Punct &&
          found->kind != Lexeme::Kind::Invalid && line_of(found->from) == line_of(first->from)) {
        const auto& keys = element_style_keys();
        if (std::find(keys.begin(), keys.end(), w) != keys.end()) {
          // The value is the tokens to the end of the line or to any punctuation (`}`, an
          // arrow, `,` …) or a stray character; the lexer keeps comments out and a `}` inside a string in it.
          std::string entry = w;
          const auto line = line_of(first->from);
          for (const Lexeme* t = found; t != tokens_->data() + tokens_->size() && line_of(t->from) == line &&
                                        t->kind != Lexeme::Kind::Punct && t->kind != Lexeme::Kind::Invalid;
               ++t)
            entry += " " + std::string(token_text(t));
          if (look_owner->empty())
            return "A look goes in a style rule, not in the model: write style * { " + entry +
                   " }, or a rule that names a kind or an element";
          return element_look_message(*look_owner, entry);
        }
      }
      if (word == "-" && found && first && found->from == first->to)
        return "A name cannot hold -: write " + w + "_" + std::string(token_text(token_at(found->to))) + " instead";
    }
    std::string what = expected(parent, index, found);
    // A name a step ends in is on its line: what the next line starts with is beside the point.
    const bool ends_in_name = parent.type == NodeType::Activate || parent.type == NodeType::Deactivate ||
                              parent.type == NodeType::Destroy || parent.type == NodeType::TimeConstraint ||
                              parent.type == NodeType::DurationConstraint || parent.type == NodeType::GeneralOrder;
    if (ends_in_name && !what.empty() && found && line_of(found->from) != line_of(parent.from))
      return "Expected " + what + " on the same line";
    std::string out = what.empty() ? "Syntax error: incomplete statement" : "Expected " + what + ", found " + describe(found);
    std::string hint = habit_hint(parent, found);
    return hint.empty() ? out : out + "; " + hint;
  }

  /// The names elements and kinds are declared with, read from the tree once, at the first list
  /// hint: syntax errors come before the model is lowered.
  struct DeclaredNames {
    std::unordered_set<std::string_view> elements, kinds;
  };
  const DeclaredNames& declared_names() {
    if (!declared_names_) {
      auto& names = declared_names_.emplace();
      walk(result_.tree.root, [&](const Node& n) {
        if (n.type == NodeType::ElementDecl || n.type == NodeType::KindDef)
          if (const Node* name = n.child(NodeType::Name))
            (n.type == NodeType::KindDef ? names.kinds : names.elements).insert(text(*name));
        return true;
      });
    }
    return *declared_names_;
  }
  std::optional<DeclaredNames> declared_names_;

  /// The keyword of the list statement (`include`, `align`, …) on the line before `found`, when
  /// `found` is what the list takes, written on as if the list went on: an element's name, or
  /// for include and exclude a kind, `*`, `**` or `tag`. A misspelled statement (`pinn a below
  /// b`) is not. Only on the error path.
  [[nodiscard]] std::optional<std::string> list_before(const Node& parent, const Lexeme* found) {
    if (!found) return std::nullopt;
    const std::string_view word = token_text(found);
    const bool star = word == "*" || word == "**";
    if (found->kind != Lexeme::Kind::Identifier && !star) return std::nullopt;
    const Node* before = nullptr;
    for (const auto& c : parent.children)
      if (c.to <= found->from && c.type != NodeType::Error) before = &c;
    if (!before || before->children.empty()) return std::nullopt;
    const bool selection = before->type == NodeType::Include || before->type == NodeType::Exclude;
    if (before->type == NodeType::ViewBox && before->child(NodeType::Around)) {
      if (!declared_names().elements.contains(word)) return std::nullopt;
      return std::string("around");
    }
    if (!selection && before->type != NodeType::Align && before->type != NodeType::Order) return std::nullopt;
    const DeclaredNames& names = declared_names();
    const bool takes = names.elements.contains(word) ||
                       (selection && (star || word == kTagKeyword || is_builtin_kind(word) || names.kinds.contains(word)));
    if (!takes) return std::nullopt;
    return std::string(text(before->children.front()));
  }

  /// The message for skipped input inside `parent`.
  std::string unexpected_message(const Node& parent, const Lexeme* found) {
    std::string out = "Unexpected " + describe(found);
    std::string_view word = token_text(found);
    std::string hint = habit_hint(parent, found);
    if (hint.empty()) {
      switch (parent.type) {
        case NodeType::Document:
          hint = word == "notation" ? "notation goes in a view: view … { notation alias:name }"
                 : found && found->kind == Lexeme::Kind::Identifier
                     ? "elements and relationships go inside model { … }"
                     : "expected use, theme, kind, style, model or view";
          break;
        case NodeType::ModelBody:
          if (word == "->" || word == "-->" || word == "->>" || word == "<->" || word == "-[" || word == "<-[")
            hint = "one relationship per statement: write each arrow on its own line";
          else if (found && found->kind == Lexeme::Kind::String)
            hint = "an element has one label; add more text with description \"…\" or classifier \"…\"";
          else
            hint = "expected an element (name = kind \"Label\") or a relationship (a -> b)";
          break;
        case NodeType::ViewBody:
          if (word == "title")
            hint = "a view has no title; write one as text \"…\"";
          else if (word == "sequence")
            hint = "steps live in a scenario in the model (name = scenario { … }), drawn by view … of name";
          else if (direction_named(word))
            hint = "a direction follows the word direction: layout layered direction " + std::string(word);
          else if (auto list = list_before(parent, found))
            hint = "a list of names ends with its line: write them on the line of " + *list;
          else
            hint = "expected a view statement, such as include, layout, pin or route";
          break;
        case NodeType::SeqBody:
          hint = word == "end" || word == "else"
                     ? "frames use braces: alt \"ok\" { … } else \"failed\" { … }"
                 : word == "autonumber"
                     ? "autonumber goes in the scenario's view"
                     : "expected a message (a -> b \"label\") or a step such as note, activate or alt";
          break;
        case NodeType::StyleBody: hint = "expected key value, such as fill \"#ffffff\""; break;
        case NodeType::ThemeBody: hint = "expected key value, or a style rule such as style * { fill \"#ffffff\" }"; break;
        case NodeType::KindBody: hint = "expected shape and a shape name, or key value"; break;
        default: break;
      }
    }
    return hint.empty() ? out : out + "; " + hint;
  }

  /// Reports every error node: one message per line (the first mistake on it), saying what the
  /// parser expected and what it found instead.
  void syntax_errors() {
    const auto& open = result_.tree.unclosed_block_string;
    // An unclosed block string runs to the end of the text, so its error marks only its opening.
    if (open)
      report(Severity::Error, {*open, static_cast<std::uint32_t>(*open + kBlockQuote.size())},
             "Unclosed block string: end it with \"\"\"");
    std::optional<std::size_t> last_line;
    // The names of the element declarations around a node, as the lowering builds ids (a group
    // adds no level), and what owns each block around it: an element, a group or a scenario.
    std::vector<std::string> scope;
    std::vector<NodeType> owners;
    auto visit = [&](const auto& self, const Node& parent, const Node* outer, const Node* top) -> void {
      for (std::size_t i = 0; i < parent.children.size(); ++i) {
        const Node& node = parent.children[i];
        const Node* top_here = parent.type == NodeType::Document ? &node : top;
        if (node.type != NodeType::Error) {
          const Node* name = node.type == NodeType::ElementDecl ? node.child(NodeType::Name) : nullptr;
          const bool other = node.type == NodeType::Group || node.type == NodeType::Scenario;
          if (name) scope.emplace_back(text(*name));
          if (name || other) owners.push_back(node.type);
          self(self, node, &parent, top_here);
          if (name || other) owners.pop_back();
          if (name) scope.pop_back();
          continue;
        }
        std::string_view t = trim(text(node));
        std::uint32_t to = node.to > node.from
                               ? node.to
                               : std::min<std::uint32_t>(node.from + 1, static_cast<std::uint32_t>(src_.size()));
        // An error that runs into the unclosed string stops where it opens; the string has its own.
        if (open && node.from < *open && to > *open) to = *open;
        // The error nodes at its opening (the value missing just before it, and the string itself)
        // need no error of their own.
        auto first = static_cast<std::uint32_t>(t.empty() ? node.from : t.data() - src_.data());
        // Nor does what lies after it: the string runs to the end, so a `}` missing there is in it.
        if (open && first >= *open) continue;
        const Lexeme* found = token_at(first);
        if (open && found && found->from == *open) continue;
        // One message for each mistake: the rest of its line follows from it.
        std::size_t line = line_of(first);
        if (last_line && *last_line == line) continue;
        last_line = line;
        report(Severity::Error, {node.from, to},
               t.empty() ? missing_message(parent, i, outer, top, found, look_owner(scope, owners, parent, outer))
                         : unexpected_message(parent, found));
      }
    };
    visit(visit, result_.tree.root, nullptr, nullptr);
  }

  /// Whose look the statement `stmt` in `body` would be, were it a `key value`: the element whose
  /// body it is in, or the element declared just before it on its line (`db = process "A" fill
  /// "#f00"`, in a group's body too); empty in the model's own body, and nothing for a statement
  /// on its own line in a group's or a scenario's body, or after anything else.
  std::optional<std::string> look_owner(const std::vector<std::string>& scope, const std::vector<NodeType>& owners,
                                        const Node& stmt, const Node* body) {
    const Lexeme* found = token_at(stmt.from);
    if (!found) return std::nullopt;
    std::vector<std::string> path = scope;
    const Lexeme* prev = found != tokens_->data() ? found - 1 : nullptr;
    if (prev && line_of(prev->from) == line_of(found->from) &&
        !(prev->kind == Lexeme::Kind::Punct && token_text(prev) == "{")) {
      // After something on the same line: only a declaration's look, written without braces.
      const Node* before = nullptr;
      if (body)
        for (const auto& c : body->children) {
          if (c.to > found->from) break;
          before = &c;
        }
      const Node* name = before && before->type == NodeType::ElementDecl ? before->child(NodeType::Name) : nullptr;
      if (!name || before->to != prev->to) return std::nullopt;
      path.emplace_back(text(*name));
      return join(path, ".");
    }
    if (!owners.empty() && owners.back() != NodeType::ElementDecl) return std::nullopt;
    return join(path, ".");
  }

  std::optional<std::vector<std::string>> qualified(const Node* node) const {
    if (!node) return std::nullopt;
    std::vector<std::string> out;
    for (const Node* id : node->all(NodeType::Identifier)) out.emplace_back(text(*id));
    return out;
  }

  /// Resolves a dotted reference from the innermost scope outwards.
  std::optional<Endpoint> resolve(const std::vector<std::string>& path,
                                  const std::vector<std::string>& scope) const {
    for (std::size_t i = scope.size() + 1; i-- > 0;) {
      std::vector<std::string> full(scope.begin(), scope.begin() + static_cast<std::ptrdiff_t>(i));
      full.insert(full.end(), path.begin(), path.end());
      std::string id = join(full, ".");
      if (result_.model.elements.contains(id)) return Endpoint{std::move(id)};
    }
    return std::nullopt;
  }

  /// Whether a name is written with a library's colon (`uml:class`): it never names an element.
  [[nodiscard]] bool library_spelled(const Node& node) const {
    const Node* punct = node.child(NodeType::Punct);
    return punct && text(*punct) == ":";
  }

  /// What an element's place says of a library's name: a used alias's is a kind, else the colon
  /// stands where an id takes a dot.
  [[nodiscard]] std::string not_an_element(const Node& node) const {
    const std::string name = written(node);
    const Node* first = node.first_child();
    if (first && used_alias(text(*first)))
      return "\"" + name + "\" is a library's name, not an element";
    std::string id = name;
    std::replace(id.begin(), id.end(), ':', '.');
    return "\"" + name + "\" is not an element's id: a dot joins an element's id, as in " + id +
           ", and a colon follows a library's alias";
  }

  std::optional<ElementId> resolve_element(const Node& node, const std::vector<std::string>& scope,
                                          bool lines = false) {
    auto path = qualified(&node);
    if (!path || path->empty()) return std::nullopt;
    if (dotted_library_names_.contains(node.from)) return std::nullopt;  // reported as the old spelling
    if (library_spelled(node)) {
      report(Severity::Error, span(node), not_an_element(node));
      return std::nullopt;
    }
    auto found = resolve(*path, scope);
    if (!found) {
      report(Severity::Error, span(node), unknown_element(written(node), false, lines));
      return std::nullopt;
    }
    referenced(node, *found);
    return found->element;
  }

  /// An element's `on` clauses, resolved once every element is declared (the element one names
  /// may come later in the file) and the lines are lowered (one may name a line).
  struct PendingOn {
    ElementId element;
    std::vector<const Node*> clauses;  // in the order written
    std::vector<std::string> scope;
  };

  /// Warns at each clause after the first of a clause that holds one value, `keyword`, written
  /// more than once: the clauses up to the one that counts (`counted`) are set again by it, and
  /// those after it lost.
  void report_repeats(std::span<const Node* const> clauses, std::size_t counted, std::string_view keyword) {
    for (std::size_t i = 1; i < clauses.size(); ++i)
      report(Severity::Warning, span(*clauses[i]),
             "`" + std::string(keyword) + "` is already set" +
                 (i <= counted ? " here; the last one wins" : " above; remove one"));
  }

  /// Whether an `on` clause's value names a line rather than an element.
  [[nodiscard]] bool on_names_line(const Node& value, const std::vector<std::string>& scope) const {
    if (line_names_.empty()) return false;
    auto path = qualified(&value);
    return path && path->size() == 1 && names_a_line(path->front()) && !resolve(*path, scope);
  }

  /// Attaches an element by its `on` clauses (PendingOn), once the elements are declared and the
  /// lines lowered. Every clause is checked, in the order written, so each reports its errors and
  /// records its references; the last that can attach the element counts, as for any clause that
  /// holds one value. Only that one is checked against the attachments made so far (one attached
  /// to this element in turn), since the others attach nothing.
  void resolve_on(const PendingOn& pending) {
    struct Target {
      std::size_t clause;
      std::optional<ElementId> host;
      std::optional<RelationshipId> line;
    };
    std::vector<Target> targets;  // the clauses that name something the element can be on
    for (std::size_t i = 0; i < pending.clauses.size(); ++i) {
      const Node& value = *pending.clauses[i]->last_child();
      if (on_names_line(value, pending.scope)) {
        if (auto line = on_line_target(value)) targets.push_back({i, std::nullopt, std::move(line)});
      } else if (auto host = on_target(pending.element, value, pending.scope)) {
        targets.push_back({i, std::move(host), std::nullopt});
      }
    }
    // The last one that makes no loop of attachments counts.
    const Target* counted = nullptr;
    for (auto t = targets.rbegin(); t != targets.rend() && !counted; ++t)
      if (!t->host || !attached_to(*t->host, pending.element, *pending.clauses[t->clause]->last_child())) counted = &*t;
    report_repeats(pending.clauses, counted ? counted->clause : pending.clauses.size() - 1, "on");
    const Element* e = model().elements.find(pending.element);
    if (!counted || !e) return;
    // An element is on an element or on a line, never both.
    Element updated = *e;
    updated.on = counted->host;
    updated.on_relationship = counted->line;
    model().elements.set(pending.element, std::move(updated));
  }

  /// The element `value` names for an `on` clause of `element`: one other than itself and its
  /// own descendants. Nothing, with the error, when it cannot be.
  std::optional<ElementId> on_target(const ElementId& element, const Node& value, const std::vector<std::string>& scope) {
    auto host = resolve_element(value, scope, true);  // an unknown name is reported
    if (!host) return std::nullopt;
    if (is_within(*host, element)) {
      report(Severity::Error, span(value), "An element cannot be attached to itself or to what it contains");
      return std::nullopt;
    }
    return host;
  }

  /// Whether `host` is attached, through the attachments made so far, to `element`, which then
  /// cannot be attached to it: reported at `value`.
  [[nodiscard]] bool attached_to(const ElementId& host, const ElementId& element, const Node& value) {
    for (std::optional<ElementId> at = host; at;) {
      if (*at == element) {
        report(Severity::Error, span(value),
               "\"" + host + "\" is attached to \"" + element + "\" already, so this cannot be attached to it");
        return true;
      }
      const Element* next = model().elements.find(*at);
      at = next ? next->on : std::nullopt;
    }
    return false;
  }

  /// The groups an `in` clause names, resolved: each an element, not the item itself, what
  /// contains it or what it contains, and named once. `id` is the element's id, or empty for a
  /// line. A name that breaks a rule is reported and left out.
  /// `facts` are the item's (and `owner` what to call it): a fact written after the list reads as
  /// more groups, which the error says, with the word its value took.
  std::vector<ElementId> groups_in(const Node& clause, const std::vector<std::string>& scope, std::string_view id,
                                   std::span<const FactSpec> facts = {}, std::string_view owner = {}) {
    std::vector<ElementId> out;
    bool fact_value = false;  // the next name is the value of a fact written after the list
    std::vector<std::string_view> fact_names;  // for a name close to a fact's, once per clause
    for (const auto& f : facts) fact_names.push_back(f.name);
    for (const Node* name : clause.all(NodeType::QualifiedName)) {
      if (std::exchange(fact_value, false)) continue;
      // A fact's name (or one close to it) first, which few groups' names are: the path only then.
      if (!facts.empty()) {
        const std::string_view word = text(*name);
        const FactSpec* spec = find_fact_spec(facts, word);
        const std::optional<std::string> near = spec ? std::nullopt : closest(word, fact_names);
        if (spec || near)
          if (auto path = qualified(name); path && path->size() == 1 && !resolve(*path, scope)) {
            if (spec) {
              report(Severity::Error, span(*name),
                     "`" + spec->name + "` is a fact of " + std::string(owner) + ": write it before `in`");
              // Its value is no group: skipped, as the error says what it is.
              fact_value = spec->type != FactType::Text;
            } else {
              // A guess: the next name is still read as a group, and reported if it is none.
              report(Severity::Error, span(*name),
                     "Unknown element \"" + std::string(word) + "\"; or write the fact `" + *near + "` before `in`");
            }
            continue;
          }
      }
      auto group = resolve_element(*name, scope);  // an unknown name is reported
      if (!group) continue;
      if (!id.empty() && (is_within(id, *group) || is_within(*group, id))) {
        report(Severity::Error, span(*name),
               *group == id ? std::string("An element cannot be in itself")
               : is_within(id, *group)
                   ? "\"" + std::string(id) + "\" is inside \"" + *group + "\" already; `in` is for a group that does not own it"
                   : "An element cannot be in what it contains");
        continue;
      }
      if (const Element* g = model().elements.find(*group); g && is_port(g->kind)) {
        report(Severity::Error, span(*name), "Port \"" + *group + "\" holds nothing, so nothing can be in it");
        continue;
      }
      if (std::find(out.begin(), out.end(), *group) != out.end()) {
        report(Severity::Warning, span(*name), "\"" + *group + "\" is named twice; remove one");
        continue;
      }
      out.push_back(std::move(*group));
    }
    return out;
  }

  /// A clause that may be a group's name cut off an `in` list (`in g source`, with a group named
  /// `source`): reported once every element is declared, with the message for that mistake when
  /// an element has that name, or else with its own.
  struct PendingCutShort {
    Span at;
    std::string word;
    Severity severity;
    std::string otherwise;
  };

  /// Reports `otherwise` for clause `c`, one of `parent`'s children, or defers it when `c`
  /// directly follows an `in` list on its line: its word may be a group's name.
  void report_after_in(const Node& parent, const Node& c, Severity severity, std::string otherwise) {
    const bool after_in = &c != &parent.children.front() && (&c - 1)->type == NodeType::In &&
                          line_of((&c - 1)->from) == line_of(c.from) && c.first_child();
    if (!after_in) {
      report(severity, span(c), std::move(otherwise));
      return;
    }
    pending_cut_short_.push_back({span(c), std::string(text(*c.first_child())), severity, std::move(otherwise)});
  }

  void resolve_cut_short(const PendingCutShort& pending) {
    bool top_level = false;
    bool nested = false;
    for (const auto& e : model().elements) {
      if (e.id == pending.word) top_level = true;
      else if (e.id.size() > pending.word.size() && e.id.ends_with(pending.word) &&
               e.id[e.id.size() - pending.word.size() - 1] == '.')
        nested = true;
    }
    if (!top_level && !nested) {
      report(pending.severity, pending.at, pending.otherwise);
      return;
    }
    report(Severity::Error, pending.at,
           "`" + pending.word + "` after the first group of `in` starts a clause: write the group `" + pending.word +
               "` first (`in " + pending.word + " …`)" + (top_level ? "" : " or by a longer path with a `.`"));
  }

  /// An element's `in` clause, resolved once every element is declared.
  struct PendingIn {
    ElementId element;
    std::vector<const Node*> clauses;  // its `in` clauses, in the order written
    std::vector<std::string> scope;
  };

  /// Puts an element in the groups of its `in` clauses. Every clause is checked, in the order
  /// written; the last one that names a group it can be in counts, as for any clause that holds
  /// one value.
  void resolve_in(const PendingIn& pending) {
    const Element* e = model().elements.find(pending.element);
    if (e && is_port(e->kind)) {
      for (const Node* clause : pending.clauses)
        report(Severity::Error, span(*clause), "A port sits on its owner's edge, so it is in no group: put `in` on its owner");
      return;
    }
    const KnownFacts* facts = e ? &element_known(e->written_kind()) : nullptr;
    std::optional<std::size_t> counted;
    std::vector<ElementId> kept;
    for (std::size_t i = 0; i < pending.clauses.size(); ++i)
      if (auto groups = groups_in(*pending.clauses[i], pending.scope, pending.element,
                                  facts ? std::span<const FactSpec>(facts->specs) : std::span<const FactSpec>(),
                                  e ? std::string_view(e->written_kind()) : std::string_view());
          !groups.empty()) {
        counted = i;
        kept = std::move(groups);
      }
    report_repeats(pending.clauses, counted.value_or(pending.clauses.size() - 1), "in");
    if (!e || !counted) return;
    Element updated = *e;
    updated.member_of = std::move(kept);
    model().elements.set(pending.element, std::move(updated));
  }

  /// The line `value` names for an `on` clause (`on enrol`: an association class), its reference
  /// recorded. Nothing, with the error, when it has an error of its own.
  std::optional<RelationshipId> on_line_target(const Node& value) {
    std::string name = qualified(&value)->front();
    if (!model().relationships.contains(name)) {
      report(Severity::Error, span(value), "\"" + name + "\" is a line with an error, so nothing is attached to it");
      return std::nullopt;
    }
    Endpoint line;
    line.relationship = name;
    referenced(value, line);
    return name;
  }

  /// The error for a reference to no element: with the element it likely misspells, or else (for
  /// a relationship in the model) how to declare one.
  /// `lines`: where a named line may be written too (a line's end, an `on`).
  [[nodiscard]] std::string unknown_element(const std::string& name, bool in_model = false, bool lines = false) {
    for (const auto& id : scenario_ids_)
      if (id == name || (id.size() > name.size() && id.ends_with(name) && id[id.size() - name.size() - 1] == '.'))
        return "\"" + name + "\" is a scenario, not an element; a view draws it: view … of " + id;
    // Renaming an element makes every reference to it unknown at once, so the suggestion is
    // worked out once per name; the names are gathered again only when elements were added.
    // Lowering adds elements and replaces them under the same id (`in`, `on`, …), but never
    // removes or renames one, so the ids stay the same until the count changes. The names are
    // copies: a replaced element frees its id, so views into the ids would dangle.
    const auto& elements = result_.model.elements;
    if (element_names_for_ != elements.size()) {
      element_names_.clear();
      near_element_.clear();
      for (const auto& e : elements) {
        element_names_.push_back(e.id);
        if (auto dot = e.id.rfind('.'); dot != std::string::npos) element_names_.push_back(e.id.substr(dot + 1));
      }
      element_names_for_ = elements.size();
    }
    auto it = near_element_.find(name);
    if (it == near_element_.end()) {
      // Each distinct unknown name costs a pass over every element, so a file with very many
      // (one pasted from elsewhere) gets suggestions for the first ones only.
      std::optional<std::string> near;
      if (near_element_.size() < kMaxElementSuggestions) {
        // A nested element's own name, written where it does not resolve: suggest its full id.
        for (const auto& e : elements)
          if (e.id.size() > name.size() && e.id.ends_with(name) && e.id[e.id.size() - name.size() - 1] == '.') {
            near = e.id;
            break;
          }
        if (!near) near = closest(name, element_names_);
      }
      it = near_element_.emplace(name, std::move(near)).first;
    }
    // A line's name is mentioned only where one can be written and the file names lines.
    const bool line_here = lines && !line_names_.empty();
    lines = line_here && name.find('.') == std::string::npos;
    std::string message = std::string(lines ? "Unknown element or line" : "Unknown element") + " \"" + name + "\"";
    if (it->second) return message + "; did you mean " + *it->second + "?";
    if (lines)
      if (auto near = closest(name, line_names_)) return message + "; did you mean " + *near + "?";
    // `on s.enrol` for a line declared in block `s`: a line is named by its name alone.
    if (auto dot = name.rfind('.');
        line_here && dot != std::string::npos && names_a_line(std::string_view(name).substr(dot + 1)))
      return message + "; a line is named by its name alone: " + name.substr(dot + 1);
    if (!in_model || name.find('.') != std::string::npos) return message;
    return message + "; declare it in the model first, as " + name + " = container \"" + name + "\"";
  }

  /// Notes where a resolved reference is written, for renames.
  void referenced(const Node& node, const Endpoint& target) {
    auto& map = result_.source_map;
    std::size_t first = map.reference_parts.size();
    for (const Node& c : node.children)
      if (c.type == NodeType::Identifier) map.reference_parts.push_back(span(c));
    map.references.push_back({static_cast<std::uint32_t>(first),
                              static_cast<std::uint32_t>(map.reference_parts.size() - first), target});
  }

  /// A `prop` clause of `decl`, an element's declaration or (`on_line`) a relationship's. The keys
  /// the member, multiplicity and `on` clauses replaced are errors that show the clause to write.
  void prop(const Node& node, Properties& into, const Node& decl, bool on_line) {
    auto strings = node.all(NodeType::String);
    if (strings.size() < 2) return;
    std::string key = unquote(text(*strings[0]));
    std::string value = unquote(text(*strings[1]));
    if (auto clause = member_clause_for(key, value, decl, on_line)) {
      report(Severity::Error, span(node), "\"" + key + "\" is written as a clause now: " + *clause);
      return;
    }
    if (auto message = bpmn_fact_for(key, value, on_line)) {
      // Whether the element's kind has the fact is known once every kind is declared.
      if (!on_line && bpmn_element_fact(key))
        pending_bpmn_props_.push_back({span(node), key, value, &decl, std::move(*message), false});
      else
        report(Severity::Error, span(node), *message);
      return;
    }
    // A BPMN attribute of the schema in either spelling, and the BPMN type of an element, are
    // checked against the kind. A vendor's attribute (camunda:assignee) is never reported, and an
    // unprefixed `bpmn.id` always holds, so neither is queued.
    const bool kept = key.starts_with("bpmn.attr.");
    if ((!on_line && key == "bpmn.element") ||
        (key != "bpmn.id" && key.starts_with("bpmn.") &&
         library::bpmn_standard_attribute(std::string_view(key).substr(kept ? 10 : 5))))
      pending_bpmn_props_.push_back({span(node), key, value, &decl, "", on_line});
    if (into.find(key))
      report(Severity::Warning, span(node), "`prop " + quote(key) + "` is already set here; the last one wins");
    into.set(std::move(key), std::move(value));
  }

  /// The element fact, or (`kind`) the kind, that a retired `prop "bpmn.…"` key of an element
  /// became; nothing for another key.
  static std::optional<std::string_view> bpmn_element_fact(std::string_view key) {
    constexpr std::pair<std::string_view, std::string_view> kFacts[] = {
        {"bpmn.loop", "loop"},
        {"bpmn.loopType", "loop"},
        {"bpmn.eventDefinitions", "trigger"},
        {"bpmn.parallelMultiple", "trigger"},
        {"bpmn.isInterrupting", "interrupting"},
        {"bpmn.cancelActivity", "interrupting"},
        {"bpmn.isForCompensation", "compensation"},
        {"bpmn.instantiate", "instantiate"},
        {"bpmn.eventGatewayType", "parallel"},
        {"bpmn.isCollection", "collection"},
        {"bpmn.initiatingParticipantRef", "initiator"},
        {"bpmn.triggeredByEvent", "kind"}};
    for (const auto& [k, fact] : kFacts)
      if (k == key) return fact;
    return std::nullopt;
  }

  /// The document's alias for the bpmn library; `bpmn` when it uses none.
  std::string bpmn_alias() const {
    if (result_.model.libraries)
      for (const auto& use : *result_.model.libraries)
        if (use.name == "bpmn") return use.alias;
    return "bpmn";
  }

  /// The bpmn library's kind a kind is, without the library's `alias` (`usertask`); none for another.
  static std::optional<std::string> bpmn_kind_of(std::string_view lineage_root, std::string_view alias) {
    const auto dot = lineage_root.find(':');
    if (dot == std::string_view::npos || lineage_root.substr(0, dot) != alias) return std::nullopt;
    return std::string(lineage_root.substr(dot + 1));
  }

  /// Of the bpmn library's lines, only an association may end on a line (a note on a sequence
  /// flow); the BPMN export writes any line that ends on one as an association, so a message flow,
  /// data association or conversation link that does is a warning that shows the kind to write.
  void check_bpmn_lines_on_lines() {
    const auto& uses = result_.model.libraries;
    if (!uses) return;
    const auto use = std::ranges::find(*uses, "bpmn", &LibraryUse::name);
    if (use == uses->end()) return;
    const std::string& alias = use->alias;
    for (const Relationship& r : model().relationships) {
      if (!r.kind || (!r.source.relationship && !r.target.relationship)) continue;
      const auto kind = bpmn_kind_of(relationship_kind_root(model().kinds, *r.kind), alias);
      if (!kind || *kind == "association") continue;
      auto source = result_.source_map.relationships.find(r.id);
      if (source == result_.source_map.relationships.end()) continue;
      report(Severity::Warning, source->second.arrow,
             "Only an association ends on a line in BPMN, and the export writes this line as one: write -[" +
                 alias + ":association]->");
    }
  }

  /// The checks of the BPMN keys of an element or a line that depend on its kind, once every kind
  /// is declared:
  /// - a retired `prop "bpmn.…"` of an element is an error that shows the fact or kind to write;
  ///   on a kind of the bpmn library that has no such fact it says to remove it, except an ad-hoc
  ///   sub-process's or a transaction's `triggeredByEvent`, a BPMN attribute no fact holds, which
  ///   the BPMN import keeps as `bpmn.attr.triggeredByEvent`;
  /// - a kept `prop "bpmn.attr.<name>"` is that error where the item's kind of the bpmn library
  ///   says the attribute on its BPMN type (library::bpmn_fact_attribute, the rule the importer
  ///   and the exporter use, on the type library::bpmn_written_type says), so a fact has one
  ///   spelling; and where the export writes the attribute itself (library::bpmn_export_writes,
  ///   which the export reads too: an id, a name, a line's ends, a call activity's calledElement),
  ///   so the export drops no kept attribute it was not told about: the error shows the property
  ///   it reads instead, or the name or label, or says to remove it, and a `bpmn.<name>` the
  ///   export writes from the item alone (a group's categoryValueRef) is the same error; a BPMN
  ///   attribute the export writes back from the import's `bpmn.<name>`
  ///   (library::bpmn_written_back) kept as `bpmn.attr.<name>` is an error that shows
  ///   `bpmn.<name>`, so it has one spelling; a kind from no library gets the type the export
  ///   gives it for these rules, but no fact rule;
  /// - a `bpmn.element` the kind cannot be is a warning, as the export writes the kind's own type.
  void resolve_bpmn_props() {
    if (pending_bpmn_props_.empty()) return;
    const library::LibraryLookup lookup = fact_library_lookup();
    const KindBaseResolver bases = fact_kind_bases();
    const std::string alias = bpmn_alias();
    auto bpmn_kind = [&](const std::string& lineage_root) { return bpmn_kind_of(lineage_root, alias); };
    // The kind as written, and the bpmn library's kind it is built on, if any, of the declaration
    // last seen: its keys are queued together, so these are worked out once for each.
    const Node* seen = nullptr;
    std::string written;
    std::optional<std::string> kind;
    std::optional<std::string_view> type;  // the BPMN type the export writes, if known
    std::optional<std::string> element_prop;  // what `type` may view
    for (const auto& p : pending_bpmn_props_) {
      const std::string said = "\"" + p.key + "\" ";
      const bool kept = p.key.starts_with("bpmn.attr.");
      const std::string name = p.key.substr(kept ? 10 : 5);
      if (p.decl != seen) {
        seen = p.decl;
        written.clear();
        kind.reset();
        type.reset();
        element_prop.reset();
        if (p.on_line) {
          const Node* arrow = p.decl->child(NodeType::Arrow);
          const Node* kind_node = arrow ? arrow->child(NodeType::QualifiedName) : nullptr;
          if (kind_node) kind = bpmn_kind(relationship_kind_root(model().kinds, kind_text(*kind_node)));
          // A data association's type (input or output) no rule here needs.
          if (kind == "association") type = "association";
          else if (kind == "messageflow") type = "messageFlow";
          else if (kind == "conversationlink") type = "conversationLink";
        } else {
          const Node* kind_node = p.decl->child(NodeType::ElementKind);
          written = kind_node ? kind_text(*kind_node) : std::string();
          const auto lineage = kind_lineage(model().kinds, written, bases);
          for (const auto& k : lineage)
            if (k.find(':') != std::string::npos) {
              kind = bpmn_kind(k);
              break;
            }
          // The type the export writes: the kind's, or the one of its types `bpmn.element` names;
          // for a kind from no library, the one the name of the kind it is declared on reads as.
          element_prop = prop_value(*p.decl, "bpmn.element");
          if (kind) type = library::bpmn_written_type(*kind, element_prop ? *element_prop : std::string_view());
          else type = library::bpmn_type_for_generic_kind(lineage.empty() ? written : lineage.back());
        }
      }
      const std::string property = "bpmn." + name;
      // An attribute the export writes itself: the property it reads, or what the item says.
      const auto writes = library::bpmn_export_writes(type, p.on_line, name);
      if (writes == library::BpmnExportWrites::Itself ||
          (kept && writes == library::BpmnExportWrites::FromProperty)) {
        std::string instead = "remove it";
        const bool labelled = p.decl->child(NodeType::Label) != nullptr;
        if (writes == library::BpmnExportWrites::FromProperty && !prop_value(*p.decl, property) &&
            !(name == "messageRef" && has_fact(*p.decl, "message")))
          instead = "write prop \"" + property + "\" " + quote(p.value);
        else if (name == "name" && p.on_line && !labelled && type)  // a line whose type is known
          instead = "write it as the line's label";
        else if (name == "name" && !p.on_line && !labelled && p.decl->child(NodeType::Name))
          instead = "write it as the name: " + std::string(text(*p.decl->child(NodeType::Name))) + " = " +
                    (written.empty() ? std::string() : written + " ") + quote(p.value);
        report(Severity::Error, p.at, said + "is what the BPMN export writes itself: " + instead);
        continue;
      }
      // A message flow's message fact is its messageRef.
      if (!kept && name == "messageRef" && kind == "messageflow" && has_fact(*p.decl, "message")) {
        report(Severity::Error, p.at, said + "is what the message fact says: remove it");
        continue;
      }
      // Any other BPMN attribute the export writes back from the import's `bpmn.<name>` has that
      // one spelling.
      if (kept && library::bpmn_written_back(type, p.on_line, name)) {
        report(Severity::Error, p.at,
               said + "is a BPMN attribute, which the BPMN import writes as prop \"" + property + "\": " +
                   (prop_value(*p.decl, property) ? std::string("remove it")
                                                  : "write prop \"" + property + "\" " + quote(p.value)));
        continue;
      }
      // Where the export reads the key for something else, the attribute is kept as written: a
      // task's isExecutable (a pool's is its process's), an event's messageRef without a message
      // trigger (with one, it is the message definition's).
      // A line is never a pool, whatever type it is written as.
      if (!kept && ((name == "isExecutable" && (!type || *type != "participant")) ||
                    (name == "messageRef" && type && type->ends_with("Event") && !triggers_message(*p.decl)))) {
        // An event of a bpmn kind that writes no trigger (or `none`) has none in BPMN, though its
        // kind may draw one; a kind from no library has no trigger fact to write.
        const bool untriggered =
            name == "messageRef" && kind && fact_text(*p.decl, "trigger").value_or("none") == "none";
        report(Severity::Error, p.at,
               said + "is read only " +
                   (name == "isExecutable" ? std::string("on a pool, as its process's")
                                           : std::string("with a message trigger, as its definition's")) +
                   ": write " + (untriggered ? std::string("trigger message, or ") : std::string()) +
                   "prop \"bpmn.attr." + name + "\" " + quote(p.value));
        continue;
      }
      if (!kept && p.key != "bpmn.element" && !bpmn_element_fact(p.key)) continue;
      const std::string a_kind = kind ? "a " + alias + ':' + *kind : std::string();
      if (p.key == "bpmn.element") {
        if (p.value.empty()) continue;
        auto is = library::bpmn_kind_for_type(p.value);
        const Node* name_node = p.decl->child(NodeType::Name);
        if (!kind) {
          report(Severity::Warning, p.at,
                 said + "is read only on a kind of the bpmn library: " +
                     (is && name_node ? "write " + std::string(text(*name_node)) + " as a " + alias + ':' +
                                            std::string(*is)
                                      : std::string("remove it")));
        } else if (type != std::string_view(p.value)) {
          report(Severity::Warning, p.at,
                 said + "says a " + p.value + ", which " + a_kind + " is not: the BPMN export writes " +
                     std::string(type.value_or("its own type")) + "; remove it");
        }
        continue;
      }
      if (kept) {
        // Kept as written unless the kind's facts say it on its type.
        if (!kind || !type || !library::bpmn_fact_attribute(*type, name)) continue;  // only a bpmn kind has facts
        if (kind == "eventsubprocess" && name == "triggeredByEvent") {
          report(Severity::Error, p.at, said + "is the kind now, and this is " + a_kind + ": remove it");
          continue;
        }
        auto message = bpmn_fact_for("bpmn." + name, p.value, p.on_line, p.key);
        report(Severity::Error, p.at, message ? *message : said + "is a fact of " + a_kind + " now: remove it");
        continue;
      }
      // A retired key of an element: its fact or kind, where the element's kind has it.
      const std::string_view fact = *bpmn_element_fact(p.key);
      bool holds = false;
      if (kind && fact == "kind") {
        holds = *kind == "subprocess" || *kind == "eventsubprocess";
      } else if (kind) {
        const auto specs = library::element_fact_specs(model().kinds, written, lookup, bases);
        holds = find_fact_spec(specs, fact) != nullptr;
      }
      if (kind == "eventsubprocess" && fact == "kind") {
        report(Severity::Error, p.at, said + "is the kind now, and this is " + a_kind + ": remove it");
      } else if (!kind || holds) {
        report(Severity::Error, p.at, p.message);
      } else if (name == "triggeredByEvent" && (kind == "adhocsubprocess" || kind == "transaction") &&
                 p.value == "true") {
        report(Severity::Error, p.at,
               said + "is the kind of a sub-process now, and " + a_kind +
                   " is not one: keep the attribute as prop \"bpmn.attr.triggeredByEvent\" \"true\"");
      } else {
        report(Severity::Error, p.at,
               said + "is " +
                   (fact == "kind" ? std::string("the kind of a sub-process now, and ") + a_kind + " is not one"
                                   : "the " + std::string(fact) + " fact now, and " + a_kind + " has none") +
                   ": remove it");
      }
    }
  }

  /// The error for a `prop "bpmn.…"` key that the bpmn library's kinds and facts replaced, given
  /// its value and where it is written (`on_line`): what to write instead; nothing for any other
  /// key. What a trigger names (a conditional event's `bpmn.condition`, `bpmn.timer`) is not a
  /// fact yet, so it stays a property.
  std::optional<std::string> bpmn_fact_for(std::string_view key, std::string_view value, bool on_line,
                                           std::string_view shown = {}) const {
    // `shown` is the key as written, when it differs: a kept `bpmn.attr.<name>`.
    // Every key answered here is a retired one: anything else returns before allocating.
    if (!key.starts_with("bpmn.") || !library::is_bpmn_retired_property(key.substr(5))) return std::nullopt;
    const std::string said = "\"" + std::string(shown.empty() ? key : shown) + "\" ";
    // A kind of the bpmn library, by the document's alias for it.
    const std::string alias = bpmn_alias();
    auto bpmn = [&](std::string_view kind) { return alias + ':' + std::string(kind); };
    // The error for a key that `fact` replaced, a fact of a line (`of_line`) or of an element:
    // what to write for this value; for the fact's default, nothing; for a value the key never
    // took, the clauses that can be written (`choices`).
    auto fact_error = [&](std::string_view fact, bool of_line, std::optional<std::string> written, bool is_default,
                          std::string_view choices) -> std::string {
      std::string is = said + "is the " + std::string(fact) + " fact ";
      if (of_line && !on_line) return is + "of a line now, not of an element: remove it";
      if (!of_line && on_line) return is + "of an element now, not of a line: remove it";
      if (written) return is + "now: write " + *written;
      if (is_default) return is + "now, and this is its default: remove it";
      return is + "now: write " + std::string(choices) + ", or nothing for its default";
    };
    // A key with two values: `on` is the fact written as `written`, `off` its default.
    auto flag = [&](std::string_view fact, bool of_line, std::string_view on, std::string_view off,
                    std::string_view written) {
      return fact_error(fact, of_line, value == on ? std::optional<std::string>(written) : std::nullopt, value == off,
                        written);
    };
    constexpr std::string_view kLoops = "loop standard, loop parallel or loop sequential";
    if (key == "bpmn.loop") {
      bool known = value == "standard" || value == "parallel" || value == "sequential";
      return fact_error("loop", false, known ? std::optional("loop " + std::string(value)) : std::nullopt,
                        value == "none", kLoops);
    }
    if (key == "bpmn.loopType") {
      auto loop = library::bpmn_loop_for_loop_type(value);
      return fact_error("loop", false, loop ? std::optional("loop " + std::string(*loop)) : std::nullopt,
                        value == "None", kLoops);
    }
    if (key == "bpmn.eventDefinitions") {
      // `timerEventDefinition#t,messageEventDefinition` → the triggers it lists, and their ids.
      std::string triggers, ids;
      std::size_t count = 0;
      bool any_id = false;
      for (std::size_t start = 0; start < value.size();) {
        auto end = value.find(',', start);
        if (end == std::string_view::npos) end = value.size();
        auto definition = trim(value.substr(start, end - start));
        start = end + 1;
        auto hash = definition.find('#');
        auto trigger = library::bpmn_trigger(definition.substr(0, hash));
        if (!trigger) continue;
        triggers += (count ? "," : "") + std::string(*trigger);
        ids += (count ? "," : "") + std::string(hash == std::string_view::npos ? "" : definition.substr(hash + 1));
        any_id = any_id || hash != std::string_view::npos;
        ++count;
      }
      std::string written = count == 1 ? "trigger " + triggers
                                       : "trigger multiple prop \"bpmn.triggers\" " + quote(triggers);
      if (any_id) written += " prop \"bpmn.definitionIds\" " + quote(ids);
      return fact_error("trigger", false, count ? std::optional(written) : std::nullopt, false,
                        "trigger and what the event waits for or sends (message, timer, signal, …)");
    }
    if (key == "bpmn.parallelMultiple") return flag("trigger", false, "true", "false", "trigger parallelmultiple");
    if (key == "bpmn.isInterrupting" || key == "bpmn.cancelActivity")
      return flag("interrupting", false, "false", "true", "interrupting false");
    if (key == "bpmn.isForCompensation") return flag("compensation", false, "true", "false", "compensation true");
    if (key == "bpmn.instantiate") return flag("instantiate", false, "true", "false", "instantiate true");
    if (key == "bpmn.eventGatewayType") return flag("parallel", false, "Parallel", "Exclusive", "parallel true");
    if (key == "bpmn.isCollection") return flag("collection", false, "true", "false", "collection true");
    if (key == "bpmn.initiatingParticipantRef")
      return fact_error("initiator", false,
                        is_dotted_name(value) ? std::optional("initiator " + std::string(value)) : std::nullopt,
                        false, "initiator and the name of the pool that starts it");
    if (key == "bpmn.triggeredByEvent") {
      if (on_line) return said + "is the " + bpmn("eventsubprocess") + " kind now, not a line's: remove it";
      return value == "true"
                 ? said + "is the kind now: write the sub-process as a " + bpmn("eventsubprocess")
                 : said + "is the kind now, and a " + bpmn("subprocess") + " is not triggered by an event: remove it";
    }
    if (key == "bpmn.default")
      return on_line ? said + "names the default line now, which says default true: remove it"
                     : said + "is the default fact of the line it names now: write default true on that line";
    if (key == "bpmn.isDefault") return flag("default", true, "true", "false", "default true");
    if (key == "bpmn.condition" && on_line)
      return fact_error("condition", true, "condition " + quote(std::string(value)), false, "");
    if (key == "bpmn.associationDirection") {
      std::optional<std::string> towards = value == "One"    ? std::optional<std::string>("towards target")
                                           : value == "Both" ? std::optional<std::string>("towards both")
                                                             : std::nullopt;
      return fact_error("towards", true, towards, value == "None", "towards target or towards both");
    }
    if (key == "bpmn.type") {
      std::string_view type = value.substr(value.starts_with("bpmn:") ? 5 : 0);
      if (on_line) {
        std::string_view kind;
        if (type == "messageFlow") kind = "messageflow";
        else if (type == "association") kind = "association";
        else if (type == "dataInputAssociation" || type == "dataOutputAssociation") kind = "dataassociation";
        else if (type == "conversationLink") kind = "conversationlink";
        if (type == "sequenceFlow") return said + "is the line's kind now, and a plain -> is a sequence flow: remove it";
        if (!kind.empty()) return said + "is the line's kind now: write the line as -[" + bpmn(kind) + "]->";
        return said + "is the line's kind now: write -[" + bpmn("messageflow") + "]->, -[" + bpmn("association") +
               "]->, -[" + bpmn("dataassociation") + "]-> or -[" + bpmn("conversationlink") +
               "]->, or a plain -> for a sequence flow";
      }
      if (auto kind = library::bpmn_kind_for_type(type))
        return said + "is the element's kind now: write it as a " + bpmn(*kind);
      return said + "is the element's kind now: write it as the bpmn kind it is (" + bpmn("usertask") + ", " +
             bpmn("start") + ", " + bpmn("exclusive") + "…)";
    }
    // Every retired key has its message above; a new one gets this until it does.
    if (key != "bpmn.condition")
      return said + "is a kind or fact of the bpmn library now: remove it";
    return std::nullopt;
  }

  /// The value of `decl`'s `prop "key" "…"`, when it has one.
  std::optional<std::string> prop_value(const Node& decl, std::string_view key) const {
    std::optional<std::string> out;
    for (const auto& c : decl.children) {
      if (c.type != NodeType::Prop) continue;
      auto strings = c.all(NodeType::String);
      if (strings.size() >= 2 && unquote(text(*strings[0])) == key) out = unquote(text(*strings[1]));
    }
    return out;
  }

  /// `source multiplicity "1" target multiplicity "*"` for the multiplicities of the two ends,
  /// leaving out an end without one.
  static std::string ends_spelling(const std::optional<std::string>& source, const std::optional<std::string>& target) {
    std::string out;
    for (const auto& [word, value] : {std::pair{"source", &source}, std::pair{"target", &target}}) {
      if (!*value || (*value)->empty()) continue;
      if (!out.empty()) out += ' ';
      out += std::string(word) + " multiplicity " + quote(**value);
    }
    return out.empty() ? "source multiplicity \"…\" target multiplicity \"…\"" : out;
  }

  /// Whether the BPMN export writes an event's message definition, as it reads its triggers: a
  /// `trigger message`, or a multiple one whose `bpmn.triggers` lists message (or, when it lists
  /// none, the message and signal it combines then).
  bool triggers_message(const Node& decl) const {
    if (auto trigger = fact_text(decl, "trigger")) {
      if (*trigger == "message") return true;
      if (trigger != "multiple" && trigger != "parallelmultiple") return false;
      auto listed = prop_value(decl, "bpmn.triggers");
      if (!listed || listed->empty()) return true;
      for (std::string_view rest = *listed; !rest.empty();) {
        const auto comma = rest.find(',');
        if (rest.substr(0, comma) == "message") return true;
        rest = comma == std::string_view::npos ? std::string_view() : rest.substr(comma + 1);
      }
    }
    return false;
  }

  /// The first value of a declaration's fact clause of `name`, as fact_clause reads it (a quoted
  /// value unquoted); nothing when it writes none.
  std::optional<std::string> fact_text(const Node& decl, std::string_view name) const {
    for (const auto& c : decl.children) {
      const Node* n = c.type == NodeType::Fact ? c.child(NodeType::Name) : nullptr;
      const Node* value = n ? c.last_child() : nullptr;
      if (!value || value == n || text(*n) != name) continue;
      return value->type == NodeType::String ? unquote(text(*value)) : std::string(text(*value));
    }
    return std::nullopt;
  }

  /// Whether a declaration writes a fact clause of `name`.
  bool has_fact(const Node& decl, std::string_view name) const {
    for (const auto& c : decl.children)
      if (const Node* n = c.type == NodeType::Fact ? c.child(NodeType::Name) : nullptr; n && text(*n) == name)
        return true;
    return false;
  }

  /// What to write for a `prop` key that a clause replaced, given its value and where it is
  /// written; nothing for any other key.
  std::optional<std::string> member_clause_for(std::string_view key, std::string_view value, const Node& decl,
                                               bool on_line) const {
    auto members = [&](std::string_view word) {
      std::string out;
      for (std::size_t start = 0; start <= value.size();) {
        auto end = value.find('\n', start);
        if (end == std::string_view::npos) end = value.size();
        auto member = trim(value.substr(start, end - start));
        start = end + 1;
        if (member.empty()) continue;
        if (!out.empty()) out += ' ';
        out += std::string(word) + " " + quote(std::string(member));
      }
      return "write " + (out.empty() ? std::string(word) + " \"…\"" : out);
    };
    const bool member = key == "uml.attributes" || key == "uml.methods";
    const bool attached =
        key == "bpmn.attachedTo" || key == "bpmn.attachedToRef" || key == "bpmn.attr.attachedToRef";
    const bool multiplicity = key == "uml.sourceMultiplicity" || key == "uml.targetMultiplicity";
    if (!member && !attached && !multiplicity) return std::nullopt;
    if (on_line && !multiplicity)
      return std::string("a line has no ") + (member ? "members" : "element it is attached to") + ": remove it";
    if (!on_line && multiplicity) return std::string("a multiplicity belongs on a line, at its ends: remove it");
    if (key == "uml.attributes") return members("attribute");
    if (key == "uml.methods") return members("method");
    if (multiplicity) {
      // Each end says its own: the other key's value is shown too.
      auto source = key == "uml.sourceMultiplicity" ? std::optional(std::string(value))
                                                    : prop_value(decl, "uml.sourceMultiplicity");
      auto target = key == "uml.targetMultiplicity" ? std::optional(std::string(value))
                                                    : prop_value(decl, "uml.targetMultiplicity");
      return "write " + ends_spelling(source, target);
    }
    if (is_dotted_name(value)) return "write on " + std::string(value);
    return std::string("write `on` and the name of the element this one is attached to");
  }

  // ── Libraries ──

  void use_decl(const Node& node) {
    const Node* spec = node.child(NodeType::String);
    if (!spec) return;
    auto [name, range] = parse_library_spec(unquote(text(*spec)));
    if (!is_library_name(name)) {
      report(Severity::Error, span(*spec), "\"" + name + "\" is not a library name");
      return;
    }
    const Node* alias_node = node.child(NodeType::Name);
    std::string alias = alias_node ? std::string(text(*alias_node)) : default_library_alias(name);
    // A selector reads these words as keywords, so no rule could name the library's kinds.
    if (alias == kRelationshipBase || alias == kTagKeyword) {
      report(Severity::Error, span(alias_node ? *alias_node : *spec),
             "\"" + alias + "\" is a keyword in a selector, so no rule could name the library's kinds: " +
                 (alias_node ? "give it another alias" : "add `as` and another alias"));
      return;
    }
    if (result_.source_map.libraries.count(alias)) {
      report(Severity::Error, span(alias_node ? *alias_node : *spec),
             "Library alias \"" + alias + "\" is already used");
      return;
    }
    result_.source_map.libraries[alias] = span(node);
    if (!model().libraries) model().libraries.emplace();
    model().libraries->push_back({name, range, alias});
  }

  // ── Styles and themes ──

  [[nodiscard]] bool declared_theme(std::string_view name) const {
    return std::any_of(result_.model.themes.begin(), result_.model.themes.end(),
                       [&](const ThemeDef& t) { return t.name == name; });
  }

  /// Whether the library the document uses as `alias` has `name` among its `section` ("themes",
  /// "notations"); true when lowering does not know the library, whose host checks it.
  [[nodiscard]] bool library_has(std::string_view alias, std::string_view section, std::string_view name) const {
    const Json* manifest = known_manifest(alias);
    if (!manifest) return true;
    const Json* entries = manifest->get(section);
    const Json* entry = entries && entries->is_object() ? entries->get(name) : nullptr;
    return entry && entry->is_object();
  }

  /// Reports a `theme` or `notation` (`what`) of a library that does not have it, when it does
  /// not count: the host reports the one that does, where libraries resolve.
  void report_not_in_library(const Node& clause, std::string_view what, std::string_view section) {
    const Node* at = clause.child(NodeType::QualifiedName);
    if (!at) return;
    const std::string value = written(*at);
    const auto dot = value.find(':');
    if (dot == std::string::npos || !result_.source_map.libraries.count(value.substr(0, dot)) ||
        !known_manifest(value.substr(0, dot)) || library_has(value.substr(0, dot), section, value.substr(dot + 1)))
      return;
    report(Severity::Warning, span(*at), "No " + std::string(what) + " \"" + value + "\" in its library");
  }

  /// Warns about a theme reference that is neither built in, declared, nor `alias:name` of a
  /// library the document uses (whether the library has it is checked where libraries resolve).
  /// False for an unknown one, which it reports, and for one a library the document uses does not
  /// have, which it leaves to the caller (report_not_in_library) or the host.
  bool check_theme_ref(const std::string& value, Span at) {
    if (find_theme(value) || declared_theme(value)) return true;
    auto dot = value.find(':');
    if (dot != std::string::npos && result_.source_map.libraries.count(value.substr(0, dot)))
      return library_has(value.substr(0, dot), "themes", value.substr(dot + 1));
    std::string known;
    for (const auto& n : theme_names()) known += (known.empty() ? "" : ", ") + n;
    for (const auto& t : result_.model.themes) known += ", " + t.name;
    report(Severity::Warning, at, "Unknown theme \"" + value + "\" (themes: " + known + ")");
    return false;
  }

  /// The theme a `theme …` statement names, warning about names the renderer does not know;
  /// `known` says whether it is one it knows.
  std::optional<std::string> theme_name(const Node& node, bool& known) {
    auto path = qualified(node.child(NodeType::QualifiedName));
    if (!path || path->empty()) return std::nullopt;
    std::string value = written(*node.child(NodeType::QualifiedName));
    known = check_theme_ref(value, span(*node.child(NodeType::QualifiedName)));
    return value;
  }

  /// The notation a `notation …` statement names: `alias:name` of a library the document uses
  /// (whether the library has it is checked where libraries resolve). `known` is false for an
  /// alias no `use` declares, which it reports, and for a name a library lowering knows does not
  /// have, which it leaves to the caller (report_not_in_library) or the host.
  std::optional<std::string> notation_name(const Node& node, bool& known) {
    const Node* at = node.child(NodeType::QualifiedName);
    auto path = qualified(at);
    if (!path || path->empty()) return std::nullopt;
    std::string value = written(*at);
    if (path->size() != 2) {
      // Suggest the document's own alias when it uses one library.
      const auto& uses = result_.source_map.libraries;
      std::string example = uses.size() == 1 ? uses.begin()->first + ':' + path->back() : "er:chen";
      report(Severity::Error, span(*at),
             "A notation is a library's: write alias:name, such as " + example + ", for \"" + std::string(text(*at)) + "\"");
      return std::nullopt;
    }
    known = result_.source_map.libraries.count(path->front()) > 0;
    if (known) {
      known = library_has(path->front(), "notations", path->back());
    } else {
      report(Severity::Warning, span(*at), "No library is used as \"" + path->front() + "\"; add `use` for it");
    }
    return value;
  }

  /// `key value` lines of a block, checked against the keys it takes, but for the `reported` ones,
  /// which the caller has reported as errors and are left out.
  Style block_values(const Node& body, const std::vector<std::string>& keys, std::string_view what,
                     std::initializer_list<std::string_view> reported = {}) {
    check_repeated_keys(body, reported);
    Style out;
    for (const Node* decl : body.all(NodeType::StyleDecl)) {
      const Node* key = decl->child(NodeType::Name);
      auto value = decl_value(*decl);
      if (!key || !value) continue;
      std::string k(text(*key));
      if (std::ranges::find(reported, k) != reported.end()) continue;  // an error already
      if (std::find(keys.begin(), keys.end(), k) == keys.end()) {
        std::string message = "Unknown " + std::string(what) + " key \"" + k + "\"";
        const auto& style_keys = element_style_keys();
        if (auto near = closest(k, keys))
          message += "; did you mean " + *near + "?";
        else if (what == "theme" && std::ranges::find(style_keys, k) != style_keys.end())
          message += ": a theme colours elements with a rule, such as style * { " + k + " … }";
        report(Severity::Warning, span(*key), message);
      }
      out.set(std::move(k), std::move(*value));
    }
    return out;
  }

  /// The known style key an unknown one likely misspells, worked out once per key: draw.io's own
  /// keys pass through unknown on every element that has them.
  const std::optional<std::string>& near_style_key(const std::string& key, const std::vector<std::string>& known) {
    auto it = near_style_key_.find(key);
    if (it == near_style_key_.end()) it = near_style_key_.emplace(key, closest(key, known)).first;
    return it->second;
  }

  /// Warns about a style key that is unknown but close to a known one (other unknown keys pass
  /// through, as draw.io's do), and about a value a key cannot take: a word where it takes a
  /// number, or anything but true and false where it is on or off. False when the value is one
  /// the key does not take: a value written again then does not replace a good one.
  bool check_style_entry(const std::string& key, const std::string& value, Span at) {
    static const std::vector<std::string> known = [] {
      std::vector<std::string> keys = element_style_keys();
      for (const auto& k : relationship_style_keys())
        if (std::find(keys.begin(), keys.end(), k) == keys.end()) keys.push_back(k);
      return keys;
    }();
    static const std::unordered_set<std::string_view> lookup(known.begin(), known.end());
    if (!lookup.contains(key)) {
      if (auto synonym = style_key_synonym(key))
        report(Severity::Warning, at, "Unknown style key \"" + key + "\": the key is " + std::string(*synonym));
      else if (const auto& near = near_style_key(key, known))
        report(Severity::Warning, at, "Unknown style key \"" + key + "\"; did you mean " + *near + "?");
      return true;
    }
    if (key == "side" && value != "north" && value != "south" && value != "east" && value != "west") {
      report(Severity::Warning, at, "A port's side is north, south, east or west, not \"" + value + "\"");
      return false;
    }
    if (value.empty() || !numeric_style_key(key) || is_number_text(value)) return true;
    if (boolean_style_key(key)) {
      if (value == "true" || value == "false") return true;
      report(Severity::Warning, at, "\"" + key + "\" is on or off: write true or false, not \"" + value + "\"");
    } else if (key == "fontStyle") {
      report(Severity::Warning, at,
             "fontStyle takes a number, not \"" + value +
                 "\": 1 bold, 2 italic, 4 underline, 8 strike-through, added up (or bold true, italic true)");
    } else {
      report(Severity::Warning, at, "\"" + key + "\" takes a number, not \"" + value + "\"");
    }
    return false;
  }

  /// check_style_entry for a key written in a block (a style's or a kind's). `text` is the key a
  /// theme's node used for fontColor. It is checked here, not in the synonyms: draw.io styles
  /// have a bare `text` token (`text;html=1`), which an inline style reads as the key `text` with
  /// no value, and imported text cells must not warn. An on-off key written as anything but the
  /// words true and false (`decl` is the entry: `1`, `"0"`, `2`) gets the word to write.
  bool check_block_entry(const std::string& key, const std::string& value, Span at, const Node& decl) {
    if (key == "text") {
      report(Severity::Warning, at, "Unknown style key \"text\": the key is fontColor");
      return true;
    }
    if (boolean_style_key(key) && !decl.child(NodeType::Identifier)) {
      // A block is written by hand or by the printer, which writes true and false; only an
      // imported item's inline style keeps draw.io's 1 and 0.
      report(Severity::Warning, at,
             "\"" + key + "\" is on or off: write " +
                 (value == "1" ? "true" : value == "0" ? "false" : "true or false") + ", not " +
                 std::string(text(*decl.last_child())));
      return false;
    }
    return check_style_entry(key, value, at);
  }

  /// An inline `style "k=v;…"` (`parse_style_text` reads `true` and `false` as `1` and `0`, as a
  /// block does), its keys checked as a style block's are.
  Style inline_style(const Node& literal) {
    std::string_view written = text(literal);
    Style out = parse_style_text(unquote(written));
    for (const auto& [key, value] : out) {
      // The key where it is written, when it can be found there; else the whole string.
      Span at = span(literal);
      for (std::size_t pos = written.find(key); pos != std::string_view::npos; pos = written.find(key, pos + 1)) {
        char before = pos > 0 ? written[pos - 1] : '"';
        if ((before == '"' || before == ';') && !key.empty()) {
          at = {literal.from + static_cast<std::uint32_t>(pos),
                literal.from + static_cast<std::uint32_t>(pos + key.size())};
          break;
        }
      }
      check_style_entry(key, value, at);
    }
    return out;
  }

  /// Sets a fontStyle's bold and italic bits as `bold` and `italic` in `look`, and the bits left
  /// (underline, strike-through) as `fontStyle`; false when `value` is no fontStyle number, which
  /// then stays as written.
  static bool split_font_style(std::string_view value, Style& look) {
    long bits = 0;
    const char* const end = value.data() + value.size();
    const auto [ptr, ec] = std::from_chars(value.data(), end, bits);
    if (ec != std::errc{} || ptr != end || bits < 0) return false;
    if (bits & 1) look.set("bold", "1");
    if (bits & 2) look.set("italic", "1");
    if (bits == 0 || (bits & ~3L)) look.set("fontStyle", std::to_string(bits & ~3L));
    return true;
  }

  /// The keys and values of a `style "…"` string, read for a suggestion: `key=value` as draw.io
  /// writes it, or `key: value` as CSS does, with blanks around either. draw.io's `fillColor` and
  /// `strokeColor` are read as `fill` and `stroke`, as its importer does (style_for in
  /// src/io/src/drawio.cpp), an on/off key alone (`rounded;`) as on, and a base shape's name
  /// alone (`ellipse;`) or as `shape=` as `shape` (the first one). With `left_out`, only
  /// keys DiaDraw draws are kept, and what is not is named there, in the order written.
  static Style suggested_look(std::string_view text, std::vector<std::string>* left_out = nullptr) {
    Style look;
    auto leave = [&](std::string_view part) {
      if (left_out) left_out->emplace_back(part);
    };
    auto drawn = [](std::string_view key) {
      const auto& nodes = element_style_keys();
      const auto& lines = relationship_style_keys();
      return std::find(nodes.begin(), nodes.end(), key) != nodes.end() ||
             std::find(lines.begin(), lines.end(), key) != lines.end();
    };
    auto set_shape = [&](std::string_view part, std::string_view name) {
      if (is_base_shape(name) && !look.find("shape"))
        look.set("shape", std::string(name));
      else
        leave(part);
    };
    std::size_t start = 0;
    while (start <= text.size()) {
      auto end = text.find(';', start);
      if (end == std::string_view::npos) end = text.size();
      const auto part = trim(text.substr(start, end - start));
      start = end + 1;
      if (part.empty()) continue;
      auto at = part.find('=');
      if (at == std::string_view::npos) at = part.find(':');
      if (at == std::string_view::npos) {
        if (boolean_style_key(part))
          look.set(std::string(part), "true");
        else if (is_base_shape(part))
          set_shape(part, part);
        else
          leave(part);
        continue;
      }
      std::string key(trim(part.substr(0, at)));
      const auto value = trim(part.substr(at + 1));
      if (key.empty() || value.empty() || !is_identifier(key)) {
        leave(part);
        continue;
      }
      if (key == "fillColor") key = "fill";
      if (key == "strokeColor") key = "stroke";
      if (key == "shape") {
        set_shape(part, value);
      } else if (left_out && !drawn(key)) {
        leave(key);  // draw.io's own (`html`) do nothing in a block
      } else {
        look.set(std::move(key), style_truth(std::string(value)));
      }
    }
    return look;
  }

  /// Leaves in `look` only the keys of `keys`.
  static void keep_keys(Style& look, const std::vector<std::string>& keys) {
    std::vector<std::string> gone;
    for (const auto& [k, _] : look)
      if (std::find(keys.begin(), keys.end(), k) == keys.end()) gone.push_back(k);
    for (const auto& k : gone) look.erase(k);
  }

  /// Errors on `style "…"` written on a decoration, with the block to write instead:
  /// `{ fontSize 18 bold true }`, fontStyle's bold and italic bits read as `bold` and `italic`.
  void look_string_on_decoration(const Node& clause, const Node& literal, const std::vector<std::string>& keys,
                                 bool legend) {
    Style look;
    for (const auto& [k, v] : suggested_look(unquote(text(literal)))) {
      // Only what a decoration draws.
      if (std::find(keys.begin(), keys.end(), k) == keys.end()) continue;
      if (k != "fontStyle" || !split_font_style(v, look)) look.set(k, v);
    }
    // fontStyle's bits come out as `bold` and `italic`; a legend draws no bold, and of a
    // fontStyle only its italic.
    keep_keys(look, keys);
    if (legend) look.erase("fontStyle");
    if (look.empty()) {
      report(Severity::Error, span(clause), "A decoration's look is a block of style keys, and this one sets none it draws: delete the style string");
      return;
    }
    report(Severity::Error, span(clause),
           "A decoration's look is a block of style keys: write `{ " + print_style_entries(look) + " }`");
  }

  /// Errors on `shape` and `style "…"` written on a declaration, with the style rule to write
  /// instead (`style shop.db { shape cylinder fill "#ff0000" }`).
  void looks_on_declaration(const Node& first, const std::string& id,
                            const std::optional<std::string>& shape, const Node* style) {
    std::string rule = "style " + id + " {";
    if (shape) rule += " shape " + *shape;
    std::vector<std::string> left_out;
    if (style)
      for (const auto& [k, v] : suggested_look(unquote(text(*style)), &left_out)) {
        if (k != "shape")
          rule += " " + print_style_entry(k, v);
        else if (!shape)  // a shape clause written as well wins, as it is already in the rule
          rule += " shape " + v;
      }
    rule += " }";
    std::string message = "A look goes in a style rule, not on the declaration: write `" + rule + "`";
    if (!left_out.empty())
      message += "; DiaDraw draws nothing for " + join(left_out, ", ") + ", so the rule leaves " +
                 (left_out.size() == 1 ? "it" : "them") + " out";
    // Once, on the first of them.
    report(Severity::Error, span(first), message);
  }

  /// Warns when a clause that holds one value is written again: the last one wins.
  void check_repeated(const Node& clause, NodeTypeSet& seen) { check_repeated(clause, seen, clause.type); }

  /// check_repeated, counting the clause as one of `as` (a `shape "x"` entry as a Shape clause).
  void check_repeated(const Node& clause, NodeTypeSet& seen, NodeType as) {
    auto type = static_cast<std::size_t>(as);
    if (seen.test(type))
      report(Severity::Warning, span(clause),
             "`" + std::string(text(*clause.first_child())) + "` is already set here; the last one wins");
    else
      seen.set(type);
  }

  /// Warns at each key a block of `key value` lines sets again (but those in `skip`, which its
  /// caller checks or reports as errors): the last valid one wins, as for any clause that holds
  /// one value.
  void check_repeated_keys(const Node& body, std::initializer_list<std::string_view> skip = {}) {
    std::vector<std::string_view> seen;  // a block sets a few keys
    for (const auto& decl : body.children) {
      if (decl.type != NodeType::StyleDecl) continue;
      const Node* key = decl.child(NodeType::Name);
      if (!key || !decl_value(decl)) continue;
      const std::string_view k = text(*key);
      if (std::ranges::find(skip, k) != skip.end()) continue;
      if (std::ranges::find(seen, k) != seen.end())
        report(Severity::Warning, span(decl), "`" + std::string(k) + "` is already set in this block; the last one wins");
      else
        seen.push_back(k);
    }
  }

  /// The keys a block of `key value` lines has set so far, each with whether the value that counts
  /// is one the key takes.
  using BlockKeys = std::vector<std::pair<std::string, bool>>;

  /// Whether a block's `key value` line (`taken`: its value is one the key takes) sets the key:
  /// the last valid value wins, so a value the key does not take keeps a valid one above it. A key
  /// set again is a warning at the repeat.
  bool key_wins(BlockKeys& keys, const std::string& key, bool taken, const Node& decl) {
    auto it = std::ranges::find(keys, key, &BlockKeys::value_type::first);
    if (it == keys.end()) {
      keys.emplace_back(key, taken);
      return true;
    }
    const bool wins = taken || !it->second;
    report(Severity::Warning, span(decl),
           "`" + key + "` is already set in this block" + (wins ? "; the last one wins" : " above; remove one"));
    if (wins) it->second = taken;
    return wins;
  }

  /// The complete `key value` entries directly in a body.
  std::vector<EntrySource> entries(const Node& body) {
    std::vector<EntrySource> out;
    for (const Node* decl : body.all(NodeType::StyleDecl)) {
      const Node* key = decl->child(NodeType::Name);
      if (!key || !decl_value(*decl)) continue;
      out.push_back({std::string(text(*key)), span(*decl)});
    }
    return out;
  }

  std::optional<std::string> decl_value(const Node& decl) {
    const Node* str = decl.child(NodeType::String);
    const Node* number = decl.child(NodeType::Number);
    const Node* word = decl.child(NodeType::Identifier);
    if (str) return unquote(text(*str));
    if (number) return std::string(text(*number));
    if (word) return text(*word) == "true" ? "1" : text(*word) == "false" ? "0" : std::string(text(*word));
    if (const Node* name = decl.child(NodeType::QualifiedName)) return written(*name);
    return std::nullopt;
  }

  void theme_def(const Node& node) {
    const Node* name_node = node.child(NodeType::Name);
    const Node* body = node.child(NodeType::ThemeBody);
    if (!name_node || !body) return;
    ThemeDef def;
    def.name = std::string(text(*name_node));
    if (find_theme(def.name)) {
      report(Severity::Error, span(*name_node), "\"" + def.name + "\" is a built-in theme; give yours another name");
      return;
    }
    if (declared_theme(def.name)) {
      report(Severity::Error, span(*name_node), "Theme \"" + def.name + "\" is already declared");
      return;
    }
    ThemeSource src;
    src.decl = span(node);
    src.name = span(*name_node);
    src.body = span(*body);
    src.entries = entries(*body);
    if (const Node* base = node.child(NodeType::ThemeBase)) {
      src.base = span(*base);
      if (auto path = qualified(base->child(NodeType::QualifiedName)); path && !path->empty())
        def.base = written(*base->child(NodeType::QualifiedName));
    }
    // The keys a theme no longer takes, with the rule that says it now.
    for (const Node* decl : body->all(NodeType::StyleDecl)) {
      const Node* key = decl->child(NodeType::Name);
      if (!key) continue;
      const std::string_view k = text(*key);
      if (k == "edge" || k == "edgeText")
        report(Severity::Error, span(*key),
               "A theme colours lines with a rule: write `style relationship { " +
                   std::string(k == "edge" ? "stroke" : "fontColor") + " … }`");
    }
    def.values = block_values(*body, theme_keys(), "theme", {"edge", "edgeText"});
    for (const auto& child : body->children) {
      if (child.type == NodeType::ThemeNode) {
        // The old spelling of a rule.
        const Node* kind = child.child(NodeType::Name);
        if (!kind) continue;
        const std::string_view k = text(*kind);
        const std::string selector = k == "default"    ? "*"
                                     : k == "external" ? "tag \"external\""
                                                       : std::string(k);
        report(Severity::Error, span(*kind),
               "A theme's look for a kind is a style rule: write `style " + selector + " { … }`");
        continue;
      }
      if (child.type != NodeType::StyleBlock) continue;
      const Node* selector = child.child(NodeType::StyleSelector);
      const Node* block = child.child(NodeType::StyleBody);
      if (!selector || !block) continue;
      def.rules.push_back(style_rule(*selector, *block, true));
      if (const Node* kind = selector->child(NodeType::ElementKind))
        theme_selector_kinds_.push_back({kind, def.rules.back().target});
      src.rules.push_back(style_source(child, *selector, *block));
    }
    model().themes.push_back(std::move(def));
    result_.source_map.themes.push_back(std::move(src));
  }

  /// Checks every declared theme's `extends` once all are known: unknown bases and cycles.
  void theme_cycles() {
    const auto& themes = result_.model.themes;
    for (std::size_t i = 0; i < themes.size(); ++i) {
      const ThemeDef& t = themes[i];
      if (!t.base) continue;
      const Node* base_node = nullptr;
      walk(result_.tree.root, [&](const Node& n) {
        if (base_node) return false;
        if (n.type == NodeType::ThemeBase && n.from >= result_.source_map.themes[i].decl.from &&
            n.to <= result_.source_map.themes[i].decl.to)
          base_node = &n;
        return true;
      });
      Span at = base_node ? span(*base_node) : result_.source_map.themes[i].name;
      check_theme_ref(*t.base, at);
      std::string current = *t.base;
      for (int step = 0; step <= static_cast<int>(themes.size()); ++step) {
        if (current == t.name) {
          report(Severity::Error, at, "Theme \"" + t.name + "\" extends itself");
          break;
        }
        auto next = std::find_if(themes.begin(), themes.end(), [&](const ThemeDef& d) { return d.name == current; });
        if (next == themes.end() || !next->base) break;
        current = *next->base;
      }
    }
  }

  void theme_decl(const Node& node) {
    bool known = false;
    auto name = theme_name(node, known);
    if (!name) return;
    // The last theme the document knows wins (a later unknown one does not replace it).
    const bool wins = known || !theme_known_;
    if (result_.source_map.theme)
      report(Severity::Warning, span(node),
             wins ? "The theme is already set; the last `theme` wins" : "The theme is already set above; remove one");
    // The one that does not count: a library's theme the library does not have says so here.
    if (const Node* lost = wins ? theme_clause_ : &node) report_not_in_library(*lost, "theme", "themes");
    if (!wins) return;
    theme_clause_ = &node;
    model().theme = std::move(name);
    result_.source_map.theme = span(node);
    theme_known_ = known;
  }

  // ── Kinds ──

  /// The kind an ElementKind node names: `process`, or `alias:kind` for a library's.
  std::string kind_text(const Node& kind_node) const { return written(kind_node); }

  /// Whether `alias` is the alias of a library the document uses.
  [[nodiscard]] bool used_alias(std::string_view alias) const {
    return result_.source_map.libraries.find(alias) != result_.source_map.libraries.end();
  }

  /// A name as written, without spaces: an element's `a.b.c`, or a library's `alias:name`. A
  /// library's name with a dot, `alias.name`, reads as `alias:name` (dotted_library_names reports
  /// it), so one mistake makes one error.
  [[nodiscard]] std::string written(const Node& node) const {
    std::string out;
    out.reserve(text(node).size());
    bool first = true;
    for (const auto& part : node.children) {
      if (part.type == NodeType::Identifier) {
        out += text(part);
      } else if (part.type == NodeType::Punct) {
        const bool library =
            first && text(part) == "." && (used_alias(out) || dotted_library_names_.contains(node.from));
        out += library ? std::string_view(":") : text(part);
        first = false;
      }
    }
    return out;
  }

  /// Reports each library's name written with a dot, `uml.class`, the old spelling:
  /// a library's kind, shape, theme or notation is `uml:class`, and a dot joins an element's id.
  /// The alias of a used library is never an element's name, so such a name is never an id; nor
  /// is a two-part name where only a kind, a shape, a theme or a notation goes (`-[nolib.x]->`).
  void dotted_library_names(const Node& node, const Node* parent = nullptr) {
    if (node.type == NodeType::ElementKind || node.type == NodeType::QualifiedName) {
      const Node* first = node.first_child();
      const Node* punct = node.child(NodeType::Punct);
      if (!first || first->type != NodeType::Identifier || !punct || text(*punct) != ".") return;
      const NodeType around = parent ? parent->type : NodeType::Document;
      // A look's value is a library's name only after `shape`; `fontFamily Helvetica.Neue` is not.
      if (around == NodeType::StyleDecl) {
        const Node* key = parent->child(NodeType::Name);
        if (!key || text(*key) != "shape") return;
      }
      const bool only_a_kind =
          node.type == NodeType::ElementKind
              ? around == NodeType::ElementDecl || around == NodeType::KindBase
              : around == NodeType::Arrow || around == NodeType::Shape || around == NodeType::ThemeDecl ||
                    around == NodeType::ThemeBase || around == NodeType::NotationDecl || around == NodeType::StyleDecl;
      // The cheap tests first: an element's id (`shop.web`) is neither in a kind's place nor a used
      // alias, and counting the parts does not allocate.
      if ((only_a_kind || used_alias(text(*first))) &&
          std::ranges::count(node.children, NodeType::Identifier, &Node::type) == 2) {
        dotted_library_names_.insert(node.from);
        report(Severity::Error, span(node),
               "\"" + std::string(text(node)) + "\" is written " + written(node) +
                   " now: a colon follows a library's alias, and a dot joins an element's id");
      }
      return;
    }
    for (const auto& child : node.children) dotted_library_names(child, &node);
  }

  /// `kind state = process { shape rounded fill "#ffffff" }`. Bases are checked once all kinds
  /// are known (kind_bases), so a kind may be a kind of one declared after it.
  void kind_def(const Node& node) {
    const Node* name_node = node.child(NodeType::Name);
    const Node* body = node.child(NodeType::KindBody);
    if (!name_node || !body) return;
    KindDef def;
    def.name = std::string(text(*name_node));
    if (def.name == kTagKeyword) {
      report(Severity::Error, span(*name_node),
             "\"tag\" starts a tag in a selector, so no rule could name the kind; give your kind another name");
      return;
    }
    if (def.name == "scenario") {
      report(Severity::Error, span(*name_node), "\"scenario\" declares a scenario; give your kind another name");
      return;
    }
    if (is_builtin_kind(def.name) || def.name == kRelationshipBase || def.name == kAsyncKind) {
      report(Severity::Error, span(*name_node), "\"" + def.name + "\" is a built-in kind; give yours another name");
      return;
    }
    if (find_kind(model().kinds, def.name)) {
      report(Severity::Error, span(*name_node), "Kind \"" + def.name + "\" is already declared");
      return;
    }
    KindSource src{span(node), span(*name_node), std::nullopt, span(*body), std::nullopt};
    if (const Node* base = node.child(NodeType::KindBase))
      if (const Node* kind = base->child(NodeType::ElementKind)) {
        def.base = kind_text(*kind);
        src.base = span(*kind);
      }
    NodeTypeSet seen;
    BlockKeys said_keys;
    for (const auto& item : body->children) {
      if (item.type == NodeType::Compartment) {
        const Node* value = item.child(NodeType::Name);
        if (!value) continue;
        std::string name(text(*value));
        if (is_element_style_key(name)) {
          report(Severity::Error, span(*value),
                 "\"" + name + "\" is a style key, so it cannot name a compartment; give it another name");
        } else if (!is_compartment_name(name)) {
          report(Severity::Error, span(*value),
                 "\"" + name + "\" is a word of the language, so it cannot name a compartment; give it another name");
        } else if (std::find(def.compartments.begin(), def.compartments.end(), name) != def.compartments.end()) {
          report(Severity::Warning, span(item), "Compartment \"" + name + "\" is declared twice; remove one");
        } else {
          def.compartments.push_back(std::move(name));
        }
        continue;
      }
      if (item.type == NodeType::Shape) {
        const Node* value = item.child(NodeType::QualifiedName);
        if (!value) continue;
        check_repeated(item, seen);
        def.shape = written(*value);
        src.shape = span(*value);
        continue;
      }
      if (item.type != NodeType::StyleDecl) continue;
      const Node* key = item.child(NodeType::Name);
      // `compartment "risk"` or `compartment a.b`: a compartment is named by one word.
      if (key && text(*key) == "compartment") {
        std::string written = decl_value(item).value_or("");
        std::replace(written.begin(), written.end(), '.', '_');
        report(Severity::Error, span(item),
               "A compartment is named by a word: write compartment " +
                   (is_compartment_name(written) ? written : "risk"));
        continue;
      }
      auto value = decl_value(item);
      if (!key || !value) continue;
      std::string k(text(*key));
      if (k == "shape") {  // `shape "ellipse"`, quoted, is the shape clause too
        const Node* str = item.child(NodeType::String);
        // Only a name the clause could hold, so the printed `shape name` reads back the same.
        std::string_view raw = str ? text(*str) : std::string_view{};
        if (!str || raw.size() < 2 || raw.substr(1, raw.size() - 2) != *value || !is_qualified_name(*value)) {
          report(Severity::Error, span(*item.last_child()), "A shape is a name, such as ellipse or c4:database");
          continue;
        }
        // Counted with the clause, so `shape a` then `shape "b"` warns as two clauses do.
        check_repeated(item, seen, NodeType::Shape);
        def.shape = std::move(*value);
        Span at = span(*str);  // the name inside the quotes, as for the clause
        src.shape = Span{at.from + 1, at.to - 1};
        continue;
      }
      if (key_wins(said_keys, k, check_block_entry(k, *value, span(*key), item), item))
        def.style.set(std::move(k), std::move(*value));
    }
    model().kinds.push_back(std::move(def));
    result_.source_map.kinds.push_back(src);
  }

  /// The compartments an element of `kind` may have lines in: a declared kind's, with those of
  /// the kind it comes down to; a built-in library kind's; none for a built-in kind. Nothing when
  /// the core cannot tell: an unknown kind, or a kind of a library on disk, which the host checks.
  [[nodiscard]] std::optional<std::vector<std::string>> kind_compartments(const std::string& kind) const {
    return library::kind_compartments(result_.model.kinds, kind, known_library_kinds());
  }

  /// What lowering knows of a kind's compartments (kind_compartments), and when it cannot tell,
  /// the document's own kinds' along its line: remembered per kind, as most elements share a few.
  struct KindCompartments {
    std::optional<std::vector<std::string>> names;
    std::vector<std::string> declared;  // only when `names` is unknown
    [[nodiscard]] bool has(std::string_view word) const {
      const auto& list = names ? *names : declared;
      return std::ranges::find(list, word) != list.end();
    }
  };
  const KindCompartments& kind_compartments_of(const std::string& kind) {
    auto it = kind_compartments_.find(kind);
    if (it == kind_compartments_.end()) {
      KindCompartments k{kind_compartments(kind), {}};
      if (!k.names) k.declared = declared_compartments(model().kinds, kind);
      it = kind_compartments_.emplace(kind, std::move(k)).first;
    }
    return it->second;
  }

  /// The kinds of the libraries lowering knows (known_manifest: those the host passed, and the
  /// built-in ones), as much as the compartment check needs: their compartments, with those of
  /// the library's kinds they are built on.
  [[nodiscard]] KindResolver known_library_kinds() const {
    return [this](const std::string& ref) -> std::optional<KindArt> {
      const auto dot = ref.find(':');
      if (dot == std::string::npos) return std::nullopt;
      const Json* manifest = known_manifest(std::string_view(ref).substr(0, dot));
      auto names = manifest ? library::manifest_kind_compartments(*manifest, std::string_view(ref).substr(dot + 1))
                            : std::nullopt;
      if (!names) return std::nullopt;
      KindArt art{};
      for (auto& name : *names) {
        KindCompartment c{};
        c.name = std::move(name);
        art.compartments.push_back(std::move(c));
      }
      return art;
    };
  }

  /// The built-in libraries' kinds, as much of them as lowering checks against: their
  /// compartments and their base shape. Only those: the core knows no other library.
  [[nodiscard]] KindResolver builtin_library_kinds() const {
    return [this](const std::string& ref) -> std::optional<KindArt> {
      const auto dot = ref.find(':');
      const std::string library = builtin_library_of(ref);
      const std::string_view id = std::string_view(ref).substr(dot + 1);
      if (dot == std::string::npos || library.empty() || !library::builtin_kind_ids(library).contains(id))
        return std::nullopt;
      KindArt art{};
      for (auto& name : library::builtin_kind_compartments(library, id)) {
        KindCompartment c{};
        c.name = std::move(name);
        art.compartments.push_back(std::move(c));
      }
      const Json* kinds = library::builtin_bundle(library)->get("kinds");
      const Json* entry = kinds ? kinds->get(id) : nullptr;
      if (const Json* base = entry ? entry->get("base") : nullptr; base && base->is_string()) art.outline = base->as_string();
      return art;
    };
  }

  /// Why an element whose kind has the compartments `names` (`kind_compartments`) cannot have a
  /// line in the compartment `word`, or nothing when it can (or the core cannot tell).
  [[nodiscard]] std::optional<std::string> compartment_problem(
      const std::string& kind, const std::string& word, const std::optional<std::vector<std::string>>& names) const {
    // A table's rows, and a row's parts, are elements inside it, not lines: whatever the kind
    // declares, a line there would not be drawn.
    if (const std::string_view drawn = table_base(kind); !drawn.empty())
      return no_compartment_message(kind, word, names ? *names : std::vector<std::string>{}, drawn);
    if (!names || std::find(names->begin(), names->end(), word) != names->end()) return std::nullopt;
    return no_compartment_message(kind, word, *names);
  }

  /// "table" or "row" when elements of `kind` are drawn on that base shape (library::table_drawn).
  [[nodiscard]] std::string_view table_base(const std::string& kind) const {
    return library::table_drawn(result_.model.kinds, kind, builtin_library_kinds());
  }

  /// Checks every declared kind's base once all are known: built in, a used library's or another
  /// declared kind, and no kind a kind of itself.
  void kind_bases() {
    const auto& kinds = result_.model.kinds;
    for (std::size_t i = 0; i < kinds.size(); ++i) {
      const KindDef& k = kinds[i];
      const auto& at = result_.source_map.kinds[i].base;
      if (!k.base || !at) continue;
      const std::string& base = *k.base;
      // A compartment its base already has is declared once, there.
      if (!k.compartments.empty())
        if (auto inherited = kind_compartments(base))
          for (const auto& c : k.compartments)
            if (std::find(inherited->begin(), inherited->end(), c) != inherited->end())
              report(Severity::Warning, result_.source_map.kinds[i].name,
                     "Compartment \"" + c + "\" is already declared by \"" + base + "\"; remove it here");
      // `name "text"` is the fact where the kind has one of that name, so such a compartment would
      // never get a line.
      if (!k.compartments.empty())
        for (const auto& c : k.compartments)
          if (find_fact_spec(element_known(k.name).specs, c))
            report(Severity::Warning, result_.source_map.kinds[i].name,
                   "Compartment \"" + c + "\" is a fact of \"" + base + "\": `" + c +
                       " \"…\"` states that fact, so name the compartment otherwise");
      // A table's rows are elements inside it, and a row is one line of it: neither draws a
      // compartment, so one declared there would be drawn over the table or lost.
      if (!k.compartments.empty())
        if (const std::string_view drawn = table_base(k.name); !drawn.empty())
          report(Severity::Warning, result_.source_map.kinds[i].name,
                 "A kind drawn as a " + std::string(drawn) + " takes no compartment lines: " + table_parts(drawn));
      if (auto dot = base.find(':'); dot != std::string::npos) {
        if (!result_.source_map.libraries.count(base.substr(0, dot)))
          report(Severity::Warning, *at, "No library is used as \"" + base.substr(0, dot) + "\"; add `use` for it");
        else
          check_library_kind(base, *at, k.name, /*declaration=*/true);
        continue;
      }
      if (is_relationship_kind(kinds, k.name)) {
        if (k.shape && result_.source_map.kinds[i].shape)
          report(Severity::Warning, *result_.source_map.kinds[i].shape, "A relationship kind has no shape");
        if (!k.compartments.empty())
          report(Severity::Warning, result_.source_map.kinds[i].name,
                 "A relationship kind has no compartments: a line draws none");
        continue;
      }
      if (!find_kind(kinds, base)) {
        if (!is_builtin_kind(base)) unknown_kinds_.emplace_back(*at, base);
        continue;
      }
      // Walk the bases; coming back to this kind is a cycle (reported once, at each kind in it).
      const KindDef* step = &k;
      for (std::size_t n = 0; n <= kinds.size() && step && step->base; ++n) {
        step = find_kind(kinds, *step->base);
        if (step == &k) {
          report(Severity::Error, *at, "Kind \"" + k.name + "\" is a kind of itself");
          break;
        }
      }
    }
  }

  /// The ends a built-in library's relationship kind presets, by the kind a line names.
  std::map<std::string, std::optional<std::pair<RelationshipEnd, RelationshipEnd>>, std::less<>> kind_ends_;

  /// The built-in library that a library's name's alias stands for (`uml` for `uml:inherits` after
  /// `use uml`), or empty when the alias is not used or names a library on disk, whose kinds only
  /// the host knows.
  [[nodiscard]] std::string builtin_library_of(std::string_view dotted) const {
    const auto& uses = result_.model.libraries;
    const auto dot = dotted.find(':');
    if (!uses || dot == std::string_view::npos) return {};
    const std::string_view alias = dotted.substr(0, dot);
    auto use = std::find_if(uses->begin(), uses->end(), [&](const LibraryUse& u) { return u.alias == alias; });
    if (use == uses->end() || !library::builtin_bundle(use->name)) return {};
    return use->name;
  }

  /// Whether `kind` is a relationship kind and no element kind: async, a declared relationship
  /// kind, or a built-in library's relationship kind that is not also one of its element kinds
  /// (bpmn has a `message` shape and a `message` line), or a kind declared on one of those.
  [[nodiscard]] bool names_relationship_kind(const std::string& kind) const {
    if (kind == kAsyncKind || is_relationship_kind(result_.model.kinds, kind)) return true;
    const std::string root = relationship_kind_root(result_.model.kinds, kind);
    if (const auto dot = root.find(':'); dot != std::string::npos) {
      const std::string library = builtin_library_of(root);
      const std::string_view id = std::string_view(root).substr(dot + 1);
      return !library.empty() && library::builtin_relationship_kind_ids(library).contains(id) &&
             !library::builtin_kind_ids(library).contains(id) && !library::builtin_shape_ids(library).contains(id);
    }
    return false;
  }

  /// Reports a built-in library's element kind (`er:attribute2`) that the library does not have,
  /// where it is written: an element's kind (`element` the element's id), or with `declaration`,
  /// a `kind` declaration's base (`element` the kind declared). It says what the hosts say of a
  /// library on disk, which is theirs to check (library::kind_miss).
  void check_library_kind(const std::string& kind, Span at, std::string_view element, bool declaration) {
    // Worked out once per kind: a document has many elements of a few kinds.
    auto it = library_kinds_.find(kind);
    if (it == library_kinds_.end() || declaration) {
      std::optional<library::KindMiss> miss;
      if (const std::string library = builtin_library_of(kind); !library.empty()) {
        const auto dot = kind.find(':');
        const std::string_view id = std::string_view(kind).substr(dot + 1);
        if (!library::builtin_has_kind(library, id))
          miss = library::kind_miss(*library::builtin_bundle(library), std::string_view(kind).substr(0, dot), id,
                                    declaration);
      }
      if (declaration) {  // rare, and what is said differs: not kept
        if (miss) report(miss->error() ? Severity::Error : Severity::Warning, at, miss->message(kind, {}, element));
        return;
      }
      it = library_kinds_.emplace(kind, std::move(miss)).first;
    }
    if (const auto& miss = it->second)
      report(miss->error() ? Severity::Error : Severity::Warning, at, miss->message(kind, element, {}));
  }

  /// Warns about a relationship's kind that is not async, not a declared relationship kind and not
  /// a used library's. Of a built-in library it checks that the library has the kind; of a
  /// library on disk that is the host's to check.
  void check_relationship_kind(const std::string& kind, Span at, bool selector) {
    if (auto dot = kind.find(':'); dot != std::string::npos) {
      if (!result_.source_map.libraries.count(std::string_view(kind).substr(0, dot))) {
        report(Severity::Warning, at, "No library is used as \"" + kind.substr(0, dot) + "\"; add `use` for it");
        return;
      }
      // An arrow's library kind is the host's to check, with every library; a rule's in a
      // built-in library is checked here (and one on disk by the host as well).
      if (!selector) return;
      const std::string library = builtin_library_of(kind);
      if (library.empty()) return;
      const auto& ids = library::builtin_relationship_kind_ids(library);
      const std::string id = kind.substr(dot + 1);
      if (ids.contains(id)) return;
      // A line the library renamed (bpmn's `message` is `messageflow`).
      if (const Json* bundle = library::builtin_bundle(library))
        if (auto spelled = library::renamed_spelling(*bundle, true, id, kind.substr(0, dot))) {
          report(Severity::Error, at, "\"" + kind + "\" was renamed: write " + *spelled);
          return;
        }
      if (library::builtin_kind_ids(library).contains(id) || library::builtin_shape_ids(library).contains(id)) {
        report(Severity::Warning, at, "\"" + kind + "\" is an element kind, not a relationship kind");
        return;
      }
      auto near = closest(id, ids);
      report(Severity::Warning, at,
             "Library \"" + library + "\" has no relationship kind \"" + id + "\"" +
                 (near ? "; did you mean " + kind.substr(0, dot + 1) + *near + "?" : ""));
      return;
    }
    if (const KindDef* def = find_kind(model().kinds, kind)) {
      if (is_relationship_kind(model().kinds, kind)) return;
      bool element = !declared_from_library(*def);
      // Built on a built-in library's element kind or shape that is not also its line. A base the
      // library lacks altogether is reported once, at the declaration.
      if (!element && selector) {
        const std::string root = relationship_kind_root(model().kinds, kind);
        const std::string library = builtin_library_of(root);
        const std::string_view id = std::string_view(root).substr(root.find(':') + 1);
        element = !library.empty() && !library::builtin_relationship_kind_ids(library).contains(id) &&
                  (library::builtin_kind_ids(library).contains(id) || library::builtin_shape_ids(library).contains(id));
      }
      if (element) report(Severity::Warning, at, "\"" + kind + "\" is an element kind, not a relationship kind");
      return;
    }
    if (kind == kAsyncKind) return;
    if (is_builtin_kind(kind)) {
      report(Severity::Warning, at, "\"" + kind + "\" is an element kind, not a relationship kind");
      return;
    }
    std::vector<std::string> known{std::string(kAsyncKind)};
    for (const auto& k : model().kinds)
      if (is_relationship_kind(model().kinds, k.name)) known.push_back(k.name);
    auto near = closest(kind, known);
    report(Severity::Warning, at,
           "Unknown relationship kind \"" + kind + "\"" + (near ? "; did you mean " + *near + "?" : ""));
  }

  /// Whether a declared kind comes down to a library's (`kind mine = uml:inherits`), which may be
  /// an element kind or a relationship kind.
  [[nodiscard]] bool declared_from_library(const KindDef& def) const {
    const auto& kinds = result_.model.kinds;
    const KindDef* step = &def;
    for (std::size_t n = 0; n <= kinds.size() && step && step->base; ++n) {
      if (step->base->find(':') != std::string::npos) return true;
      step = find_kind(kinds, *step->base);
    }
    return false;
  }

  void style_block(const Node& node) {
    const Node* selector = node.child(NodeType::StyleSelector);
    const Node* body = node.child(NodeType::StyleBody);
    if (!selector || !body) return;
    StyleRule rule = style_rule(*selector, *body, false);
    if (const Node* kind = selector->child(NodeType::ElementKind))
      (rule.target == StyleTarget::Relationships ? relationship_selector_kinds_ : selector_kinds_).push_back(kind);
    model().styles.push_back(std::move(rule));
    result_.source_map.styles.push_back(style_source(node, *selector, *body));
  }

  StyleSource style_source(const Node& node, const Node& selector, const Node& body) {
    const Node* kind = selector.child(NodeType::ElementKind);
    return {span(node), span(selector), span(body), entries(body), kind ? std::optional(span(*kind)) : std::nullopt};
  }

  /// The rule a `style` block writes, its entries checked. A theme's rule (`in_theme`) may not
  /// set a shape: a theme colours what the document draws.
  StyleRule style_rule(const Node& selector, const Node& body, bool in_theme) {
    StyleRule rule;
    if (selector.child(NodeType::Keyword)) rule.target = StyleTarget::Relationships;
    if (const Node* kind = selector.child(NodeType::ElementKind)) rule.kind = kind_text(*kind);
    if (const Node* tag = selector.child(NodeType::Tag))
      if (const Node* value = tag->child(NodeType::String)) rule.tag = unquote(text(*value));
    BlockKeys said_keys;
    for (const Node* decl : body.all(NodeType::StyleDecl)) {
      const Node* key = decl->child(NodeType::Name);
      if (!key) continue;
      std::string value;
      const Node* str = decl->child(NodeType::String);
      const Node* number = decl->child(NodeType::Number);
      const Node* word = decl->child(NodeType::Identifier);
      const Node* dotted = decl->child(NodeType::QualifiedName);
      if (str)
        value = unquote(text(*str));
      else if (number)
        value = std::string(text(*number));
      else if (word)
        value = std::string(text(*word));
      else if (dotted)
        value = text(*key) == "shape" ? written(*dotted) : std::string(text(*dotted));
      else
        continue;
      std::string k(text(*key));
      bool taken = true;
      if (k == "shape" && in_theme && rule.target != StyleTarget::Relationships) {
        report(Severity::Error, span(*key),
               "A theme colours what the document draws and cannot set a shape: give the kind its shape in "
               "`kind` or in the document's `style` block");
        continue;
      }
      if (k == "shape" && rule.target == StyleTarget::Relationships) {
        report(Severity::Warning, span(*key), "\"shape\" is ignored on relationships");
      } else if (k == "shape") {
        if (!number && is_qualified_name(value)) {
          check_shape(rule.kind.value_or(""), value, span(*decl->last_child()));
          // A block that names an element is checked against its kind once the model is read.
          if (rule.kind) rule_shapes_.push_back({model().styles.size(), value, span(*decl->last_child())});
        } else {
          report(Severity::Error, span(*decl->last_child()), "A shape is a name, such as cylinder or alias:shape");
          continue;
        }
      } else {
        taken = check_block_entry(k, value, span(*key), *decl);
        // A side moves only a port: a block that names something else is checked once the model is read.
        if (taken && k == "side" && rule.kind && !in_theme && rule.target != StyleTarget::Relationships)
          rule_sides_.push_back({model().styles.size(), value, span(*key)});
      }
      if (word) value = style_truth(std::move(value));
      if (key_wins(said_keys, k, taken, *decl)) rule.style.set(std::move(k), std::move(value));
    }
    return rule;
  }

  // ── Model ──

  void model_body(const Node& body, const std::vector<std::string>& scope,
                  const std::optional<GroupId>& group) {
    for (const auto& child : body.children) {
      switch (child.type) {
        case NodeType::ElementDecl: element(child, scope, group); break;
        case NodeType::Relationship: pending_.push_back({&child, scope}); break;
        case NodeType::Scenario: pending_scenario(child, scope); break;
        case NodeType::Group: group_decl(child, scope, group); break;
        case NodeType::Port: removed_port_clause(child, scope); break;
        default: break;
      }
    }
  }

  void pending_scenario(const Node& node, const std::vector<std::string>& scope) {
    scenarios_.push_back({&node, scope});
    if (const Node* name_node = node.child(NodeType::Name))
      scenario_ids_.insert(join(with(scope, std::string(text(*name_node))), "."));
  }

  /// `login = scenario "Log in" { … }`: its steps resolve names as a relationship declared in the
  /// same place does.
  void scenario(const Node& node, const std::vector<std::string>& scope) {
    const Node* name_node = node.child(NodeType::Name);
    if (!name_node) return;
    std::string local(text(*name_node));
    Scenario s;
    s.id = join(with(scope, local), ".");
    const Node* label_node = node.child(NodeType::Label);
    s.name = label_node ? unquote(text(*label_node)) : local;
    const Node* body = node.child(NodeType::SeqBody);
    step_names_.clear();
    refused_names_.clear();
    step_refs_.clear();
    seen_.clear();
    destroyed_.clear();
    if (body) s.steps = sequence_items(*body, scope);
    // Constraints and orderings may name a message written after them.
    for (const auto& [name, at] : step_refs_)
      if (!step_names_.contains(name) && !refused_names_.contains(name))
        report(Severity::Error, at,
               "No message is named \"" + name + "\" in this scenario; name one as " + name + " = a -> b \"…\"");
    // Those are left out, so the scenario's other steps still come in.
    drop_orphan_constraints(s.steps, step_names_);
    std::string id = s.id;
    if (!apply(op::AddScenario{std::move(s)}, span(*name_node))) return;
    ScenarioSource src{span(node), span(*name_node), std::nullopt};
    if (body) src.body = span(*body);
    result_.source_map.scenarios[id] = src;
  }

  /// The complete `classifier`, `shape`, `tag`, `description`, `style` and `prop` clauses of a
  /// declaration, in source order.
  std::vector<ClauseSource> clauses(const Node& node) {
    std::vector<ClauseSource> out;
    for (const auto& c : node.children) {
      const Node* value = c.last_child();
      if (!value || value == c.first_child()) continue;
      using K = ClauseSource::Kind;
      switch (c.type) {
        case NodeType::Classifier: out.push_back({K::Classifier, span(c), unquote(text(*value))}); break;
        case NodeType::Shape: out.push_back({K::Shape, span(c), {}}); break;
        case NodeType::Description: out.push_back({K::Description, span(c), {}}); break;
        case NodeType::StyleProp: out.push_back({K::Style, span(c), {}}); break;
        case NodeType::Tag: out.push_back({K::Tag, span(c), unquote(text(*value))}); break;
        case NodeType::Member:
          out.push_back({K::Member, span(c), unquote(text(*value)), std::string(text(*c.first_child()))});
          break;
        case NodeType::On: out.push_back({K::On, span(c), {}}); break;
        case NodeType::Fact:
          if (const Node* name = c.child(NodeType::Name)) out.push_back({K::Fact, span(c), std::string(text(*name))});
          break;
        case NodeType::In: out.push_back({K::In, span(c), {}}); break;
        case NodeType::Multiplicity:
          // The key says how many values it has: only one with both is rewritten by the patcher.
          out.push_back({K::Multiplicity, span(c), std::to_string(c.all(NodeType::String).size())});
          break;
        case NodeType::End:
          // A stray fact (`a -> b composite`) has no end to stand for.
          if (c.first_child() && c.first_child()->type == NodeType::Keyword)
            out.push_back({text(*c.first_child()) == "source" ? K::SourceEnd : K::TargetEnd, span(c), {}});
          break;
        case NodeType::Prop: {
          auto strings = c.all(NodeType::String);
          if (strings.size() >= 2) out.push_back({K::Prop, span(c), unquote(text(*strings[0]))});
          break;
        }
        default: break;
      }
    }
    return out;
  }

  void element(const Node& node, const std::vector<std::string>& scope,
               const std::optional<GroupId>& group) {
    const Node* name_node = node.child(NodeType::Name);
    const Node* kind_node = node.child(NodeType::ElementKind);
    if (!name_node || !kind_node) return;
    std::string local(text(*name_node));
    std::string id = join(with(scope, local), ".");
    std::string kind = kind_text(*kind_node);
    if (auto dot = kind.find(':'); dot != std::string::npos) {
      // A library's kind: a built-in library's is checked here, one on disk by the host, once it
      // is resolved.
      std::string alias = kind.substr(0, dot);
      if (!result_.source_map.libraries.count(alias))
        report(Severity::Warning, span(*kind_node), "No library is used as \"" + alias + "\"; add `use` for it");
      else
        check_library_kind(kind, span(*kind_node), id, /*declaration=*/false);
    } else if (is_relationship_kind(model().kinds, kind)) {
      // Worded as a library's relationship kind on an element is.
      report(Severity::Warning, span(*kind_node),
             library::KindMiss{library::KindMiss::Why::Relationship, {}}.message(kind, id, {}));
    } else if (!is_builtin_kind(kind) && !find_kind(model().kinds, kind)) {
      unknown_kinds_.emplace_back(span(*kind_node), kind);
    }
    members_as_facts(node, &kind, [&]() -> const KnownFacts& { return element_known(kind); });
    const Node* label_node = node.child(NodeType::Label);
    const Node* body = node.child(NodeType::ModelBody);

    Element e;
    e.id = id;
    e.kind = kind;
    e.name = label_node ? unquote(text(*label_node)) : local;
    if (!scope.empty()) e.parent = join(scope, ".");
    e.group = group;
    NodeTypeSet seen;
    // Filled on its first compartment line.
    const std::optional<std::vector<std::string>>* compartment_names = nullptr;
    const Node* shape_node = nullptr;
    const Node* first_look = nullptr;  // the first `shape` or `style "…"` clause
    const Node* style_node = nullptr;
    std::vector<const Node*> on_clauses;  // `on ship`, resolved once every element is declared
    std::vector<const Node*> in_clauses;  // `in finance europe`, the same
    for (const auto& c : node.children) {
      const Node* value = c.last_child();
      if (c.type == NodeType::On && value == c.first_child()) {
        report(Severity::Error, span(c), "`on` names the element this one is attached to, on the same line: on ship");
        continue;
      }
      if (c.type == NodeType::In && value == c.first_child()) {
        report(Severity::Error, span(c), "`in` names the groups this one belongs to, on the same line: in finance");
        continue;
      }
      if (!value || (value == c.first_child() && c.type != NodeType::End && c.type != NodeType::Multiplicity)) continue;
      switch (c.type) {
        case NodeType::Classifier:
          e.classifiers.push_back(unquote(text(*value)));
          check_element_classifier(e.kind, e.classifiers.back(), span(c));
          break;
        case NodeType::Prop: prop(c, e.properties, node, false); break;
        case NodeType::Description:
          check_repeated(c, seen);
          e.description = unquote(text(*value));
          break;
        case NodeType::Shape:
          check_repeated(c, seen);
          e.shape = written(*value);
          shape_node = value;
          if (!first_look) first_look = &c;
          break;
        case NodeType::Tag: e.tags.push_back(unquote(text(*value))); break;
        case NodeType::StyleProp:
          check_repeated(c, seen);
          style_node = value;
          if (!first_look) first_look = &c;
          break;
        case NodeType::Member: {
          const std::string word(text(*c.first_child()));
          // The kind's compartments, looked up once for all of the element's lines.
          if (!compartment_names) compartment_names = &kind_compartments_of(kind).names;
          if (auto problem = compartment_problem(kind, word, *compartment_names)) {
            report(Severity::Error, span(*c.first_child()), *problem);
            break;
          }
          add_compartment_line(e, word, unquote(text(*value)));
          break;
        }
        // Every `on` and `in` is checked once the elements are declared; the last valid one counts.
        case NodeType::On: on_clauses.push_back(&c); break;  // resolve_on reports a repeat
        case NodeType::In: in_clauses.push_back(&c); break;  // and resolve_in

        case NodeType::Multiplicity:
          report(Severity::Error, span(c),
                 "A multiplicity is written on a line, at its ends: a -> b source multiplicity \"1\" target "
                 "multiplicity \"*\"");
          break;
        case NodeType::End:
          report_after_in(node, c, Severity::Error,
                          "\"" + std::string(text(*c.first_child())) +
                              "\" says what a line says about its end; an element has none");
          break;
        case NodeType::Fact: fact_clause(c, e.facts); break;
        default: break;
      }
    }
    if (!on_clauses.empty()) pending_on_.push_back({id, std::move(on_clauses), scope});
    if (auto facts = fact_or_prop(node); facts && (*facts == NodeType::Fact || props_may_be_facts_))
      pending_facts_.push_back({id, false, *facts == NodeType::Fact, &node, scope});
    if (!in_clauses.empty()) pending_in_.push_back({id, std::move(in_clauses), scope});
    if (first_look && !keeps_inline_look(e.properties)) {
      // A look is a style rule; only a draw.io import keeps its strings on the declaration.
      looks_on_declaration(*first_look, id, e.shape, style_node);
      e.shape.reset();
      shape_node = nullptr;
    } else if (style_node) {
      e.style = inline_style(*style_node);
    }
    if (shape_node) check_shape(kind, *e.shape, span(*shape_node));

    // A port sits on the edge of the element it is declared in, and holds nothing.
    const bool port = is_port(e.kind);
    if (port && scope.empty()) {
      // The model has no place for it, so it is left out (and the lines to it report that).
      report(Severity::Error, span(*kind_node),
             "A port sits on an element's edge: declare it in that element's body, as `api = component { " + local +
                 " = " + kind + " }`");
      return;
    }
    bool holds_nothing = false;  // its braces are kept in the source map, and not read
    if (port && body && std::any_of(body->children.begin(), body->children.end(), [](const Node& c) {
          return c.type == NodeType::ElementDecl || c.type == NodeType::Relationship || c.type == NodeType::Scenario ||
                 c.type == NodeType::Group || c.type == NodeType::Port;
        })) {
      report(Severity::Error, span(*body), "A port holds nothing: declare what is in its braces beside it");
      holds_nothing = true;
    }

    if (!apply(op::AddElement{std::move(e)}, span(*name_node))) return;
    ElementSource src{span(node), span(*name_node), span(*kind_node), std::nullopt, std::nullopt, {}};
    if (label_node) src.label = span(*label_node);
    if (body) src.body = span(*body);
    src.clauses = clauses(node);
    result_.source_map.elements[id] = std::move(src);
    if (body && !holds_nothing) {
      // Groups do not cross element boundaries: children start outside any group.
      auto inner = with(scope, local);
      for (const auto& child : body->children) {
        if (child.type == NodeType::ElementDecl)
          element(child, inner, std::nullopt);
        else if (child.type == NodeType::Relationship)
          pending_.push_back({&child, inner});
        else if (child.type == NodeType::Scenario)
          pending_scenario(child, inner);
        else if (child.type == NodeType::Group)
          group_decl(child, inner, std::nullopt);
        else if (child.type == NodeType::Port)
          removed_port_clause(child, inner);
      }
    }
  }

  /// Warns when a uml element's or line's classifier is a keyword a uml kind draws: `uml:class …
  /// classifier "enumeration"` is a `uml:enumeration`, `uml:node … classifier "device"` a
  /// `uml:device`, `-[uml:depends]-> … classifier "include"` a `-[uml:includes]->`, and on the
  /// kind that draws it the classifier would repeat it. The keywords are the library's.
  void check_kind_classifier(const std::string& written, const std::string& classifier, Span at, bool line) {
    // A kind declared on a uml kind (`kind phone = uml:node { }`) draws as its root does.
    const std::string kind = relationship_kind_root(result_.model.kinds, written);
    const auto dot = kind.find(':');
    if (dot == std::string::npos || !result_.model.libraries) return;
    const std::string_view alias = std::string_view(kind).substr(0, dot);
    const auto& uses = *result_.model.libraries;
    // Only a library the document uses: an unknown kind has a warning of its own.
    if (std::none_of(uses.begin(), uses.end(), [&](const LibraryUse& u) { return u.alias == alias && u.name == "uml"; }))
      return;
    const std::string_view own_kind = std::string_view(kind).substr(dot + 1);
    const auto said = library::uml_keyword_kind(classifier, line);
    if (!said) return;
    if (*said == own_kind) {
      report(Severity::Warning, at,
             "classifier \"" + classifier + "\" is the keyword " + written +
                 " draws already: leave the classifier out");
      return;
    }
    std::string better = std::string(alias) + ':' + std::string(*said);
    if (written != kind) {
      // A declared kind keeps its look: a kind built on the other one, not the declared kind
      // dropped. The one to rebase is the kind in the chain that sits on the uml kind.
      std::string on_root = written;
      for (std::size_t n = 0; n <= result_.model.kinds.size(); ++n) {
        const KindDef* def = find_kind(result_.model.kinds, on_root);
        if (!def || !def->base || *def->base == kind) break;
        on_root = *def->base;
      }
      report(Severity::Warning, at,
             "classifier \"" + classifier + "\" is what " + better + " says: build a kind on " + better +
                 " (kind " + on_root + " = " + better + " { … }, or a new one) and leave the classifier out");
      return;
    }
    if (line) better = "-[" + better + "]->";
    report(Severity::Warning, at,
           "classifier \"" + classifier + "\" is what " + better + " says: write " + better +
               " and leave the classifier out");
  }
  void check_element_classifier(const std::string& kind, const std::string& classifier, Span at) {
    check_kind_classifier(kind, classifier, at, false);
  }
  void check_line_classifier(const std::string& kind, const std::string& classifier, Span at) {
    check_kind_classifier(kind, classifier, at, true);
  }

  /// The warning for a kind that is neither built in nor a library's, with what was likely meant.
  /// Worked out once per kind: a misspelt kind is usually on many elements.
  const std::string& unknown_kind(const std::string& kind) {
    auto it = unknown_kind_messages_.find(kind);
    if (it == unknown_kind_messages_.end()) it = unknown_kind_messages_.emplace(kind, unknown_kind_message(kind)).first;
    return it->second;
  }
  [[nodiscard]] std::string unknown_kind_message(const std::string& kind) const {
    std::string message = "Unknown element kind \"" + kind + "\"";
    // UML's, BPMN's and the flowchart's kinds are their libraries': `uml:class`, `bpmn:task`,
    // `fc:tape`.
    // A library the document already uses wins: `data` is both bpmn's and the flowchart's. When it
    // uses more than one that has the kind, each is named.
    std::vector<std::string> libraries;
    for (const char* name : {"uml", "bpmn", "flowchart"})
      if (library::builtin_kind_ids(name).count(kind)) libraries.emplace_back(name);
    if (!libraries.empty()) {
      std::string used;
      if (const auto& uses = result_.model.libraries)
        for (const auto& library : libraries)
          for (const auto& use : *uses)
            if (use.name == library && !use.alias.empty()) used += (used.empty() ? "" : " or ") + use.alias + ':' + kind;
      if (!used.empty()) return message + "; write " + used;
      std::string names;
      std::string fixes;
      for (std::size_t i = 0; i < libraries.size(); ++i) {
        std::string_view sep;  // "a", "a and b", "a, b, and c"
        if (i + 1 < libraries.size())
          sep = i == 0 ? "" : ", ";
        else if (i > 0)
          sep = libraries.size() > 2 ? ", and " : " and ";
        names += sep;
        names += libraries[i];
        // The `use` the apps' Add would write: the preferred alias (`fc` for the flowchart library,
        // as the docs write it), or `fc2`, `fc3`… when the document has the name. Asked once the
        // model is lowered, so that every name is known (unknown-kind warnings wait for it).
        const LibraryUse use = library::new_library_use(result_.model, libraries[i]);
        fixes += std::string(i == 0 ? "" : ", or ") + "add use \"" + library_spec(use) + "\"" +
                 (use.alias == default_library_alias(use.name) ? "" : " as " + use.alias) + " and write " +
                 use.alias + ':' + kind;
      }
      return message + ": it is the " + names + (libraries.size() == 1 ? " library's; " : " libraries'; ") + fixes;
    }
    if (is_base_shape(kind)) {
      std::string drawn_by;
      if (kind != "rect" && kind != "rounded")
        for (const auto& k : builtin_kinds())
          if (kind_shape(k) == kind) drawn_by += (drawn_by.empty() ? "" : " or ") + k;
      return message + ": " + kind + " is a shape. " +
             (drawn_by.empty() ? "Give a kind and the shape, as container \"…\" shape " + kind
                               : "Use a kind that draws it (" + drawn_by + "), or any kind with shape " + kind);
    }
    std::vector<std::string> known = builtin_kinds();
    for (const auto& k : result_.model.kinds) known.push_back(k.name);
    if (auto near = closest(kind, known)) return message + "; did you mean " + *near + "?";
    return message;
  }

  /// Warns when a `shape` gives a kind whose outline is its meaning (a decision's rhombus, a
  /// person's figure, a start's rounded ends) the outline of another such kind.
  /// A library kind's notation is its outline too: a `uml:state` is a rounded box, whose outline
  /// is its own family unless it is a person's, a decision's or a start's (`uml:actor`,
  /// `bpmn:gateway`, `uml:initial`).
  void check_shape(const std::string& kind, const std::string& shape, Span at) {
    if (shape.find(':') != std::string::npos) return;  // a library's shape
    std::optional<std::string> outline = kind_shape(kind);
    std::string_view kind_family = outline ? outline_family_of_shape(*outline) : std::string_view{};
    if (!outline && (outline = library_kind_outline(kind))) {
      kind_family = outline_family_of_shape(*outline);
      if (kind_family.empty()) kind_family = kind;
    }
    std::string_view shape_family = outline_family_of_shape(base_shape(shape, kind));
    if (kind_family.empty() || shape_family.empty() || kind_family == shape_family) return;
    report(Severity::Warning, at,
           "shape " + shape + " contradicts kind " + kind + ", which draws as " + outline.value_or("rect") +
               ": the kind still says what the element is (as in BPMN export)");
  }

  /// The outline a built-in library's kind is built on (`rounded` for `uml:state`), or none for
  /// any other kind; a library on disk only the host knows.
  [[nodiscard]] std::optional<std::string> library_kind_outline(std::string_view kind) const {
    const std::string library = builtin_library_of(kind);
    if (library.empty()) return std::nullopt;
    const Json* bundle = library::builtin_bundle(library);
    const Json* kinds = bundle ? bundle->get("kinds") : nullptr;
    const Json* own = kinds && kinds->is_object() ? kinds->get(kind.substr(kind.find(':') + 1)) : nullptr;
    const Json* base = own && own->is_object() ? own->get("base") : nullptr;
    if (!base || !base->is_string()) return std::nullopt;
    return base->as_string();
  }

  /// A built-in library's kind as an element's kind comes down to it (`bpmn:lane`, also for
  /// `kind team = bpmn:lane`): its library, its id there and its manifest entry; nothing for any
  /// other kind.
  struct LibraryKind {
    std::string library;
    std::string alias;
    std::string id;
    const Json* entry = nullptr;
  };
  [[nodiscard]] std::optional<LibraryKind> library_kind(std::string_view kind) const {
    const std::string root = relationship_kind_root(result_.model.kinds, kind);
    const auto dot = root.find(':');
    if (dot == std::string::npos) return std::nullopt;
    std::string library = builtin_library_of(root);
    if (library.empty()) return std::nullopt;
    const Json* bundle = library::builtin_bundle(library);
    const Json* kinds = bundle ? bundle->get("kinds") : nullptr;
    std::string id = root.substr(dot + 1);
    const Json* entry = kinds && kinds->is_object() ? kinds->get(id) : nullptr;
    if (!entry || !entry->is_object()) return std::nullopt;
    return LibraryKind{std::move(library), root.substr(0, dot), std::move(id), entry};
  }

  /// What the library kind of `owner` lets its elements own (`"owns": ["lane"]`), or nothing when
  /// they may own anything.
  struct Owns {
    LibraryKind kind;
    const Json* list;
  };
  /// Resolved once per kind and pass: every child of a pool asks about the same kind.
  [[nodiscard]] const Owns* owns_of(const Element& owner) const {
    auto [it, inserted] = owns_by_kind_.try_emplace(owner.kind);
    if (inserted) {
      auto kind = library_kind(owner.kind);
      const Json* list = kind ? kind->entry->get("owns") : nullptr;
      if (list && list->is_array()) it->second = Owns{std::move(*kind), list};
    }
    return it->second ? &*it->second : nullptr;
  }
  /// Filled only by check_owned_kinds, after every kind is declared.
  mutable std::map<std::string, std::optional<Owns>, std::less<>> owns_by_kind_;

  /// Whether `owns` lets its element own `child`: the child's kind, or a kind of the same library
  /// it is built on, is listed.
  [[nodiscard]] bool owns_kind(const Owns& owns, const Element& child) const {
    auto kind = library_kind(child.kind);
    if (!kind || kind->library != owns.kind.library) return false;
    const Json* kinds = library::builtin_bundle(kind->library)->get("kinds");
    std::set<std::string, std::less<>> seen;
    for (std::string k = kind->id; !k.empty() && seen.insert(k).second;) {
      for (const Json& listed : owns.list->as_array())
        if (listed.is_string() && listed.as_string() == k) return true;
      // The kind it is built on is its `kind` (`usertask` is a `task`); `base` names the shape it
      // is drawn as, and counts only where it names one of the library's kinds.
      const Json* entry = kinds->get(k);
      const Json* next = nullptr;
      for (const char* key : {"kind", "base"})
        if (const Json* v = entry && entry->is_object() ? entry->get(key) : nullptr;
            !next && v && v->is_string() && kinds->get(v->as_string()))
          next = v;
      k = next ? next->as_string() : std::string();
    }
    return false;
  }

  /// The nearest element above `id` that may own `child` (a BPMN lane's pool), or nothing when
  /// only the model may.
  [[nodiscard]] const Element* allowed_owner(const std::optional<ElementId>& id, const Element& child) const {
    const auto& elements = result_.model.elements;
    for (const Element* e = id ? elements.find(*id) : nullptr; e; e = e->parent ? elements.find(*e->parent) : nullptr) {
      const Owns* owns = owns_of(*e);
      if (!owns || owns_kind(*owns, child)) return e;
    }
    return nullptr;
  }

  /// Whether `e` is declared somewhere inside `ancestor` (ids are dotted scope paths).
  [[nodiscard]] static bool inside(const Element& e, std::string_view ancestor) {
    return e.id != ancestor && is_within(e.id, ancestor);
  }

  [[nodiscard]] const Element* model_element(const std::optional<ElementId>& id) const {
    return id ? result_.model.elements.find(*id) : nullptr;
  }

  /// A library kind that `owns` only some kinds (`"owns": ["lane"]`: a BPMN lane owns its child
  /// lanes, and lists its flow nodes without owning them). An element of another kind inside one
  /// is an error that shows the membership to write instead, `in <the owner>`; and an element `in`
  /// one gets a warning when the membership cannot be said in the library's terms: the group is
  /// not under the owner the element is declared directly in (a lane of another pool, of the pool
  /// around its sub-process, or at the top of the model), or the element is in two of one
  /// owner's groups (two lanes of one lane set) or in a group and the group it is part of.
  void check_owned_kinds() {
    const Model& m = model();
    for (const Element& element : m.elements) {
      const Element* parent = model_element(element.parent);
      auto src = result_.source_map.elements.find(element.id);
      if (src == result_.source_map.elements.end()) continue;
      if (parent) {
        if (const Owns* owns = owns_of(*parent); owns && !owns_kind(*owns, element)) {
          std::string listed;
          for (const Json& k : owns->list->as_array())
            if (k.is_string()) listed += (listed.empty() ? "" : ", ") + owns->kind.alias + ':' + k.as_string();
          const std::string root = owns->kind.alias + ':' + owns->kind.id;
          const std::string what = parent->kind == root ? root : parent->kind + " (a " + root + ")";
          // Where it goes instead: the nearest element above that may own it, and the group's
          // name as it resolves from there.
          const Element* to = allowed_owner(parent->parent, element);
          const std::string group = to ? parent->id.substr(to->id.size() + 1) : parent->id;
          const std::string where = to ? "in " + std::string(last_name(to->id)) : "at the top of the model";
          const std::string local(last_name(element.id));
          report(Severity::Error, src->second.name,
                 "A " + what + " owns only " + listed + ", so " + local + " cannot be inside " +
                     std::string(last_name(parent->id)) + ": declare it " + where + " and write `" + local + " = … in " +
                     group + "`");
        }
      }
      if (element.member_of.empty()) continue;
      Span at = src->second.name;
      for (const auto& c : src->second.clauses)
        if (c.kind == ClauseSource::Kind::In) at = c.span;
      std::vector<const Element*> listing;  // the groups it is in that own only some kinds
      for (const auto& g : element.member_of)
        if (const Element* group = m.elements.find(g); group && owns_of(*group)) listing.push_back(group);
      // A group lists only what its owner holds directly: an element of another pool, of a
      // sub-process, or of the model is not in it (BPMN: a lane set divides its own process).
      const Element* own = allowed_owner(element.parent, element);
      for (const Element* group : listing) {
        const Element* owner = allowed_owner(group->parent, element);
        if (owner == own) continue;
        const std::string gn(last_name(group->id)), en(last_name(element.id));
        if (owner)
          report(Severity::Warning, at,
                 gn + " is part of " + std::string(last_name(owner->id)) + ", so " + en +
                     " is in it only when declared directly inside " + std::string(last_name(owner->id)) +
                     ": declare it there, or leave out " + gn);
        else
          report(Severity::Warning, at,
                 gn + " is at the top of the model, so " + en +
                     " is in it only when declared at the top of the model: declare it there, or leave out " + gn);
      }
      for (std::size_t i = 0; i < listing.size(); ++i)
        for (std::size_t j = 0; j < listing.size(); ++j) {
          if (i == j) continue;
          const Element& a = *listing[i];
          const Element& b = *listing[j];
          const std::string an(last_name(a.id)), bn(last_name(b.id));
          if (inside(a, b.id))
            report(Severity::Warning, at, "in " + an + " already puts it in " + bn + ", which holds " + an + ": leave out " + bn);
          else if (i < j && !inside(b, a.id) && allowed_owner(a.parent, element) == allowed_owner(b.parent, element)) {
            // Two groups of one owner, neither holding the other: they lie in different groups of
            // the set they meet in (sales.desk and billing both divide shop).
            const Element* common = model_element(a.parent);
            while (common && !inside(b, common->id)) common = model_element(common->parent);
            report(Severity::Warning, at,
                   an + " and " + bn + " divide the same " +
                       (common ? std::string(last_name(common->id)) : std::string("model")) + ": it can be in one of them");
          }
        }
    }
  }

  /// A kind's name picks that kind, so no element, line or scenario may take one, at any level of
  /// nesting; and a line's name picks the line, so it may not be an element's id either. Each
  /// clash is an error at the name (docs/decisions/a-kinds-name-is-not-an-id.md).
  void check_names_are_not_kinds(const NameSet& in_use) {
    // What the word is, for the message; nothing when it is no kind's name (is_kind_name).
    auto kind_of = [&](std::string_view name) -> std::optional<std::string> {
      if (!is_kind_name(result_.model, name, in_use)) return std::nullopt;
      if (name == kTagKeyword) return "starts a tag in a selector";
      if (name == kRelationshipBase) return "is the word for every relationship";
      if (name == kAsyncKind) return "is the built-in relationship kind, written ->>";
      if (std::ranges::find(kBuiltinKinds, name) != std::end(kBuiltinKinds)) return "is a built-in kind";
      if (find_kind(result_.model.kinds, name)) return "is a kind this file declares";
      if (result_.source_map.libraries.count(name)) return "is the alias of a library this file uses";
      return "is a kind in this file";
    };
    auto quoted = [](std::string_view name) { return "\"" + std::string(name) + "\" "; };
    for (const auto& [id, src] : result_.source_map.elements) {
      std::string_view name = last_name(id);
      if (auto what = kind_of(name))
        report(Severity::Error, src.name,
               quoted(name) + *what + ", so it cannot name an element: give the element another name");
    }
    for (const auto& [id, src] : result_.source_map.scenarios) {
      std::string_view name = last_name(id);
      if (auto what = kind_of(name))
        report(Severity::Error, src.name,
               quoted(name) + *what + ", so it cannot name a scenario: give the scenario another name");
    }
    for (const auto& [id, src] : result_.source_map.relationships) {
      if (!src.id) continue;
      // (A line named as an element is lowered with the id its ends give it, and said so.)
      if (auto what = kind_of(id))
        report(Severity::Error, *src.id, "\"" + id + "\" " + *what + ", so it cannot name a line: name the line otherwise");
    }
  }

  /// A block with a tag (alone, with a kind, or naming an item) whose tag nothing of its side has
  /// applies to nothing: say so, as for a kind nothing has, since an imported item's whole look
  /// hangs on its tag matching its block.
  void check_tag_blocks() {
    const auto& styles = result_.model.styles;
    if (std::none_of(styles.begin(), styles.end(), [](const StyleRule& r) { return r.tag.has_value(); })) return;
    std::array<std::set<std::string_view, std::less<>>, 2> tags;  // of elements, of lines
    for (const auto& e : result_.model.elements) tags[0].insert(e.tags.begin(), e.tags.end());
    for (const auto& r : result_.model.relationships) tags[1].insert(r.tags.begin(), r.tags.end());
    for (std::size_t i = 0; i < styles.size() && i < result_.source_map.styles.size(); ++i) {
      const StyleRule& rule = styles[i];
      if (!rule.tag) continue;
      // A relationship kind's block without `relationship` is an error already; a block that
      // names a line picks by the lines' tags.
      const bool names_element = rule.kind && result_.model.elements.contains(*rule.kind);
      const bool names_line = rule.kind && !names_element && result_.model.relationships.contains(*rule.kind);
      if (rule.target == StyleTarget::Elements && rule.kind && !names_element && !names_line &&
          names_relationship_kind(*rule.kind))
        continue;
      const bool line = rule.target == StyleTarget::Relationships || names_line;
      const auto& have = tags[line ? 1 : 0];
      if (have.contains(*rule.tag)) continue;
      std::string hint;
      if (!line && !rule.kind && tags[1].contains(*rule.tag))
        hint = "; lines have it: write `style relationship tag \"" + *rule.tag + "\" { … }`";
      else if (const auto near = closest(*rule.tag, have))
        hint = "; did you mean \"" + *near + "\"?";
      report(Severity::Warning, result_.source_map.styles[i].selector,
             std::string("No ") + (line ? "line" : "element") + " has the tag \"" + *rule.tag +
                 "\", so this style block applies to nothing" + hint);
    }
  }

  /// Warns about kinds in style selectors that nothing could have: not built in, not a used
  /// library's, and on no element of the model.
  void check_selector_kinds(const NameSet& in_use) {
    // An element's own block: its shape against the element's kind, as a `shape` clause was.
    for (const auto& [index, shape, at] : rule_shapes_) {
      const auto& kind = result_.model.styles[index].kind;
      const Element* e = kind ? result_.model.elements.find(*kind) : nullptr;
      if (e && !in_use.contains(*kind)) check_shape(e->kind, shape, at);
    }
    for (const auto& side : rule_sides_) {
      const std::string& kind = *result_.model.styles[side.rule].kind;
      const Element* e = in_use.contains(kind) ? nullptr : result_.model.elements.find(kind);
      if (e ? is_port(e->kind) : is_port(kind)) continue;
      if (!e && !known_kind(kind)) continue;  // an unknown selector, reported already
      // The example names one of the element's own ports when it has one.
      std::string port = e ? kind + ".http" : "api.http";
      if (e)
        for (const auto& child : result_.model.elements)
          if (child.parent == kind && is_port(child.kind)) {
            port = child.id;
            break;
          }
      report(Severity::Warning, side.at,
             "\"" + kind + "\" is not a port, so `side` does nothing here: give it to the port, as `style " + port +
                 " { side " + side.value + " }`");
    }
    for (const Node* node : relationship_selector_kinds_) {
      std::string kind = kind_text(*node);
      if (result_.model.relationships.contains(kind) && !names_relationship_kind(kind)) {
        report(Severity::Warning, span(*node),
               "`relationship` takes a relationship kind, and \"" + kind + "\" is a line's name: write `style " + kind +
                   " { … }`");
        continue;
      }
      check_relationship_kind(kind, span(*node), true);
    }
    if (selector_kinds_.empty() && theme_selector_kinds_.empty()) return;
    std::vector<std::string> kinds = builtin_kinds();
    for (const auto& k : result_.model.kinds) kinds.push_back(k.name);
    for (const auto& e : result_.model.elements)
      if (std::find(kinds.begin(), kinds.end(), e.kind) == kinds.end()) kinds.push_back(e.kind);
    for (const Node* node : selector_kinds_) {
      std::string kind = kind_text(*node);
      bool is_kind = std::find(kinds.begin(), kinds.end(), kind) != kinds.end();
      // An element's id styles that one element, as it picks one in `include`.
      // No id is a kind's name (check_names_are_not_kinds), so the word is one or the other.
      if (result_.model.elements.contains(kind)) {
        // Renaming the element renames the selector only while no element or declaration uses
        // the name as a kind, as ChangeElementId decides.
        if (!in_use.contains(kind)) referenced(*node, Endpoint{kind});
        continue;
      }
      // So does a named relationship's.
      if (result_.model.relationships.contains(kind)) continue;
      // A relationship kind's rule says so after `relationship`, as `style relationship` does for
      // every line; without it the rule would style elements of a kind no element has.
      if (names_relationship_kind(kind)) {
        report(Severity::Error, span(*node),
               "A rule for a relationship kind starts with `relationship`: write `style relationship " + kind +
                   " { … }`");
        continue;
      }
      if (is_kind) continue;
      unknown_selector_kind(kind, span(*node), kinds);
    }
    // A theme's rules name kinds and tags: the theme serves any document, whose ids it cannot know.
    for (const auto& [node, target] : theme_selector_kinds_) {
      std::string kind = kind_text(*node);
      if (result_.model.relationships.contains(kind)) {
        report(Severity::Error, span(*node),
               "\"" + kind + "\" is a line's name, and a theme's rule names a kind: style the line in the document");
        continue;
      }
      if (target == StyleTarget::Relationships) {
        check_relationship_kind(kind, span(*node), true);
        continue;
      }
      if (result_.model.elements.contains(kind)) {
        report(Severity::Error, span(*node),
               "\"" + kind + "\" is an element's id, and a theme's rule names a kind: style the element in the document");
        continue;
      }
      if (names_relationship_kind(kind)) {
        report(Severity::Error, span(*node),
               "A rule for a relationship kind starts with `relationship`: write `style relationship " + kind +
                   " { … }`");
        continue;
      }
      if (std::find(kinds.begin(), kinds.end(), kind) == kinds.end()) unknown_selector_kind(kind, span(*node), kinds);
    }
  }

  /// Warns about a selector's kind that is not built in, declared or on any element: a library's
  /// whose alias is not used, or a likely misspelling.
  void unknown_selector_kind(const std::string& kind, Span at, const std::vector<std::string>& kinds) {
    if (auto dot = kind.find(':'); dot != std::string::npos) {
      if (!result_.source_map.libraries.count(kind.substr(0, dot)))
        report(Severity::Warning, at, "No library is used as \"" + kind.substr(0, dot) + "\"; add `use` for it");
      return;
    }
    auto near = closest(kind, kinds);
    report(Severity::Warning, at,
           "No element has the kind \"" + kind + "\", so this style block applies to nothing" +
               (near ? "; did you mean " + *near + "?" : ""));
  }

  /// Whether an element of `kind` is a port: of the built-in kind, or of a kind built on it.
  bool is_port(const std::string& kind) {
    if (kind == kPortKind) return true;
    // Each kind's answer once, while the declared kinds stay as they are.
    if (port_kinds_for_ != model().kinds.size()) {
      port_kinds_.clear();
      port_kinds_for_ = model().kinds.size();
    }
    if (auto it = port_kinds_.find(kind); it != port_kinds_.end()) return it->second;
    if (!find_kind(model().kinds, kind) && kind.find(':') == std::string::npos)
      return port_kinds_.emplace(kind, false).first->second;
    if (!kind_bases_) kind_bases_ = library::builtin_kind_bases(result_.model.libraries);
    return port_kinds_.emplace(kind, is_port_kind(model().kinds, kind, *kind_bases_)).first->second;
  }

  /// The `port http north` clause, which a child of kind port replaced: an error that shows the
  /// child, and the style block that gives it its side.
  void removed_port_clause(const Node& node, const std::vector<std::string>& scope) {
    const Node* name_node = node.child(NodeType::Name);
    if (!name_node) return;
    const std::string name(text(*name_node));
    if (scope.empty()) {
      report(Severity::Error, span(node),
             "A port sits on an element's edge: declare it in that element's body, as `api = component { " + name +
                 " = port }`");
      return;
    }
    std::string message = "A port is a child of kind port: write `" + name + " = port`";
    if (const Node* side = node.child(NodeType::PortSide))
      message += ", and its side in a style block: `style " + join(scope, ".") + "." + name + " { side " +
                 std::string(text(*side)) + " }`";
    report(Severity::Error, span(node), message);
  }

  void group_decl(const Node& node, const std::vector<std::string>& scope,
                  const std::optional<GroupId>& parent) {
    const Node* label_node = node.child(NodeType::Label);
    const Node* body = node.child(NodeType::ModelBody);
    if (!label_node || !body) return;
    std::string name = unquote(text(*label_node));
    std::string base = parent ? *parent + "/" + name : join(with(scope, name), "/");
    std::string id = base;
    for (int n = 2; model().groups.contains(id); ++n) id = base + "#" + std::to_string(n);
    if (!apply(op::AddGroup{{id, name, parent}}, span(*label_node))) return;
    result_.source_map.groups[id] = {span(node), span(*body)};
    model_body(*body, scope, id);
  }

  /// Whether a text reads as a multiplicity (`1`, `0..*`, `1, 3..5`), not a name.
  static bool reads_as_multiplicity(std::string_view t) {
    return !t.empty() && std::ranges::all_of(t, [](char c) {
      return (c >= '0' && c <= '9') || c == '*' || c == '.' || c == ',' || c == ' ' || c == 'n' || c == 'm' ||
             c == 'N' || c == 'M';
    });
  }

  /// An end clause's role and facts, into `end`. A fact said twice, and two that contradict each
  /// other (`composite shared`, `navigable not navigable`), get a message; the last one wins. So do
  /// an empty text, a fact cut short, a misspelt one and a role written after the facts.
  /// `facts` are the line's: one written after the end, on its line, says where it goes.
  void relationship_end(const Node& clause, RelationshipEnd& end, std::span<const FactSpec> facts = {}) {
    const std::string_view keyword = text(*clause.first_child());
    enum Fact : unsigned { Multiplicity, Navigable, Composite, Shared, Owned, Count };
    std::bitset<Count> said;
    auto once = [&](const Node& fact, Fact f) {
      if (said[f]) report(Severity::Warning, span(fact), "`" + std::string(text(fact)) + "` is already said for this end");
      said[f] = true;
    };
    // The text of a fact or a role, or nothing for an empty one, which says nothing.
    auto value_of = [&](const Node& at, const Node* value) -> std::optional<std::string> {
      std::string v = unquote(text(*value));
      if (v.empty()) {
        report(Severity::Warning, span(at), "`" + std::string(text(at)) + "` is empty and says nothing; remove it");
        return std::nullopt;
      }
      return v;
    };
    bool role_written = false;
    std::string_view previous;  // the fact before, by its first word
    bool fact_value = false;    // the next word is the value of a line's fact written here
    for (const auto& c : clause.children) {
      if (c.type == NodeType::String) {
        role_written = true;
        if (auto role = value_of(c, &c)) end.role = role;
        continue;
      }
      if (c.type != NodeType::EndFact || !c.first_child()) continue;
      const Node& first = *c.first_child();
      if (first.type == NodeType::String && previous == "multiplicity" && reads_as_multiplicity(unquote(text(first)))) {
        // `source multiplicity "1" "*"`: the old clause's two ends, written on one.
        report(Severity::Error, span(c),
               "An end has one multiplicity; the other end's goes in `" +
                   std::string(keyword == "source" ? "target" : "source") + " multiplicity " + std::string(text(first)) +
                   "`");
        previous = {};
        continue;
      }
      if (first.type == NodeType::String) {
        // A text after the facts: a role in the wrong place, or a second one.
        report(Severity::Error, span(c),
               role_written ? "An end has one role, right after `" + std::string(keyword) + "`"
                            : "An end's role goes right after `" + std::string(keyword) + "`: write `" +
                                  std::string(keyword) + " " + std::string(text(first)) + " …`");
        if (!role_written)
          if (auto role = value_of(c, &first)) end.role = role;
        role_written = true;
        previous = {};
        continue;
      }
      if (std::exchange(fact_value, false)) continue;  // the value of a line's fact, said above
      const std::string_view word = text(first);
      previous = word;
      const Node* value = c.child(NodeType::String);
      if (word == "multiplicity" || word == "qualifier") {
        if (!value) {
          report(Severity::Error, span(c),
                 "`" + std::string(word) + "` takes its text in quotes: `" + std::string(word) +
                     (word == "multiplicity" ? " \"1..*\"`" : " \"id: UUID\"`"));
          continue;
        }
        auto v = value_of(c, value);
        if (word == "multiplicity") {
          once(c, Multiplicity);
          if (v) end.multiplicity = std::move(v);
        } else if (v) {
          end.qualifiers.push_back(std::move(*v));
        }
      } else if (word == "navigable" || word == "not") {
        if (word == "not" && c.children.size() < 2) {
          report(Severity::Error, span(c), "`not` takes `navigable`: write `not navigable`");
          continue;
        }
        const bool navigable = word == "navigable";
        if (end.navigable && *end.navigable != navigable)
          report(Severity::Error, span(c), "An end is navigable or not navigable, not both; the last one wins");
        else
          once(c, Navigable);
        end.navigable = navigable;
      } else if (word == "composite" || word == "shared") {
        const Aggregation a = word == "composite" ? Aggregation::Composite : Aggregation::Shared;
        if (end.aggregation != Aggregation::None && end.aggregation != a)
          report(Severity::Error, span(c), "An end is composite or shared, not both; the last one wins");
        else
          once(c, word == "composite" ? Composite : Shared);
        end.aggregation = a;
      } else if (word == "owned") {
        once(c, Owned);
        end.owned = true;
      } else {
        static constexpr std::array<std::string_view, 7> kFacts{"multiplicity", "navigable", "not", "composite",
                                                                "shared",       "owned",     "qualifier"};
        std::string message = "An end says no `" + std::string(word) + "`";
        if (const FactSpec* spec = find_fact_spec(facts, word)) {
          message = "`" + std::string(word) + "` is a fact of the line: write it before `" + std::string(keyword) +
                    "`, or on a line of its own";
          fact_value = spec->type != FactType::Text && !c.child(NodeType::String);
        }
        else if (auto near = closest(std::string(word), kFacts)) message += "; did you mean `" + *near + "`?";
        else if (c.child(NodeType::String) && is_compartment_name(word))
          // `attribute "x"` after the facts: a compartment's line, which a line has none of.
          message = "A line has no compartments: \"" + std::string(word) + "\" adds a line to an element's compartment";
        else
          message += ": it says a role, `multiplicity \"…\"`, `navigable`, `not navigable`, `composite`, `shared`, "
                     "`owned` or `qualifier \"…\"`";
        report(Severity::Error, span(c), message);
      }
    }
  }

  /// The end clauses that said an end's aggregation and its navigability, for messages.
  struct EndClauses {
    const Node* aggregation = nullptr;
    const Node* navigable = nullptr;
  };

  /// A line's end that contradicts what its kind presets (`-[uml:composes]-> … source shared`):
  /// the line's own fact wins, with a warning that points at the kind that says it.
  void check_against_preset(const Relationship& r, const EndClauses& source_clause, const EndClauses& target_clause,
                            Span at) {
    if (!r.kind || (r.source_end.empty() && r.target_end.empty())) return;
    // The same for every line of the kind, so worked out once per kind.
    auto found = kind_ends_.find(*r.kind);
    if (found == kind_ends_.end()) {
      const std::string root = relationship_kind_root(result_.model.kinds, *r.kind);
      const std::string library = builtin_library_of(root);
      found = kind_ends_
                  .emplace(*r.kind, library.empty() ? std::nullopt
                                                    : library::builtin_relationship_ends(
                                                          library, std::string_view(root).substr(root.find(':') + 1)))
                  .first;
    }
    if (!found->second) return;
    const auto& [source_preset, target_preset] = *found->second;
    for (const auto& [side, end, clause, preset] :
         {std::tuple{"source", &r.source_end, &source_clause, &source_preset},
          std::tuple{"target", &r.target_end, &target_clause, &target_preset}}) {
      const bool aggregation = preset->aggregation != Aggregation::None && end->aggregation != Aggregation::None &&
                               end->aggregation != preset->aggregation;
      const bool navigable = preset->navigable && end->navigable && *end->navigable != *preset->navigable;
      if (!aggregation && !navigable) continue;
      std::string says;
      if (aggregation) says = preset->aggregation == Aggregation::Composite ? "composite" : "shared";
      if (navigable) says += std::string(says.empty() ? "" : " and ") + (*preset->navigable ? "navigable" : "not navigable");
      const Node* said_by = aggregation ? clause->aggregation : clause->navigable;
      report(Severity::Warning, said_by ? span(*said_by) : at,
             "`" + *r.kind + "` makes its " + side + " end " + says +
                 "; this line says otherwise there, and the line's own fact wins");
    }
  }

  /// A line's own style (a draw.io import's `style "…"`) that sets the arrowhead, or the fill that
  /// tells composite from shared, at an end saying its aggregation or navigability: the style
  /// wins, so the end's fact would not be drawn. A style that sets exactly what the line's ends
  /// draw (put_end_arrows) is fine; a synonym (`diamond` for `diamondThin`) or a kind's preset end
  /// is not compared, and is warned like any other.
  void check_style_over_ends(const Relationship& r, const EndClauses& source_clause,
                             const EndClauses& target_clause) {
    if (!r.style) return;
    Style ends_look;
    put_end_arrows(ends_look, r.source_end, r.target_end);
    for (const auto& [side, arrow, fill, clause] :
         {std::tuple{"source", "startArrow", "startFill", &source_clause},
          std::tuple{"target", "endArrow", "endFill", &target_clause}}) {
      const Node* said_by = clause->aggregation ? clause->aggregation : clause->navigable;
      if (!said_by) continue;
      // A fill matters only to a diamond.
      std::vector<std::string_view> keys;
      for (const auto& [key, checked] : {std::pair{arrow, true}, std::pair{fill, clause->aggregation != nullptr}}) {
        if (!checked) continue;
        const std::string* set = r.style->find(key);
        if (!set || set->empty()) continue;
        const std::string* drawn = ends_look.find(key);
        if (drawn && *drawn == *set) continue;
        keys.emplace_back(key);
      }
      if (keys.empty()) continue;
      const bool both = keys.size() == 2;
      report(Severity::Warning, span(*said_by),
             "This line's own style sets `" + std::string(keys[0]) + (both ? "` and `" + std::string(keys[1]) : "") +
                 "` at its " + side + " end, which hides what the end says; take " + (both ? "them" : "it") +
                 " out of the style to draw the end");
    }
  }

  /// Lowers a line. False, with nothing done, when an end names a line not lowered yet (declared
  /// later in the file): the caller comes back to it. `last` is that last time, when what it
  /// waits for is reported instead.
  bool relationship(const Node& node, const std::vector<std::string>& scope, bool last = false) {
    auto names = node.all(NodeType::QualifiedName);
    const Node* arrow_node = node.child(NodeType::Arrow);
    if (names.size() < 2 || !arrow_node) return true;
    std::vector<Endpoint> ends;
    for (const Node* end : {names[0], names[1]}) {
      if (library_spelled(*end) || dotted_library_names_.contains(end->from)) {
        // The old spelling (`uml.class`) is reported once, as such.
        if (!dotted_library_names_.contains(end->from)) report(Severity::Error, span(*end), not_an_element(*end));
        if (!ends.empty()) referenced(*names[0], ends[0]);
        return true;
      }
      auto path = *qualified(end);
      auto found = resolve(path, scope);
      if (!found && path.size() == 1 && names_a_line(path[0])) {
        // An element's name wins; else the end is the line of that name (`audit -> enrol`).
        if (!model().relationships.contains(path[0])) {
          if (!last) return false;
          report(Severity::Error, span(*end), line_not_lowered(path[0], node));
          if (!ends.empty()) referenced(*names[0], ends[0]);
          return true;
        }
        Endpoint line;
        line.relationship = path[0];
        found = std::move(line);
      }
      if (!found) {
        report(Severity::Error, span(*end), unknown_element(written(*end), true, true));
        // The end that resolved is still a reference, so a rename of it reaches this line.
        if (!ends.empty()) referenced(*names[0], ends[0]);
        return true;
      }
      ends.push_back(*found);
    }
    referenced(*names[0], ends[0]);
    referenced(*names[1], ends[1]);
    std::string_view arrow = text(*arrow_node->first_child());
    const Node* label_node = node.child(NodeType::Label);
    Relationship r;
    if (arrow == "-->") {
      // Kept, as the asynchronous flow it most likely means, so what names it still finds it.
      report(Severity::Error, span(*arrow_node),
             "--> is a sequence's reply; write ->> for an asynchronous flow or -> for a plain arrow");
      r.kind = std::string(kAsyncKind);
    } else if (arrow == "->>") {
      r.kind = std::string(kAsyncKind);
    } else if (const Node* kind = arrow_node->child(NodeType::QualifiedName)) {
      r.kind = written(*kind);
      check_relationship_kind(*r.kind, span(*kind), false);
    }
    r.bidirectional = arrow == "<->" || arrow == "<-[";
    r.source = ends[0];
    r.target = ends[1];
    NodeTypeSet seen;
    members_as_facts(node, nullptr, [&]() -> const KnownFacts& { return line_known(r); });
    const Node* look = nullptr;  // `style "…"`
    const Node* style_node = nullptr;
    bool source_end_seen = false;
    bool target_end_seen = false;
    std::vector<const Node*> line_in;  // its `in` clauses: the last that names a group counts
    EndClauses source_clause;  // which `source …` and `target …` said what, for messages
    EndClauses target_clause;
    for (const auto& c : node.children) {
      const Node* value = c.last_child();
      if (c.type == NodeType::On && value == c.first_child()) {
        report(Severity::Error, span(c), "\"on\" belongs to an element, not to a line");
        continue;
      }
      if (c.type == NodeType::In && value == c.first_child()) {
        report(Severity::Error, span(c), "`in` names the groups this line belongs to, on the same line: in byMedium");
        continue;
      }
      if (c.type == NodeType::End && value == c.first_child() && value->type == NodeType::Keyword) {
        report_after_in(node, c, Severity::Warning,
                        "`" + std::string(text(c)) + "` says nothing about the end: give it a role (`" +
                            std::string(text(c)) + " \"owner\"`) or a fact, such as multiplicity \"1\", or remove it");
        continue;
      }
      // A clause without its value says nothing, except a stray fact or the old multiplicity,
      // which get their messages below.
      if (!value || (value == c.first_child() && c.type != NodeType::End && c.type != NodeType::Multiplicity))
        continue;
      switch (c.type) {
        case NodeType::Classifier:
          r.classifiers.push_back(unquote(text(*value)));
          if (r.kind) check_line_classifier(*r.kind, r.classifiers.back(), span(c));
          break;
        case NodeType::Prop: prop(c, r.properties, node, true); break;
        case NodeType::Tag: r.tags.push_back(unquote(text(*value))); break;
        case NodeType::StyleProp:
          check_repeated(c, seen);
          style_node = value;
          look = &c;
          break;
        case NodeType::Shape:
        case NodeType::Description:
          report(Severity::Warning, span(c),
                 "\"" + std::string(text(*c.first_child())) + "\" is ignored on relationships");
          break;
        case NodeType::Multiplicity: {
          // The old spelling of both ends at once: still read, so the drawing stays, with an error
          // that shows the ends to write.
          auto written = c.all(NodeType::String);
          if (written.size() < 2) {
            // One value is either end's: the reader says which.
            const std::string said = written.empty() ? "…" : unquote(text(*written[0]));
            report(Severity::Error, span(c),
                   "Each end says its own multiplicity: write `source multiplicity " + quote(said) +
                       "` or `target multiplicity " + quote(said) + "`");
            break;
          }
          auto end_text = [&](const Node* n) -> std::optional<std::string> {
            std::string t = unquote(text(*n));
            if (t.empty()) return std::nullopt;
            return t;
          };
          auto source = end_text(written[0]);
          auto target = end_text(written[1]);
          if (source) r.source_end.multiplicity = source;
          if (target) r.target_end.multiplicity = target;
          if (!source && !target)
            report(Severity::Error, span(c),
                   "Each end says its own multiplicity now, and this clause says none: remove it");
          else
            report(Severity::Error, span(c),
                   "Each end says its own multiplicity now: write " + ends_spelling(source, target));
          break;
        }
        case NodeType::In: line_in.push_back(&c); break;
        case NodeType::End: {
          if (c.first_child()->type != NodeType::Keyword) {
            // A fact without its end: still read, at neither end.
            const std::string fact(text(*c.first_child()));
            report_after_in(node, c, Severity::Error,
                            "`" + fact + "` says what a line says about one of its ends, on that end's line: write `source … " +
                                fact + "` or `target … " + fact + "`");
            break;
          }
          const bool source = text(*c.first_child()) == "source";
          if (std::exchange(source ? source_end_seen : target_end_seen, true))
            report(Severity::Warning, span(c),
                   "`" + std::string(text(*c.first_child())) +
                       "` is already said here; write each end once, with all its facts");
          RelationshipEnd& end = source ? r.source_end : r.target_end;
          const auto aggregation_before = end.aggregation;
          const auto navigable_before = end.navigable;
          relationship_end(c, end, line_known(r).specs);
          EndClauses& said = source ? source_clause : target_clause;
          if (end.aggregation != aggregation_before) said.aggregation = &c;
          if (end.navigable != navigable_before) said.navigable = &c;
          break;
        }
        case NodeType::Member:
          report(Severity::Error, span(c),
                 "A line has no compartments: \"" + std::string(text(*c.first_child())) +
                     "\" adds a line to an element's compartment");
          break;
        case NodeType::On:
          report(Severity::Error, span(c),
                 "\"" + std::string(text(*c.first_child())) + "\" belongs to an element, not to a line");
          break;
        case NodeType::Fact: fact_clause(c, r.facts); break;
        default: break;
      }
    }
    // Every `in` is checked, in the order written; the last that names a group counts.
    std::optional<std::size_t> counted_in;
    for (std::size_t i = 0; i < line_in.size(); ++i)
      if (auto groups = groups_in(*line_in[i], scope, {}, line_known(r).specs, "the line"); !groups.empty()) {
        counted_in = i;
        r.member_of = std::move(groups);
      }
    if (!line_in.empty()) report_repeats(line_in, counted_in.value_or(line_in.size() - 1), "in");
    check_against_preset(r, source_clause, target_clause, span(node));
    const auto clauses_of_facts = fact_or_prop(node);
    // `name = a -> b` names the relationship; otherwise the id comes from its endpoints.
    const Node* id_node = node.child(NodeType::Name);
    // An element's id names the element: the line takes the id from its ends instead, so no model
    // holds a line and an element of one id.
    const bool clash = id_node && model().elements.contains(text(*id_node));
    if (clash)
      report(Severity::Error, span(*id_node),
             "\"" + std::string(text(*id_node)) + "\" is an element's id, so it cannot name a line: name the line otherwise");
    const bool named = id_node && !clash;
    if (named) {
      r.id = std::string(text(*id_node));
    } else {
      int index = 1;
      while (model().relationships.contains(relationship_id(r.source, r.target, index))) ++index;
      r.id = relationship_id(r.source, r.target, index);
    }
    if (look && !keeps_inline_look(r.properties)) {
      if (named) {
        looks_on_declaration(*look, r.id, std::nullopt, style_node);
      } else if (!clash) {
        report(Severity::Error, span(*look),
               "A look goes in a style rule, not on the line: name the line (`name = a -> b`) and write "
               "`style name { … }`");
      }
    } else if (style_node) {
      r.style = inline_style(*style_node);
      check_style_over_ends(r, source_clause, target_clause);
    }
    if (label_node) r.label = unquote(text(*label_node));
    std::string id = r.id;
    if (apply(op::AddRelationship{std::move(r)}, id_node ? span(*id_node) : span(node))) {
      RelationshipSource src;
      src.decl = span(node);
      src.target = span(*names[1]);
      src.source = span(*names[0]);
      src.arrow = span(*arrow_node);
      src.scope = scope;
      if (label_node) src.label = span(*label_node);
      if (id_node) src.id = span(*id_node);  // where a rename writes, with an element's name too
      src.clauses = clauses(node);
      result_.source_map.relationships[id] = std::move(src);
      if (clauses_of_facts && (*clauses_of_facts == NodeType::Fact || props_may_be_facts_))
        pending_facts_.push_back({id, true, *clauses_of_facts == NodeType::Fact, &node, scope});
    }
    return true;
  }

  // ── Facts ──

  /// What lowering knows of an item's facts: those its kind declares, and whether its kind comes
  /// down to a library lowering does not know, which may declare any (the host checks those).
  struct KnownFacts {
    std::vector<FactSpec> specs;
    bool unknown = false;
  };

  /// `alternate "AK1"` reads as a compartment's line to the parser, which knows no kinds. It is a
  /// fact clause instead, made a Fact node in place so the source map, the patcher and the checks
  /// see a fact, where the item's kind declares a fact of that name (a kind that also declares
  /// such a compartment is warned about), or has no compartment of that name and declares facts
  /// (the fact check then lists them) or comes down to a library lowering does not know (the host
  /// checks it). On a line, which has no compartments, it is a fact unless the line's facts are
  /// known, none is that name, and the name is a compartment's (compartment_word): that is the
  /// compartment's line written on a line, which says so.
  /// `known` gives the item's facts, asked for only when such a clause is written.
  template <class Known>
  void members_as_facts(const Node& decl, const std::string* kind, Known&& known) {
    const KnownFacts* facts = nullptr;
    const KindCompartments* compartments = nullptr;
    for (const auto& c : decl.children) {
      if (c.type != NodeType::Member || c.children.size() != 2 || c.children[1].type != NodeType::String) continue;
      const Node& word = c.children[0];
      const std::string_view w = text(word);
      if (!facts) facts = &known();
      const bool declared = find_fact_spec(facts->specs, w) != nullptr;
      bool fact = false;
      if (!kind) {
        // A line has no compartments: only a compartment's word that is no fact of the line is
        // kept as the compartment's line, which says where it belongs.
        fact = declared || facts->unknown || !compartment_word(w);
      } else {
        if (!compartments) compartments = &kind_compartments_of(*kind);
        // A kind of a library lowering does not know (a binding parsing without its host's
        // libraries) keeps the compartment's line: nothing says the kind declares that fact.
        fact = declared || (!compartments->has(w) && !facts->unknown && !facts->specs.empty());
      }
      if (!fact) continue;
      // The tree is this lowering's own (result_.tree): only the clause's node changes.
      Node& clause = const_cast<Node&>(c);
      Node name{NodeType::Name, word.from, word.to, {}};
      name.children.push_back(Node{NodeType::Identifier, word.from, word.to, {}});
      clause.type = NodeType::Fact;
      clause.children[0] = std::move(name);
    }
  }

  /// Whether `word` names a compartment of some kind lowering knows: a document's own kind's, or a
  /// kind's of a library it knows (known_manifest), or a reserved word that no fact may take
  /// (`attribute`, `method`). Gathered once.
  [[nodiscard]] bool compartment_word(std::string_view word) {
    if (is_clause_keyword(word)) return true;
    if (!compartment_words_) {
      compartment_words_.emplace();
      for (const auto& k : model().kinds) compartment_words_->insert(k.compartments.begin(), k.compartments.end());
      if (const auto& uses = result_.model.libraries)
        for (const auto& use : *uses)
          if (const Json* manifest = known_manifest(use.alias))
            if (const Json* kinds = manifest->get("kinds"); kinds && kinds->is_object())
              for (const auto& [_, k] : kinds->as_object())
                if (const Json* list = k.is_object() ? k.get("compartments") : nullptr; list && list->is_array())
                  for (const Json& entry : list->as_array())
                    if (const std::string* name = library::compartment_entry_name(entry))
                      compartment_words_->insert(*name);
    }
    return compartment_words_->contains(word);
  }

  /// A kind from a library lowering does not know may declare any name: its facts are the host's.
  /// An alias no `use` names is not such a library: nothing declares its kinds (lowering warns).
  [[nodiscard]] bool unknown_library(std::span<const std::string> lineage) const {
    for (const auto& kind : lineage)
      if (auto dot = kind.find(':'); dot != std::string::npos) {
        const std::string_view alias = std::string_view(kind).substr(0, dot);
        const auto& uses = result_.model.libraries;
        const bool used = (options_.libraries && options_.libraries(alias)) ||
                          (uses && std::ranges::any_of(*uses, [&](const LibraryUse& u) { return u.alias == alias; }));
        return used && !known_manifest(alias);
      }
    return false;
  }

  /// What lowering knows of the facts of an element of `kind` (as written), remembered per kind:
  /// a document has many items of a few kinds.
  const KnownFacts& element_known(const std::string& kind) {
    auto it = element_facts_.find(kind);
    if (it == element_facts_.end()) {
      const KindBaseResolver bases = fact_kind_bases();
      KnownFacts k{library::element_fact_specs(model().kinds, kind, fact_library_lookup(), bases),
                   unknown_library(kind_lineage(model().kinds, kind, bases))};
      it = element_facts_.emplace(kind, std::move(k)).first;
    }
    return it->second;
  }

  /// The same for a line: by its kind, or for a plain line by its source's kind.
  const KnownFacts& line_known(const Relationship& r) {
    if (r.kind) {
      auto it = line_kind_facts_.find(*r.kind);
      if (it == line_kind_facts_.end()) {
        KnownFacts k{library::relationship_fact_specs(model(), r, fact_library_lookup(), fact_kind_bases()),
                     unknown_library(std::vector<std::string>{relationship_kind_root(model().kinds, *r.kind)})};
        it = line_kind_facts_.emplace(*r.kind, std::move(k)).first;
      }
      return it->second;
    }
    const Element* of = model().elements.find(r.source.element);
    const std::string_view source_kind = of ? std::string_view(of->written_kind()) : std::string_view();
    auto it = source_kind_facts_.find(source_kind);
    if (it == source_kind_facts_.end()) {
      KnownFacts k;
      if (of) {
        const auto lineage = kind_lineage(model().kinds, source_kind, fact_kind_bases());
        k = {library::plain_line_fact_specs(lineage, fact_library_lookup()), unknown_library(lineage)};
      }
      it = source_kind_facts_.emplace(source_kind, std::move(k)).first;
    }
    return it->second;
  }

  /// The manifests lowering checks facts against (known_manifest).
  [[nodiscard]] library::LibraryLookup fact_library_lookup() const {
    return [this](std::string_view alias) { return known_manifest(alias); };
  }

  /// What the library kinds are built on: the options' for libraries on disk, else the built-in
  /// libraries'.
  [[nodiscard]] KindBaseResolver fact_kind_bases() const {
    return [this, builtin = library::builtin_kind_bases(result_.model.libraries)](
               const std::string& ref) -> std::optional<std::string> {
      if (options_.kind_bases)
        if (auto base = options_.kind_bases(ref)) return base;
      return builtin ? builtin(ref) : std::nullopt;
    };
  }

  /// A fact clause's value, added to the fact of its name (a fact written again takes one more
  /// value: `participant a participant b`). Element references are resolved later (resolve_facts),
  /// once the library says which facts name elements.
  void fact_clause(const Node& c, Facts& facts) {
    const Node* name = c.child(NodeType::Name);
    const Node* value = c.last_child();
    if (!name || !value || value == name) return;
    const bool quoted = value->type == NodeType::String;
    std::string v = quoted ? unquote(text(*value)) : std::string(text(*value));
    std::string n(text(*name));
    if (Fact* f = find_fact(facts, n)) {
      f->values.push_back(std::move(v));
      return;
    }
    facts.push_back({std::move(n), {std::move(v)}, quoted ? FactValueKind::Text : FactValueKind::Word});
  }

  /// An element or a relationship with fact clauses, whose facts resolve_facts finishes.
  struct PendingFacts {
    std::string id;
    bool relationship = false;
    bool has_fact_clause = false;  // true: a fact clause; false: only `prop` clauses
    const Node* node;
    std::vector<std::string> scope;
  };

  /// Sets back the quoting of a fact whose counted value (problem.counted) was written quoted
  /// otherwise than its kind takes, so that it reads as written.
  void keep_written_quoting(const library::FactProblem& problem) {
    auto flip = [&](const Facts& facts) -> std::optional<Facts> {
      if (problem.fact >= facts.size() ||
          !misquoted_.contains({problem.relationship, problem.owner, facts[problem.fact].name, *problem.counted}))
        return std::nullopt;
      Facts flipped = facts;
      FactValueKind& kind = flipped[problem.fact].value_kind;
      kind = kind == FactValueKind::Text ? FactValueKind::Word : FactValueKind::Text;
      return flipped;
    };
    if (problem.relationship) {
      const Relationship* r = model().relationships.find(problem.owner);
      if (auto facts = r ? flip(r->facts) : std::nullopt) {
        Relationship updated = *r;
        updated.facts = std::move(*facts);
        model().relationships.set(problem.owner, std::move(updated));
      }
    } else {
      const Element* e = model().elements.find(problem.owner);
      if (auto facts = e ? flip(e->facts) : std::nullopt) {
        Element updated = *e;
        updated.facts = std::move(*facts);
        model().elements.set(problem.owner, std::move(updated));
      }
    }
  }

  /// A fact of one word or one text written both in quotes and without (`trigger "timer" trigger
  /// message`): each value is checked as written, not as its first clause is. The clauses quoted
  /// otherwise than the kind takes are reported here and go in `misquoted_`, which fact_problems
  /// counts as values the kind does not take; the fact itself becomes of the kind it takes, in
  /// `facts` (copied from the item's). True when it changed `facts`.
  bool misquoted_values(const PendingFacts& p, std::span<const FactSpec> specs, std::optional<Facts>& facts) {
    std::map<std::string_view, std::vector<const Node*>, std::less<>> clauses;  // the valued clauses of each name
    for (const auto& c : p.node->children) {
      if (c.type != NodeType::Fact) continue;
      const Node* name = c.child(NodeType::Name);
      if (name && c.last_child() != name) clauses[text(*name)].push_back(&c);
    }
    bool changed = false;
    for (const auto& [n, written] : clauses) {
      const FactSpec* spec = find_fact_spec(specs, n);
      if (!spec || written.size() < 2 || spec->type == FactType::Elements) continue;
      auto quoted = [](const Node* c) { return c->last_child()->type == NodeType::String; };
      if (std::ranges::all_of(written, [&](const Node* c) { return quoted(c) == quoted(written.front()); })) continue;
      const bool text_fact = spec->type == FactType::Text;
      for (std::size_t i = 0; i < written.size(); ++i) {
        if (quoted(written[i]) == text_fact) continue;
        report(Severity::Warning, span(*written[i]), misquoted_message(*spec, unquote(text(*written[i]->last_child()))));
        misquoted_.insert({p.relationship, p.id, std::string(n), i});
      }
      if (!facts) {
        const Element* e = p.relationship ? nullptr : model().elements.find(p.id);
        const Relationship* r = p.relationship ? model().relationships.find(p.id) : nullptr;
        facts = r ? r->facts : e->facts;
      }
      if (Fact* f = find_fact(*facts, n)) {
        f->value_kind = text_fact ? FactValueKind::Text : FactValueKind::Word;
        changed = true;
      }
    }
    return changed;
  }

  /// What a fact's value quoted otherwise than its kind takes gets: as the library says it of a
  /// value written alone (library::fact_problems), but showing the spelling to write when the
  /// value is one the kind takes.
  static std::string misquoted_message(const FactSpec& spec, const std::string& value) {
    const std::string name = "\"" + spec.name + "\"";
    switch (spec.type) {
      case FactType::Text: return name + " is a text in quotes: " + spec.name + " \"" + value + "\"";
      case FactType::Element:
      case FactType::Elements: return name + " names an element, not a text: " + spec.name + " " + value;
      case FactType::Values:
      case FactType::Bool: break;
    }
    const auto words = library::fact_words(spec);
    if (std::ranges::find(words, value) != words.end())
      return name + " is a word, not a text: " + spec.name + " " + value;
    return name + " is " + library::quote_list(words) + ", not \"" + value + "\"";
  }

  /// The manifest of the library the document uses as `alias`: one the options give, or a
  /// built-in one; nullptr for another library on disk, which is the host's to check.
  [[nodiscard]] const Json* known_manifest(std::string_view alias) const {
    if (options_.libraries)
      if (const Json* given = options_.libraries(alias)) return given;
    if (!result_.model.libraries) return nullptr;
    for (const auto& use : *result_.model.libraries)
      if (use.alias == alias) return library::builtin_bundle(use.name);
    return nullptr;
  }

  /// Resolves the facts that name elements, by the facts a known library's kind declares
  /// (known_manifest), and reports the facts and values the kinds do not declare (fact_problems).
  /// Facts of another library on disk stay as written: the host checks them.
  void resolve_facts() {
    if (pending_facts_.empty()) return;
    const library::LibraryLookup lookup = fact_library_lookup();
    const KindBaseResolver bases = fact_kind_bases();
    for (const auto& p : pending_facts_) {
      const Element* e = p.relationship ? nullptr : model().elements.find(p.id);
      const Relationship* r = p.relationship ? model().relationships.find(p.id) : nullptr;
      if (!e && !r) continue;
      const KnownFacts* known = e ? &element_known(e->written_kind()) : &line_known(*r);
      const auto& [specs, unknown] = *known;
      if (!p.has_fact_clause && specs.empty()) continue;  // only `prop` clauses, and no fact to mistake them for
      std::optional<Facts> facts;  // a copy once a value resolves
      bool changed = false;
      if (misquoted_values(p, specs, facts)) changed = true;
      std::map<std::string, std::size_t, std::less<>> seen;  // clauses of each name so far
      for (const auto& c : p.node->children) {
        if (c.type == NodeType::Prop) {
          prop_as_fact(c, specs);
          continue;
        }
        if (c.type != NodeType::Fact) continue;
        const Node* name = c.child(NodeType::Name);
        if (!name) continue;
        const Node* value = c.last_child();
        const std::string_view n = text(*name);
        const FactSpec* spec = find_fact_spec(specs, n);
        if (value == name) {  // `loop` with its value missing
          if (library::is_style_key(n))
            report(Severity::Error, span(c), *not_a_fact(n, "value", p));
          else if (!spec && !unknown)  // a kind whose facts are known has no such fact
            report(Severity::Error, span(c), no_clause_message(n, p));
          else
            report(Severity::Error, span(c), missing_value_message(n, spec));
          continue;
        }
        const std::size_t index = seen[std::string(n)]++;
        // A look is never a fact (style keys are reserved); a misspelt clause only where the
        // kind's facts are known.
        if (library::is_style_key(n) || (!spec && !unknown))
          if (auto message = not_a_fact(n, text(*value), p)) {
            report(Severity::Error, span(c), *message);
            not_facts_.insert({p.relationship, p.id + '\n' + std::string(n)});
            continue;
          }
        if (!spec || (spec->type != FactType::Element && spec->type != FactType::Elements)) continue;
        if (value->type != NodeType::QualifiedName) continue;  // a text: fact_problems reports it
        if (!facts) facts = r ? r->facts : e->facts;
        Fact* f = find_fact(*facts, n);
        if (!f || f->value_kind == FactValueKind::Text || index >= f->values.size()) continue;
        auto path = qualified(value);
        auto found = path && !library_spelled(*value) ? resolve(*path, p.scope) : std::nullopt;
        if (!found) continue;  // stays a word, which fact_problems reports
        referenced(*value, *found);
        f->values[index] = found->element;
        f->value_kind = FactValueKind::Element;
        changed = true;
      }
      if (!changed) continue;
      if (r) {
        Relationship updated = *r;
        updated.facts = std::move(*facts);
        model().relationships.set(p.id, std::move(updated));
      } else {
        Element updated = *e;
        updated.facts = std::move(*facts);
        model().elements.set(p.id, std::move(updated));
      }
    }
    library::MisquotedValue misquoted;
    if (!misquoted_.empty())
      misquoted = [this](std::string_view owner, bool relationship, std::string_view fact, std::size_t value) {
        return misquoted_.contains({relationship, std::string(owner), std::string(fact), value});
      };
    const auto problems = library::fact_problems(model(), lookup, bases, {}, misquoted);
    for (const auto& problem : problems) {
      const Element* e = problem.relationship ? nullptr : model().elements.find(problem.owner);
      const Relationship* r = problem.relationship ? model().relationships.find(problem.owner) : nullptr;
      const Facts* facts = e ? &e->facts : r ? &r->facts : nullptr;
      if (facts && problem.fact < facts->size() &&
          not_facts_.contains({problem.relationship, problem.owner + '\n' + (*facts)[problem.fact].name}))
        continue;  // reported as what it more likely is
      if (auto at = fact_clause_span(result_, problem.owner, problem.relationship, problem.fact, problem.value)) {
        auto [severity, message] = fact_problem_message(src_, result_.model, *at, problem, &kinds_in_use());
        // An unknown text fact on a kind with compartments may be a compartment's line misspelt.
        if (e && !problem.value && problem.fact < e->facts.size() &&
            e->facts[problem.fact].value_kind == FactValueKind::Text)
          if (const KindCompartments& k = kind_compartments_of(e->kind); k.names && !k.names->empty()) {
            const std::string& name = e->facts[problem.fact].name;
            message += "; its compartments are ";
            for (std::size_t i = 0; i < k.names->size(); ++i)
              message += (i == 0 ? "" : i + 1 == k.names->size() ? " or " : ", ") + (*k.names)[i];
            // As the facts' hint, when there is more than the one compartment just named to pick.
            if (k.names->size() > 1)
              if (auto near = closest(name, *k.names)) message += "; did you mean " + *near + "?";
          }
        report(severity, *at, std::move(message));
      }
    }
    // Reported where each value is written: now each fact keeps the value that counts.
    library::keep_counted_values(model(), problems);
    // With no value the kind takes, the last one counts as it was written: a misquoted one keeps
    // its quoting, as it would alone.
    if (!misquoted_.empty())
      for (const auto& problem : problems)
        if (problem.counted && problem.value == 1) keep_written_quoting(problem);  // once a fact
  }

  /// What a clause its kind does not declare as a fact more likely is: a look (`fill "#f00"`),
  /// which goes in a style rule, or a misspelt clause (`tech "Go"`). Nullopt for an unknown fact.
  std::optional<std::string> not_a_fact(std::string_view name, std::string_view value, const PendingFacts& p) const {
    if (library::is_style_key(name))
      return library::look_message(p.id, p.relationship, std::string(name) + " " + std::string(value));
    if (auto clause = clause_meant(name, !value.empty() && value.front() == '"'))
      return "Unknown clause \"" + std::string(name) + "\"; did you mean " + *clause + "?";
    return std::nullopt;
  }

  /// What a word that ends its line after the head, where its kind has no such fact, should say:
  /// a label is a text in quotes, unless the item has one.
  std::string no_clause_message(std::string_view name, const PendingFacts& p) const {
    const std::string n(name);
    std::string out = "\"" + n + "\" is no clause of this " + (p.relationship ? "line" : "declaration") + ": ";
    if (!p.node->child(NodeType::Label)) out += "a label is a text in quotes (\"" + n + "\"), and ";
    return out + "a clause has a value on its line";
  }

  /// What a fact clause cut short (`loop` at the end of its line) should say.
  static std::string missing_value_message(std::string_view name, const FactSpec* spec) {
    const std::string n(name);
    if (!spec) return "\"" + n + "\" needs a value on its line: " + n + " value";
    switch (spec->type) {
      case FactType::Text: return "\"" + n + "\" needs a text in quotes: " + n + " \"…\"";
      case FactType::Element:
      case FactType::Elements: return "\"" + n + "\" needs an element: " + n + " name";
      case FactType::Values:
      case FactType::Bool: break;
    }
    std::string words;
    const auto list = library::fact_words(*spec);
    for (std::size_t i = 0; i < list.size(); ++i) words += (i == 0 ? "" : i + 1 == list.size() ? " or " : ", ") + list[i];
    return "\"" + n + "\" needs a value: " + words;
  }

  /// `prop "trigger" "timer"` where the kind declares `trigger`: a second spelling of the fact.
  void prop_as_fact(const Node& c, std::span<const FactSpec> specs) {
    if (specs.empty()) return;  // no fact to be mistaken for
    auto strings = c.all(NodeType::String);
    if (strings.size() < 2) return;
    const std::string key = unquote(text(*strings[0]));
    const FactSpec* spec = find_fact_spec(specs, key);
    if (!spec) return;
    const std::string value = unquote(text(*strings[1]));
    const bool word = spec->type != FactType::Text && is_word_name(value);
    report(Severity::Warning, span(c),
           "\"" + key + "\" is a fact of its kind: write it as a clause, " + key + " " + (word ? value : quote(value)));
  }

  /// Whether a declaration has a fact clause (Fact) or only `prop` clauses (Prop), which
  /// resolve_facts looks at, or neither.
  static std::optional<NodeType> fact_or_prop(const Node& decl) {
    std::optional<NodeType> out;
    for (const auto& c : decl.children) {
      if (c.type == NodeType::Fact) return c.type;
      if (c.type == NodeType::Prop) out = c.type;
    }
    return out;
  }

  /// Whether a library lowering knows declares any fact: else no `prop` can be one, and items
  /// with only `prop` clauses (every BPMN import's) are not looked at. Only the libraries the
  /// document uses are looked at: a kind inheriting facts from a dependency's kind misses the
  /// `prop` hint, which is only a hint.
  [[nodiscard]] bool known_libraries_declare_facts() const {
    if (!result_.model.libraries) return false;
    auto declares = [](const Json* entries) {
      if (!entries || !entries->is_object()) return false;
      return std::ranges::any_of(entries->as_object(), [](const auto& entry) {
        return entry.second.is_object() && entry.second.get("facts") != nullptr;
      });
    };
    auto manifest_declares = [&](const Json& m) {
      if (!m.is_object()) return false;
      const Json* plain = m.get("plainRelationship");
      return declares(m.get("kinds")) || declares(m.get("shapes")) || declares(m.get("relationships")) ||
             (plain && plain->is_object() && plain->get("facts"));
    };
    return std::ranges::any_of(*result_.model.libraries, [&](const LibraryUse& use) {
      const Json* m = known_manifest(use.alias);
      if (!m) return false;
      // A built-in bundle never changes: its answer is worked out once per process.
      if (m == library::builtin_bundle(use.name)) {
        static std::mutex mutex;
        static std::map<const Json*, bool> builtin;
        const std::scoped_lock lock(mutex);
        auto it = builtin.find(m);
        if (it == builtin.end()) it = builtin.emplace(m, manifest_declares(*m)).first;
        return it->second;
      }
      return manifest_declares(*m);
    });
  }

  /// Lowers the lines in the file's order; one that ends on a line declared after it waits for
  /// that line, and the model lists it where the file writes it.
  void lower_lines() {
    std::vector<std::size_t> waiting;
    for (std::size_t i = 0; i < pending_.size(); ++i)
      if (!relationship(*pending_[i].node, pending_[i].scope)) waiting.push_back(i);
    if (waiting.empty()) return;
    while (!waiting.empty()) {
      std::vector<std::size_t> later;
      for (std::size_t i : waiting)
        if (!relationship(*pending_[i].node, pending_[i].scope)) later.push_back(i);
      if (later.size() == waiting.size()) {
        // Lines that end on each other, or on a line left out: each says why.
        for (std::size_t i : later)
          if (const Node* name = pending_[i].node->child(NodeType::Name)) waiting_lines_.emplace(text(*name));
        for (std::size_t i : later) relationship(*pending_[i].node, pending_[i].scope, true);
        break;
      }
      waiting = std::move(later);
    }
    lines_in_source_order();
  }

  /// Why a line that names the line `name` at an end is left out: `name` ends on it in turn, or
  /// was left out itself (its own error says why).
  [[nodiscard]] std::string line_not_lowered(const std::string& name, const Node& node) const {
    const Node* own = node.child(NodeType::Name);
    const bool loop = own && text(*own) == name;
    if (loop || waiting_lines_.contains(name))
      return "A line cannot end on itself, or on a line that ends on it (\"" + name + "\")";
    return "\"" + name + "\" is a line with an error, so this line, which ends on it, is left out";
  }

  /// Puts the lines back in the order the file writes them, after lines declared before the line
  /// they end on were lowered after it.
  void lines_in_source_order() {
    const auto& sources = result_.source_map.relationships;
    std::vector<OrderedMap<Relationship>::Ptr> lines;
    for (const auto& r : model().relationships) lines.push_back(model().relationships.get(r.id));
    auto at = [&](const OrderedMap<Relationship>::Ptr& r) {
      auto it = sources.find(r->id);
      return it == sources.end() ? std::uint32_t{0} : it->second.decl.from;
    };
    std::stable_sort(lines.begin(), lines.end(), [&](const auto& a, const auto& b) { return at(a) < at(b); });
    OrderedMap<Relationship> ordered;
    for (auto& r : lines) {
      std::string id = r->id;
      ordered.set(std::move(id), std::move(r));
    }
    model().relationships = std::move(ordered);
  }

  // ── Views ──

  void view_block(const Node& node) {
    const Node* name_node = node.child(NodeType::Name);
    const Node* body = node.child(NodeType::ViewBody);
    if (!name_node || !body) return;
    std::string id(text(*name_node));
    std::optional<ElementId> scope_id;
    const Scenario* scenario = nullptr;
    if (const Node* scope_node = node.child(NodeType::QualifiedName)) {
      // `view … of login`: a scenario's view, else a view of an element's children.
      if (!model().scenarios.empty()) {
        if (auto path = qualified(scope_node); path && !library_spelled(*scope_node))
          scenario = model().scenarios.find(join(*path, "."));
      }
      if (scenario) {
        // Its path names the elements it is declared in, so renaming one rewrites it.
        referenced(*scope_node, Endpoint{scenario->id});
      } else {
        scope_id = resolve_element(*scope_node, {});
        if (!scope_id) return;
      }
    }
    std::vector<std::string> scope;
    if (scope_id) scope = split_dots(*scope_id);

    View view;
    view.id = id;
    view.scope = scope_id;
    if (scenario) view.scenario = scenario->id;
    view.include.clear();
    ViewSource src;
    bool saw_include = false;
    // Whether the `layout`, `theme` and `notation` that count are ones lowering knows: a later
    // unknown one does not replace a known one.
    bool layout_known = false;
    bool theme_known = false;
    bool notation_known = false;
    const Node* theme_clause = nullptr;  // the view's `theme` and `notation` that count
    const Node* notation_clause = nullptr;
    HintsSaid said_once;  // see check_repeated_hint
    const Node* autonumber = nullptr;

    for (const auto& item : body->children) {
      switch (item.type) {
        case NodeType::Include:
        case NodeType::Exclude: {
          bool include = item.type == NodeType::Include;
          if (include) saw_include = true;
          auto& into = include ? view.include : view.exclude;
          for (const auto& s : item.children) {
            std::optional<std::string> selector;
            if (s.type == NodeType::Wildcard) {
              selector = "*";
              if (text(s) == kNeighboursSelector) {
                if (include)
                  selector = std::string(kNeighboursSelector);
                else
                  report(Severity::Warning, span(s),
                         "`exclude **` is `exclude *`: the neighbours are only brought in by `include **`");
              }
            } else if (s.type == NodeType::QualifiedName) {
              selector = element_or_kind(s, scope);
            } else if (s.type == NodeType::ViewSelector) {
              selector = kind_selector(s, scope);
            }
            if (!selector) continue;
            into.push_back(*selector);
            src.selectors.push_back({include, *selector, span(s), span(item)});
          }
          break;
        }
        case NodeType::LayoutStmt: {
          if (item.child(NodeType::QualifiedName)) {
            if (auto h = container_layout(item, scope)) {
              check_repeated_hint(*h, item, said_once);
              view.hints.push_back(std::move(*h));
              src.hints.push_back(span(item));
            }
            break;
          }
          // Written twice, the last `layout` wins, unless its algorithm is unknown and the one
          // above is known: the last valid one wins, as for every clause that holds one value.
          LayoutOptions layout;
          bool known = true;
          if (const Node* algorithm = item.child(NodeType::Algorithm)) {
            layout.algorithm = std::string(text(*algorithm));
            known = is_layout_algorithm(layout.algorithm);
            if (!known) {
              std::string names;
              for (std::string_view a : kLayoutAlgorithms) names += (names.empty() ? "" : ", ") + std::string(a);
              report(Severity::Warning, span(*algorithm),
                     "Unknown layout \"" + layout.algorithm + "\"; using " +
                         (layout_known ? "the `layout` above" : std::string("layered")) + " (known: " + names + ")");
            }
          }
          if (src.layout)
            report(Severity::Warning, span(item),
                   known || !layout_known ? "The view's layout is already set; the last `layout` wins"
                                          : "The view's layout is already set above; remove one");
          const Node* direction = nullptr;
          const Node* spacing = nullptr;
          for (const auto& opt : item.children) {
            const Node** said = opt.type == NodeType::DirectionOption ? &direction
                                : opt.type == NodeType::SpacingOption ? &spacing
                                                                      : nullptr;
            if (!said) continue;
            if (*said)
              report(Severity::Warning, span(opt),
                     "`" + std::string(text(*opt.first_child())) + "` is already set here; the last one wins");
            *said = &opt;
          }
          if (direction)
            if (const Node* dir = direction->child(NodeType::Direction))
              layout.direction = direction_named(text(*dir)).value_or(Direction::Down);
          if (spacing)
            if (const Node* n = spacing->child(NodeType::Number)) layout.spacing = to_number(text(*n));
          if (known || !layout_known) {
            view.layout = std::move(layout);
            src.layout = span(item);
            layout_known = known;
          }
          break;
        }
        case NodeType::ThemeDecl: {
          bool known = false;
          if (auto name = theme_name(item, known)) {
            const bool wins = known || !theme_known;
            if (src.theme)
              report(Severity::Warning, span(item),
                     wins ? "The view's theme is already set; the last `theme` wins"
                          : "The view's theme is already set above; remove one");
            if (wins && theme_clause) report_not_in_library(*theme_clause, "theme", "themes");  // replaced
            if (!wins) {
              report_not_in_library(item, "theme", "themes");
              break;
            }
            theme_clause = &item;
            view.theme = std::move(name);
            src.theme = span(item);
            theme_known = known;
          }
          break;
        }
        case NodeType::NotationDecl: {
          bool known = false;
          if (auto name = notation_name(item, known)) {
            const bool wins = known || !notation_known;
            if (src.notation)
              report(Severity::Warning, span(item),
                     wins ? "The view's notation is already set; the last `notation` wins"
                          : "The view's notation is already set above; remove one");
            if (wins && notation_clause) report_not_in_library(*notation_clause, "notation", "notations");  // replaced
            if (!wins) {
              report_not_in_library(item, "notation", "notations");
              break;
            }
            notation_clause = &item;
            view.notation = std::move(name);
            src.notation = span(item);
            notation_known = known;
          }
          break;
        }
        case NodeType::Autonumber:
          if (autonumber) report(Severity::Warning, span(item), "`autonumber` is already set here; remove one");
          autonumber = &item;
          break;
        case NodeType::ViewNote:
        case NodeType::ViewText:
        case NodeType::ViewBox:
        case NodeType::ViewLegend: {
          if (auto d = decoration(item, scope)) {
            if (d->name) {
              bool taken = false;
              for (const auto& other : view.decorations) taken = taken || other.name == d->name;
              if (taken) {
                report(Severity::Error, span(*item.child(NodeType::Name)),
                       "Duplicate decoration \"" + *d->name + "\" in view \"" + id + "\"");
                break;
              }
            }
            view.decorations.push_back(std::move(*d));
            src.decorations.push_back(span(item));
            if (const Node* look = item.child(NodeType::StyleBody)) src.decoration_looks.push_back(span(*look));
          }
          break;
        }
        case NodeType::Connector: {
          const Node* label = item.child(NodeType::String);
          if (!label) break;
          std::string text_label = unquote(text(*label));
          std::optional<RouteSource> line_ref;
          auto rel = route_target(item, scope, line_ref, "connector " + quote(text_label));
          if (!rel) break;
          if (text_label.empty())
            report(Severity::Warning, span(*label),
                   "A line's connectors are matched by their label; write one, such as \"A\"");
          for (const auto& h : view.hints)
            if (const auto* other = std::get_if<ConnectorHint>(&h); other && other->relationship == *rel) {
              report(Severity::Warning, span(item), "This line already has a connector in the view; the last one wins");
              break;
            }
          if (line_ref) src.routes.emplace(view.hints.size(), *line_ref);
          connector_labels_[view.hints.size()] = span(*label);
          view.hints.emplace_back(ConnectorHint{*rel, std::move(text_label)});
          src.hints.push_back(span(item));
          break;
        }
        case NodeType::Pin:
        case NodeType::Align:
        case NodeType::Order:
        case NodeType::Route:
        case NodeType::Resize:
        case NodeType::Rotate: {
          std::optional<RouteSource> route_ref;
          if (auto h = hint(item, scope, route_ref)) {
            check_repeated_hint(*h, item, said_once);
            if (route_ref) src.routes.emplace(view.hints.size(), *route_ref);
            view.hints.push_back(std::move(*h));
            src.hints.push_back(span(item));
          }
          break;
        }
        default: break;
      }
    }
    // A view without `include` draws everything in scope, a scenario's every participant.
    if (!saw_include && !scenario) view.include = {"*"};
    if (autonumber) {
      if (scenario)
        view.autonumber = true;
      else
        report(Severity::Warning, span(*autonumber), "`autonumber` numbers the messages of a scenario's view only");
    }
    std::optional<Span> on_boxes;  // where the view names the scenario it draws on the boxes
    if (scenario) {
      // A scenario's view with no `layout` is a sequence diagram; with a box layout it draws the
      // messages as numbered lines between the participants' boxes, always numbered.
      const Node* of = node.child(NodeType::QualifiedName);
      if (!src.layout) view.layout.algorithm = "sequence";
      if (view.layout.algorithm == "sequence") {
        check_sequence_lists(view, *scenario, src, *of);
      } else {
        if (autonumber)
          report(Severity::Warning, span(*autonumber),
                 "`autonumber` numbers a sequence's messages; a box layout always numbers them");
        on_boxes = span(*of);
      }
    }
    if (scope_id) check_scope_has_children(view, *node.child(NodeType::QualifiedName));
    check_idle_selectors(view, src);
    if (!on_boxes) check_routes_of_connectors(view, src);
    if (apply(op::AddView{std::move(view)}, span(*name_node))) {
      src.decl = span(node);
      src.name = span(*name_node);
      src.body = span(*body);
      if (on_boxes)
        check_scenario_on_boxes(id, src, *on_boxes);
      else
        check_connectors_drawn(id, src);
      check_container_layouts(id, src);
      result_.source_map.views[id] = std::move(src);
    }
    connector_labels_.clear();
  }

  /// A view's hints seen so far that hold one value for their element or line, by kind (the
  /// variant's index) and element or line id.
  using HintsSaid = std::set<std::pair<std::size_t, std::string>>;

  /// Warns at a view's `pin … at`, `size`, `rotate` or `layout of` for an element that one of the
  /// same keyword above already places, sizes, turns or flows: the last one wins, as for any clause that holds one
  /// value. A `size` and a `pin … at … size` for one element both size it, which is a warning
  /// too. A `route` for a line that one above already routes warns the same way. `said` holds the
  /// hints seen, by their kind and element or line.
  void check_repeated_hint(const LayoutHint& hint, const Node& item, HintsSaid& said) {
    if (const auto* route = std::get_if<RouteHint>(&hint)) {
      if (!said.emplace(hint.index(), route->relationship).second)
        report(Severity::Warning, span(item), "This line already has a route in the view; the last one wins");
      return;
    }
    const std::string* target = std::visit(
        [](const auto& h) -> const std::string* {
          using H = std::decay_t<decltype(h)>;
          if constexpr (std::is_same_v<H, PinAtHint> || std::is_same_v<H, SizeHint> || std::is_same_v<H, RotateHint> ||
                        std::is_same_v<H, DirectionHint>)
            return &h.element;
          else
            return nullptr;
        },
        hint);
    if (!target) return;
    const bool pin = std::holds_alternative<PinAtHint>(hint);
    const bool repeated = !said.emplace(hint.index(), *target).second;
    // Sized by the other spelling too: a key no hint's index can be. Which one is drawn depends on
    // the layout, not on the order: a fixed layout draws the pin's size, the others the `size`.
    constexpr std::size_t kSizedBySize = std::variant_size_v<LayoutHint>;
    constexpr std::size_t kSizedByPin = kSizedBySize + 1;
    const bool by_pin = pin && std::get<PinAtHint>(hint).width.has_value();
    const bool by_size = std::holds_alternative<SizeHint>(hint);
    bool both = false;  // the first of its spelling to size an element the other spelling sizes
    if (by_pin || by_size)
      both = said.emplace(by_pin ? kSizedByPin : kSizedBySize, *target).second &&
             said.contains({by_pin ? kSizedBySize : kSizedByPin, *target});
    // One message a clause, the more telling one.
    if (both)
      report(Severity::Warning, span(item),
             "The view already sizes \"" + *target + "\" with `" + (by_pin ? "size" : "pin … at … size") +
                 "`: a fixed layout draws the `pin … at … size`, the others the `size`; keep one");
    else if (repeated)
      report(Severity::Warning, span(item),
             "The view already has a `" + std::string(text(*item.first_child())) + (pin ? " … at" : "") + "` for \"" +
                 *target + "\"; the last one wins");
  }

  /// Warns about what a view that draws its scenario on the boxes does not draw: each message with
  /// an end the view does not draw, at all (`at` is the scenario's name after `of`), and each
  /// `connector` and `route`, since the view draws the messages, not the model's lines.
  void check_scenario_on_boxes(const std::string& view_id, const ViewSource& src, const Span& at) {
    const View* view = model().views.find(view_id);
    const Scenario* scenario = view && view->scenario ? model().scenarios.find(*view->scenario) : nullptr;
    if (!scenario) return;
    for (std::size_t i = 0; i < view->hints.size() && i < src.hints.size(); ++i) {
      const bool connector = std::holds_alternative<ConnectorHint>(view->hints[i]);
      if (connector || std::holds_alternative<RouteHint>(view->hints[i]))
        report(Severity::Warning, src.hints[i],
               std::string("A scenario drawn on the boxes draws its messages, not lines, so this ") +
                   (connector ? "connector" : "route") + " draws nothing");
    }
    if (!kind_bases_) kind_bases_ = library::builtin_kind_bases(result_.model.libraries);
    const ScenarioLines drawn = scenario_message_lines(model(), view_members(model(), *view, *kind_bases_), *scenario);
    for (const auto& u : drawn.undrawn)
      report(Severity::Warning, at,
             "Message " + u.number + (u.message->label ? " " + quote(*u.message->label) : std::string()) + " (from " +
                 u.message->from + " to " + u.message->to + ") has no line: the view draws neither \"" + u.end +
                 "\" nor anything round it");
  }

  /// Warns about a `route` for a line the view draws as connectors: the line has no route of its
  /// own to bend.
  void check_routes_of_connectors(const View& view, const ViewSource& src) {
    std::vector<const RelationshipId*> cut;
    for (const auto& h : view.hints)
      if (const auto* c = std::get_if<ConnectorHint>(&h)) {
        // A line that ends on a line is drawn whole (check_connectors_drawn), so its route counts.
        const Relationship* line = model().relationships.find(c->relationship);
        if (!line || line->source.relationship || line->target.relationship) continue;
        cut.push_back(&c->relationship);
      }
    if (cut.empty()) return;
    for (std::size_t i = 0; i < view.hints.size() && i < src.hints.size(); ++i)
      if (const auto* r = std::get_if<RouteHint>(&view.hints[i]);
          r && std::any_of(cut.begin(), cut.end(), [&](const RelationshipId* c) { return *c == r->relationship; }))
        report(Severity::Warning, src.hints[i], "The view draws this line as connectors, so its route is not used");
  }

  /// Warns about each `connector` the view cannot draw (a scenario's view draws no lines; another
  /// needs one end of the line in the view, and for a pair a line of its own between the ends),
  /// and about one label on lines that carry on at different elements.
  void check_connectors_drawn(const std::string& view_id, const ViewSource& src) {
    const View* view = model().views.find(view_id);
    if (!view) return;
    std::vector<std::size_t> cuts;
    for (std::size_t i = 0; i < view->hints.size() && i < src.hints.size(); ++i)
      if (std::holds_alternative<ConnectorHint>(view->hints[i])) cuts.push_back(i);
    if (cuts.empty()) return;
    if (view->layout.algorithm == "sequence") {
      for (std::size_t i : cuts)
        report(Severity::Warning, src.hints[i], "A sequence view draws steps, not lines, so this connector draws nothing");
      return;
    }
    if (!kind_bases_) kind_bases_ = library::builtin_kind_bases(result_.model.libraries);
    // Which elements the view draws decides most cases, as resolve_view does: an end is drawn at
    // its nearest drawn ancestor, and not at all where that is only an outline (`include **`).
    const ViewMembers members = view_members(model(), *view, *kind_bases_);
    auto visible_ancestor = [&](const ElementId& id) { return dd::drawn_at(model(), members, id); };
    // The connector that wins for each line (the last one), and where it is drawn.
    struct Cut {
      std::size_t hint;
      const ConnectorHint* connector;
      /// Where the line carries on: the element its target is drawn at, else (off-page) its own.
      ElementId to;
    };
    std::vector<Cut> drawn;
    std::optional<ResolvedView> resolved;  // only for a line between lifted ends: see below
    for (std::size_t k = 0; k < cuts.size(); ++k) {
      const std::size_t i = cuts[k];
      const auto& cut = std::get<ConnectorHint>(view->hints[i]);
      if (std::any_of(cuts.begin() + static_cast<std::ptrdiff_t>(k) + 1, cuts.end(), [&](std::size_t later) {
            return std::get<ConnectorHint>(view->hints[later]).relationship == cut.relationship;
          }))
        continue;  // reported as a second connector for the line already
      const Relationship* rel = model().relationships.find(cut.relationship);
      if (!rel) continue;
      if (rel->source.relationship || rel->target.relationship) {
        report(Severity::Warning, src.hints[i],
               "This line ends on another line, so it has no end of its own for a connector; the view "
               "draws it whole");
        continue;
      }
      auto source = visible_ancestor(rel->source.element);
      auto target = visible_ancestor(rel->target.element);
      const bool none = !source && !target;
      bool nothing_between = source && target && *source == *target;
      // A line between lifted ends is drawn only if no other line took that pair of ends first,
      // and not between an element and its ancestor: resolve_view decides, and only then is it
      // worth working out the whole view.
      if (source && target && !nothing_between && (*source != rel->source.element || *target != rel->target.element)) {
        if (!resolved)
          if (auto r = resolve_view(model(), view_id, *kind_bases_)) resolved = std::move(*r);
        nothing_between = resolved && std::none_of(resolved->connectors.begin(), resolved->connectors.end(),
                                                   [&](const ResolvedConnector& c) { return c.relationship.id == rel->id; });
      }
      if (none)
        report(Severity::Warning, src.hints[i],
               "View \"" + view_id + "\" draws neither end of this line, so this connector draws nothing");
      else if (nothing_between)
        report(Severity::Warning, src.hints[i], "View \"" + view_id +
                                                    "\" draws no line of its own between this line's ends, so this "
                                                    "connector draws nothing");
      else
        drawn.push_back({i, &cut, target ? std::move(*target) : rel->target.element});
    }
    // One label stands for one place to carry on at: the lines that share it end at one element,
    // as the view draws it, or, for an off-page connector, the element its line goes to.
    for (std::size_t k = 0; k < drawn.size(); ++k) {
      const Cut& c = drawn[k];
      if (c.connector->label.empty()) continue;
      for (std::size_t e = 0; e < k; ++e) {
        const Cut& before = drawn[e];
        if (before.connector->label != c.connector->label || before.to == c.to) continue;
        auto at = connector_labels_.find(c.hint);
        report(Severity::Warning, at != connector_labels_.end() ? at->second : src.hints[c.hint],
               "Connector " + quote(c.connector->label) + " already carries a line on to " + before.to +
                   "; give this line, to " + c.to + ", another label");
        break;
      }
    }
  }

  /// A name in `include` or `exclude`: an element when one resolves, else a kind (built in, a used
  /// library's, or one an element has), as in a style block.
  std::optional<std::string> element_or_kind(const Node& node, const std::vector<std::string>& scope) {
    auto path = qualified(&node);
    if (!path || path->empty()) return std::nullopt;
    if (auto found = library_spelled(node) ? std::nullopt : resolve(*path, scope); found) {
      referenced(node, *found);
      return found->element;
    }
    std::string kind = written(node);
    if (known_kind(kind)) return make_selector({kind, std::nullopt});
    if (library_spelled(node)) {
      // An element's id written with a colon.
      if (resolve(*path, scope)) return resolve_element(node, scope);  // reports it
      // A library's kind, as in a style block: its library is not used.
      report(Severity::Warning, span(node),
             "No library is used as \"" + kind.substr(0, kind.find(':')) + "\"; add `use` for it");
      return make_selector({kind, std::nullopt});
    }
    return resolve_element(node, scope);  // reports it
  }

  /// Whether a selector's kind can pick anything: built in, a used library's, or some element's.
  [[nodiscard]] bool known_kind(const std::string& kind) {
    const auto colon = kind.find(':');
    if (colon != std::string::npos ? used_alias(std::string_view(kind).substr(0, colon))
                                   : is_builtin_kind(kind) || find_kind(result_.model.kinds, kind))
      return true;
    return index().kinds.contains(kind);
  }

  /// `container tag "x"` or `tag "x"` in `include` or `exclude`. A kind nothing has is a warning,
  /// as in a style block, since the selector picks nothing.
  std::optional<std::string> kind_selector(const Node& node, const std::vector<std::string>& scope) {
    KindSelector selector;
    const Node* kind_node = node.child(NodeType::QualifiedName);
    if (auto path = qualified(kind_node); path && !path->empty()) {
      selector.kind = written(*kind_node);
      if (!known_kind(*selector.kind)) {
        std::string message;
        if (auto found = resolve(*path, scope); found)
          message = "\"" + *selector.kind + "\" is an element; before `tag` a selector takes a kind, such as container";
        else if (auto near = closest(*selector.kind, builtin_kinds()))
          message = "No element has the kind \"" + *selector.kind + "\", so this selects nothing; did you mean " + *near + "?";
        else
          message = "No element has the kind \"" + *selector.kind + "\", so this selects nothing";
        report(Severity::Warning, span(*kind_node), message);
      }
    }
    if (const Node* tag = node.child(NodeType::Tag))
      if (const Node* value = tag->child(NodeType::String)) selector.tag = unquote(text(*value));
    if (!selector.kind && !selector.tag) return std::nullopt;
    return make_selector(selector);
  }

  /// Whether the view's own selectors pick `e` (a kind or tag selector, or its id). A kind picks
  /// the kinds built on it, through the declared kinds and the built-in libraries (`bases`): the
  /// lowering has no other libraries, so a disk library's shape is matched by its own kind only.
  [[nodiscard]] bool selects(const std::vector<Selector>& selectors, const Element& e,
                             const KindBaseResolver& bases) const {
    std::optional<std::vector<std::string>> lineage;
    for (const auto& s : selectors) {
      if (s == e.id) return true;
      auto by = parse_kind_selector(s);
      if (!by) continue;
      if (by->kind && !lineage) lineage = kind_lineage(result_.model.kinds, e.kind, bases);
      if (matches(*by, e, lineage ? std::span<const std::string>(*lineage) : std::span<const std::string>())) return true;
    }
    return false;
  }

  /// Warns about what a sequence view's `include` and `exclude` leave out or do not do: each
  /// participant a scenario's steps name that the view does not draw, since its steps are not
  /// drawn (one `exclude` drops, or one `include` does not pick), and an `include` whose names
  /// would have put the lifelines in another order, without an `order` (check_include_order).
  /// `at` is the scenario's name after `of`.
  void check_sequence_lists(const View& view, const Scenario& scenario, const ViewSource& src, const Node& at) {
    if (view.include.empty() && view.exclude.empty()) return;
    const std::vector<ElementId> participants = sequence_participants(scenario.steps);
    if (!kind_bases_) kind_bases_ = library::builtin_kind_bases(result_.model.libraries);
    const ViewMembers members = view_members(result_.model, view, *kind_bases_);
    // What `include` picks before `exclude` takes any: with no `exclude`, what the view draws.
    std::optional<ViewMembers> picked;
    if (!view.exclude.empty() && !view.include.empty()) {
      View unexcluded = view;
      unexcluded.exclude.clear();
      picked = view_members(result_.model, unexcluded, *kind_bases_);
    }
    // At the first `include`, which a fix changes or removes.
    const auto first = std::ranges::find_if(src.selectors, &SelectorSource::include);
    const Span include_at = first != src.selectors.end() ? first->statement : span(at);
    for (const auto& id : participants) {
      if (!result_.model.elements.contains(id) || members.shown.contains(id)) continue;
      const bool excluded = !view.exclude.empty() && (view.include.empty() || picked->shown.contains(id));
      if (excluded)
        report(Severity::Warning, span(at),
               "\"" + id + "\" is excluded from view \"" + view.id + "\", so its steps are not drawn");
      else
        report(Severity::Warning, include_at,
               "\"" + id + "\" takes part in scenario \"" + scenario.id + "\", but view \"" + view.id +
                   "\" does not include it, so its steps are not drawn; add it to `include`, or leave `include` " +
                   "out to draw every participant");
    }
    check_include_order(view, scenario, members, include_at);
  }

  /// Warns about an `include` that would have ordered the lifelines, in a view with no `order`:
  /// the names it lists used to come first, in its order, and now the lifelines come in the order
  /// the steps first name them (unhinted_lifelines). The warning shows the `order` that keeps the
  /// drawing.
  void check_include_order(const View& view, const Scenario& scenario, const ViewMembers& members, const Span& at) {
    if (std::ranges::any_of(view.hints, [](const LayoutHint& h) { return std::holds_alternative<OrderHint>(h); }))
      return;
    std::vector<std::string_view> drawn;  // in the model's order, as the view's elements are
    for (const auto& e : result_.model.elements)
      if (members.shown.contains(e.id)) drawn.push_back(e.id);
    const std::vector<ElementId> now = unhinted_lifelines(scenario.steps, drawn);
    // What `include`'s order made of them: the names it lists first, then the rest as now.
    std::vector<std::string_view> listed;
    for (const auto& s : view.include)
      if (members.shown.contains(s) && std::ranges::find(listed, s) == listed.end()) listed.push_back(s);
    if (listed.empty()) return;
    std::vector<std::string_view> was = listed;
    for (const auto& id : now)
      if (std::ranges::find(listed, id) == listed.end()) was.push_back(id);
    if (std::ranges::equal(was, now)) return;
    // The shortest `order` that keeps it: the names, then the first lifeline after them, before
    // which they are pulled forward.
    std::string order = "order";
    for (std::string_view id : listed) (order += ' ') += id;
    if (was.size() > listed.size()) (order += ' ') += was[listed.size()];
    // Only names can be listed again in another order; a selector's elements cannot.
    const bool names_only = std::ranges::all_of(view.include, [&](const Selector& s) {
      return !is_wildcard_selector(s) && result_.model.elements.contains(s);
    });
    report(Severity::Warning, at,
           "`include` picks the lifelines but does not order them, so they are drawn in another order than it lists; "
           "to keep its order, write `" +
               order + "`" + (names_only ? ", or list them in the order they are drawn" : ""));
  }

  /// Warns about each closed element with children (a flowchart's predefined process) that no
  /// view draws inside: a view of everything draws it closed, so unless a view of it, or one that
  /// names or has a scenario step at something inside it (which opens it on what it names), draws
  /// inside it, its definition is drawn nowhere.
  void check_closed_definitions() {
    if (!kind_bases_) kind_bases_ = library::builtin_kind_bases(result_.model.libraries);
    if (!kind_bases_->closed) return;
    const Model& model = result_.model;
    std::unordered_set<std::string_view> parents, viewed;
    for (const auto& e : model.elements)
      if (e.parent) parents.insert(*e.parent);
    // A view draws inside its scope, and inside each element holding one it names.
    auto mark_holders = [&](std::string_view id) {
      const Element* at = model.elements.find(id);
      for (std::size_t step = 0; at && at->parent && step <= model.elements.size(); ++step) {
        viewed.insert(*at->parent);
        at = model.elements.find(*at->parent);
      }
    };
    for (const auto& v : model.views) {
      if (v.scope) viewed.insert(*v.scope);
      for (const auto& selector : v.include) mark_holders(selector);
    }
    // Every scenario is drawn, by a view of its own or the one added for it.
    for (const auto& scenario : model.scenarios)
      for (const auto& id : sequence_participants(scenario.steps)) mark_holders(id);
    // The views the warnings suggest, which must not take a name another has or was suggested.
    // Gathered at the first warning, as most documents get none.
    std::optional<std::set<std::string, std::less<>>> taken;
    // A document with no view is drawn by a view of everything, which a declared view replaces.
    constexpr std::string_view kMainView = "main";
    KindCheck closed(model, *kind_bases_, [this](const std::string& kind) { return kind_bases_->is_closed(kind); });
    for (const auto& e : model.elements) {
      if (!parents.contains(e.id) || viewed.contains(e.id) || !closed(e)) continue;
      const auto src = result_.source_map.elements.find(e.id);
      if (src == result_.source_map.elements.end()) continue;
      // A free view name: the element's own last name, else that with a number, as the views
      // added for scenarios are named.
      if (!taken) {
        taken.emplace();
        for (const auto& v : model.views) taken->insert(v.id);
        if (model.views.empty()) taken->emplace(kMainView);
      }
      std::string name(last_name(e.id));
      for (int n = 2; taken->contains(name); ++n) name = std::string(last_name(e.id)) + "_" + std::to_string(n);
      taken->insert(name);
      std::string message = "\"" + e.id + "\" is drawn closed, and no view draws what is inside it; add `view " +
                            name + " of " + e.id + "` to draw it";
      if (model.views.empty())
        message += ", and `view " + std::string(kMainView) + " { include * }` to keep drawing the rest";
      report(Severity::Warning, src->second.name, message);
    }
  }

  /// Warns about a line between a loop (an element whose built-in library kind is drawn as a
  /// `looplimit`) and a step inside it: the flow from the begin limit into the body and from the
  /// body to the end limit is drawn already, so the line is drawn besides it.
  void check_lines_into_loops() {
    if (!result_.model.libraries) return;
    if (!kind_bases_) kind_bases_ = library::builtin_kind_bases(result_.model.libraries);
    KindCheck is_loop(result_.model, *kind_bases_,
                      [this](const std::string& kind) { return library_kind_outline(kind) == "looplimit"; });
    for (const auto& r : result_.model.relationships) {
      const Element* source = result_.model.elements.find(r.source.element);
      const Element* target = result_.model.elements.find(r.target.element);
      // The kind is asked first, kept for each kind, so the walks run only at a loop.
      const bool from_loop = source && is_loop(*source), to_loop = target && is_loop(*target);
      if (!from_loop && !to_loop) continue;
      const bool down = from_loop && is_inside(result_.model, r.target.element, r.source.element);
      const bool up = !down && to_loop && is_inside(result_.model, r.source.element, r.target.element);
      if (!down && !up) continue;
      const Element* loop = down ? source : target;
      const auto src = result_.source_map.relationships.find(r.id);
      if (src == result_.source_map.relationships.end()) continue;
      report(Severity::Warning, src->second.decl,
             down ? "\"" + loop->id +
                        "\" is a loop: the flow from its begin limit into its body is drawn already; leave this "
                        "line out"
                  : "\"" + loop->id +
                        "\" is a loop: the flow from its body to its end limit is drawn already; leave this line "
                        "out, or draw the line from this step back to the loop's first step instead");
    }
  }

  /// Warns about each kind or tag in `include` or `exclude` that picks nothing in the view
  /// (idle_selectors). A kind nothing has is reported where it is read (kind_selector), and one of
  /// a library on disk may be built on another of its kinds, which only the library knows.
  void check_idle_selectors(const View& view, const ViewSource& src) {
    auto by_kind = [](const SelectorSource& s) { return parse_kind_selector(s.selector).has_value(); };
    if (std::none_of(src.selectors.begin(), src.selectors.end(), by_kind)) return;
    const auto& uses = result_.model.libraries;
    if (!kind_bases_) kind_bases_ = library::builtin_kind_bases(uses);
    const auto idle = idle_selectors(result_.model, view, *kind_bases_, &scope_children(view.scope));
    if (idle.empty()) return;
    // Whether a warning about the selector's kind says something new.
    auto worth_checking = [&](const KindSelector& by) {
      if (!by.kind) return true;
      if (!known_kind(*by.kind)) return false;  // reported where it was read
      const auto colon = by.kind->find(':');
      if (colon == std::string::npos) return true;
      if (!uses) return false;
      const std::string_view alias = std::string_view(*by.kind).substr(0, colon);
      auto use = std::find_if(uses->begin(), uses->end(), [&](const LibraryUse& u) { return u.alias == alias; });
      return use != uses->end() && library::builtin_bundle(use->name);
    };
    // `idle` holds each idle occurrence, in the order of the view's lists, as `src.selectors` does.
    std::vector<const ViewMembers::Idle*> includes, excludes;
    for (const auto& i : idle) (i.include ? includes : excludes).push_back(&i);
    std::size_t next_include = 0, next_exclude = 0;
    for (const auto& sel : src.selectors) {
      auto& n = sel.include ? next_include : next_exclude;
      const auto& side = sel.include ? includes : excludes;
      if (n == side.size() || side[n]->selector != sel.selector) continue;
      ++n;
      auto by = parse_kind_selector(sel.selector);
      if (!by) continue;
      // A kind a built-in library renamed: the selector names the kind alone, without its facts.
      if (by->kind && uses) {
        const auto dot = by->kind->find(':');
        const std::string_view alias = std::string_view(*by->kind).substr(0, dot == std::string::npos ? 0 : dot);
        auto use = std::find_if(uses->begin(), uses->end(), [&](const LibraryUse& u) { return u.alias == alias; });
        const Json* bundle = use != uses->end() ? library::builtin_bundle(use->name) : nullptr;
        if (auto now = bundle ? library::renamed_kind_only(*bundle, std::string_view(*by->kind).substr(dot + 1), alias,
                                                           "a view selector", true)
                              : std::nullopt) {
          report(Severity::Error, sel.span, "\"" + *by->kind + "\" was renamed: write " + *now);
          continue;
        }
      }
      if (!worth_checking(*by)) continue;
      std::string where = " in view \"" + view.id + "\"";
      std::string message = by->kind && by->tag ? "No " + *by->kind + where + " has the tag \"" + *by->tag + "\""
                            : by->kind        ? "No element" + where + " is a " + *by->kind
                                              : "No element" + where + " has the tag \"" + *by->tag + "\"";
      report(Severity::Warning, sel.span, message + (sel.include ? ", so this adds nothing" : ", so this removes nothing"));
    }
  }

  /// The elements a view of `scope` picks its selectors from (selector_candidates): the scope's
  /// children, or for a view of everything every element not inside a closed one. Gathered once
  /// per lowering, after the model is read.
  const std::vector<const Element*>& scope_children(const std::optional<ElementId>& scope) {
    if (!children_) {
      children_.emplace();
      for (const auto& e : result_.model.elements)
        // As view_members has them: a scope's ports are on its edge, not among its children.
        if (e.parent && !is_port(e.kind)) (*children_)[*e.parent].push_back(&e);
      if (!kind_bases_) kind_bases_ = library::builtin_kind_bases(result_.model.libraries);
      all_elements_ = selector_candidates(result_.model, View{}, *kind_bases_);
    }
    if (!scope) return all_elements_;
    static const std::vector<const Element*> kNone;
    auto it = children_->find(*scope);
    return it == children_->end() ? kNone : it->second;
  }

  /// Warns about a scoped view that can show nothing: its scope has no children and it names no
  /// element of its own.
  void check_scope_has_children(const View& view, const Node& scope_node) {
    for (const auto& s : view.include)
      if (s == kNeighboursSelector || (s != "*" && !parse_kind_selector(s))) return;
    if (index().parents.contains(*view.scope)) return;
    report(Severity::Warning, span(scope_node),
           "\"" + *view.scope + "\" has nothing inside it, so view \"" + view.id + "\" of it shows nothing");
  }

  std::vector<SequenceItem> sequence_items(const Node& body, const std::vector<std::string>& scope) {
    std::vector<SequenceItem> items;
    auto refs = [&](const Node& n) -> std::optional<std::vector<ElementId>> {
      std::vector<ElementId> ids;
      for (const Node* q : n.all(NodeType::QualifiedName)) {
        auto id = resolve_element(*q, scope);
        if (!id) return std::nullopt;
        ids.push_back(*id);
      }
      return ids;
    };
    auto label = [&](const Node& n) -> std::optional<std::string> {
      const Node* l = n.child(NodeType::Label);
      if (!l) return std::nullopt;
      return unquote(text(*l));
    };
    // A step on participants: none destroyed above. They take part from here.
    auto on_lifelines = [&](const Node& item, const std::vector<ElementId>& ids) {
      for (const auto& id : ids)
        if (destroyed_.contains(id)) {
          report(Severity::Error, span(item), destroyed_message(id));
          return false;
        }
      seen_.insert(ids.begin(), ids.end());
      return true;
    };
    for (const auto& item : body.children) {
      switch (item.type) {
        case NodeType::Message: {
          if (auto m = message(item, scope))
            items.emplace_back(std::move(*m));
          else if (const Node* name = item.child(NodeType::Name))
            refused_names_.emplace(text(*name));
          break;
        }
        case NodeType::Destroy: {
          auto ids = refs(item);
          if (!ids || ids->empty()) break;
          const ElementId& id = (*ids)[0];
          if (!destroyed_.insert(id).second) {
            report(Severity::Error, span(item), "\"" + id + "\" is destroyed above already; remove this destroy");
            break;
          }
          seen_.insert(id);
          items.emplace_back(SequenceDestroy{id});
          break;
        }
        case NodeType::Coregion: {
          auto ids = refs(item);
          const Node* inner = item.child(NodeType::SeqBody);
          if (!ids || ids->empty() || !inner || !on_lifelines(item, *ids)) break;
          // The steps in it are on its lifeline: message() checks each against it.
          std::optional<ElementId> outer = std::exchange(coregion_on_, (*ids)[0]);
          std::vector<SequenceItem> steps = sequence_items(*inner, scope);
          coregion_on_ = std::move(outer);
          items.emplace_back(SequenceCoregion{(*ids)[0], std::move(steps)});
          break;
        }
        case NodeType::Continuation: {
          auto ids = refs(item);
          if (ids && !ids->empty() && on_lifelines(item, *ids))
            items.emplace_back(SequenceContinuation{*ids, label(item).value_or("")});
          break;
        }
        case NodeType::Invariant: {
          auto ids = refs(item);
          if (!ids || ids->empty()) break;
          if (ids->size() > 1) {
            report(Severity::Error, span(item),
                   "A state invariant is on one lifeline: write invariant " +
                       std::string(text(*item.child(NodeType::Label))) + " over " + (*ids)[0]);
            break;
          }
          if (on_lifelines(item, *ids)) items.emplace_back(SequenceInvariant{(*ids)[0], label(item).value_or("")});
          break;
        }
        case NodeType::TimeConstraint: {
          auto names = step_names(item);
          if (names.size() == 1) items.emplace_back(SequenceTime{label(item).value_or(""), names[0]});
          break;
        }
        case NodeType::DurationConstraint: {
          auto names = step_names(item);
          if (names.size() == 2) items.emplace_back(SequenceDuration{label(item).value_or(""), names[0], names[1]});
          break;
        }
        case NodeType::GeneralOrder: {
          auto names = step_names(item);
          if (names.size() == 2 && names[0] == names[1])
            report(Severity::Error, span(item), "A message cannot come before itself: name two messages");
          else if (names.size() == 2)
            items.emplace_back(SequenceOrder{names[0], names[1]});
          break;
        }
        case NodeType::Activate:
        case NodeType::Deactivate: {
          auto ids = refs(item);
          if (ids && !ids->empty() && on_lifelines(item, *ids))
            items.emplace_back(SequenceActivation{item.type == NodeType::Activate, (*ids)[0]});
          break;
        }
        case NodeType::SeqNote: {
          const Node* side = item.child(NodeType::NoteSide);
          const Node* text_node = item.child(NodeType::Label);
          const Node* where = side ? side : item.child(NodeType::NoteOver);
          if (text_node && where && where->from < text_node->from) {
            // `note over a b "text"`: the order before the text came first, as in a view.
            std::string at = side ? std::string(text(*side)) + " of " : "over ";
            report(Severity::Error, span(item),
                   "The note's text comes first: write note " + std::string(text(*text_node)) + " " + at +
                       participants_text(item));
            break;
          }
          auto ids = refs(item);
          if (!ids || ids->empty() || !on_lifelines(item, *ids)) break;
          NotePosition position = !side                     ? NotePosition::Over
                                  : text(*side) == "left"   ? NotePosition::Left
                                                            : NotePosition::Right;
          items.emplace_back(SequenceNote{position, *ids, label(item).value_or("")});
          break;
        }
        case NodeType::Divider: items.emplace_back(SequenceDivider{label(item)}); break;
        case NodeType::Delay: items.emplace_back(SequenceDelay{label(item)}); break;
        case NodeType::Ref: {
          const Node* label_node = item.child(NodeType::Label);
          const Node* first = item.child(NodeType::QualifiedName);
          if (label_node && first && first->from < label_node->from) {
            // `ref over a b "label"`: the label came first, as in a note.
            report(Severity::Error, span(item),
                   "The ref's label comes first: write ref " + std::string(text(*label_node)) + " over " +
                       participants_text(item));
            break;
          }
          auto ids = refs(item);
          if (ids && !ids->empty() && on_lifelines(item, *ids))
            items.emplace_back(SequenceRef{*ids, label(item).value_or("")});
          break;
        }
        case NodeType::Frame: {
          const Node* kind = item.child(NodeType::FrameKind);
          if (!kind) break;
          SequenceFrame frame;
          auto k = text(*kind);
          frame.frame = k == "alt"        ? FrameKind::Alt
                        : k == "opt"      ? FrameKind::Opt
                        : k == "loop"     ? FrameKind::Loop
                        : k == "par"      ? FrameKind::Par
                        : k == "critical" ? FrameKind::Critical
                        : k == "break"    ? FrameKind::Break
                        : k == "seq"      ? FrameKind::Seq
                        : k == "strict"   ? FrameKind::Strict
                        : k == "neg"      ? FrameKind::Neg
                        : k == "assert"   ? FrameKind::Assert
                        : k == "ignore"   ? FrameKind::Ignore
                        : k == "consider" ? FrameKind::Consider
                                          : FrameKind::Group;
          // These four say one thing of one fragment: an `else` would add a second.
          const bool one_section = frame.frame == FrameKind::Neg || frame.frame == FrameKind::Assert ||
                                   frame.frame == FrameKind::Ignore || frame.frame == FrameKind::Consider;
          std::optional<std::string> pending;
          for (const auto& c : item.children) {
            if (c.type == NodeType::Label)
              pending = unquote(text(c));
            else if (c.type == NodeType::Else) {
              pending.reset();
              if (one_section)
                report(Severity::Error, span(c),
                       "`" + std::string(k) + "` has one section: remove the else, or write a frame of its own");
            } else if (c.type == NodeType::SeqBody) {
              if (one_section && !frame.sections.empty()) continue;  // reported at its else
              frame.sections.push_back({pending, sequence_items(c, scope)});
              pending.reset();
            }
          }
          items.emplace_back(std::move(frame));
          break;
        }
        default: break;
      }
    }
    return items;
  }

  static std::string destroyed_message(const ElementId& id) {
    return "\"" + id + "\" is destroyed above, so it takes no part after that: move this step above the destroy";
  }

  /// The messages a constraint or an ordering names, each noted so the scenario can check it
  /// names a message.
  std::vector<std::string> step_names(const Node& item) {
    std::vector<std::string> out;
    for (const Node* n : item.all(NodeType::Name)) {
      out.emplace_back(text(*n));
      step_refs_.emplace_back(out.back(), span(*n));
    }
    return out;
  }

  /// A message step: its ends (a participant, `lost`, `found`, or `[` and `]` for the scenario's
  /// frame), its arrow, `new` and its name. Nothing, with an error, when an end is wrong.
  std::optional<SequenceMessage> message(const Node& item, const std::vector<std::string>& scope) {
    const Node* arrow = item.child(NodeType::MessageArrow);
    std::vector<const Node*> ends;
    for (const auto& c : item.children)
      if (c.type == NodeType::QualifiedName || c.type == NodeType::Gate) ends.push_back(&c);
    if (ends.size() < 2 || !arrow) return std::nullopt;
    SequenceMessage m;
    auto a = text(*arrow);
    m.style = a == "->>" ? MessageStyle::Async : a == "-->" ? MessageStyle::Reply : MessageStyle::Sync;
    m.label = item.child(NodeType::Label) ? std::optional(unquote(text(*item.child(NodeType::Label)))) : std::nullopt;
    bool ok = true;
    // Each end: `[` starts a message from outside and `]` ends one going outside; `found` starts
    // a message from no known sender and `lost` ends one that never arrives.
    auto end = [&](const Node& node, bool source, ElementId& id, MessageEnd& kind) {
      const std::string_view written = text(node);
      if (node.type == NodeType::Gate) {
        if ((written == "[") != source) {
          report(Severity::Error, span(node),
                 source ? "A message from outside the scenario starts at its left side: [ -> web"
                        : "A message out of the scenario ends at its right side: web -> ]");
          ok = false;
        }
        kind = MessageEnd::Gate;
        return;
      }
      if (written == "lost" || written == "found") {
        if ((written == "found") != source) {
          report(Severity::Error, span(node),
                 written == "lost" ? "A lost message ends at lost: web -> lost \"…\""
                                   : "A found message starts at found: found -> web \"…\"");
          ok = false;
          return;
        }
        if (auto path = qualified(&node); path && resolve(*path, scope))
          report(Severity::Warning, span(node),
                 "\"" + std::string(written) + "\" here is a " + std::string(written) +
                     " message's end, not the element of that name: rename the element to send it messages");
        kind = written == "lost" ? MessageEnd::Lost : MessageEnd::Found;
        return;
      }
      auto resolved = resolve_element(node, scope);
      if (!resolved) {
        ok = false;
        return;
      }
      id = std::move(*resolved);
    };
    end(*ends[0], true, m.from, m.from_end);
    end(*ends[1], false, m.to, m.to_end);
    if (!ok) return std::nullopt;
    if (m.from_end != MessageEnd::Lifeline && m.to_end != MessageEnd::Lifeline) {
      report(Severity::Error, span(item), "A message has a participant at one end at least");
      return std::nullopt;
    }
    for (const auto& c : item.children)
      if (c.type == NodeType::Keyword && text(c) == "new") {
        if (m.to_end != MessageEnd::Lifeline) {
          report(Severity::Error, span(c), "`new` creates the participant the message goes to: a -> new b");
          return std::nullopt;
        }
        m.create = true;
      }
    // A lifeline starts at the message that creates it and ends at its destroy, in the order the
    // steps are written.
    for (const ElementId* id : {&m.from, &m.to})
      if (!id->empty() && destroyed_.contains(*id)) {
        report(Severity::Error, span(item), destroyed_message(*id));
        return std::nullopt;
      }
    if (m.create && m.from == m.to) {
      report(Severity::Error, span(item), "A message cannot create the participant that sends it: remove new");
      return std::nullopt;
    }
    if (m.create && seen_.contains(m.to)) {
      report(Severity::Error, span(item),
             "\"" + m.to + "\" takes part above, so this message cannot create it: the message that creates a "
             "participant is its first step");
      return std::nullopt;
    }
    if (coregion_on_ && m.from != *coregion_on_ && m.to != *coregion_on_) {
      report(Severity::Error, span(item),
             "A coregion's steps are on its lifeline: this message neither starts nor ends at \"" + *coregion_on_ +
                 "\"; move it out of the coregion");
      return std::nullopt;
    }
    for (const ElementId* id : {&m.from, &m.to})
      if (!id->empty()) seen_.insert(*id);
    if (const Node* name = item.child(NodeType::Name)) {
      std::string n(text(*name));
      // A message's name reads as an element's or a scenario's where a constraint names it
      // (`time "t" at web`), from the scenario's scope out. Elements are all lowered by now, and
      // every scenario's id is known.
      bool taken = false;
      for (std::size_t depth = scope.size() + 1; depth-- > 0 && !taken;) {
        std::string path;
        for (std::size_t k = 0; k < depth; ++k) path += scope[k] + ".";
        path += n;
        taken = result_.model.elements.contains(path) || scenario_ids_.contains(path);
      }
      if (is_step_word(n) || taken) {
        report(Severity::Error, span(*name),
               "\"" + n + (taken ? "\" is an element's or a scenario's name" : "\" starts a step") +
                   ", so it cannot name a message: name it " + n + "_msg or another name");
        refused_names_.insert(std::move(n));
      } else if (!step_names_.insert(n).second)
        report(Severity::Error, span(*name), "Another message in this scenario is named \"" + n + "\"");
      else
        m.name = std::move(n);
    }
    return m;
  }

  std::pair<std::optional<double>, std::optional<double>> coord(const Node* node) const {
    if (!node) return {};
    auto numbers = node->all(NodeType::Number);
    std::optional<double> a, b;
    if (numbers.size() > 0) a = to_number(text(*numbers[0]));
    if (numbers.size() > 1) b = to_number(text(*numbers[1]));
    return {a, b};
  }

  /// `note customer "VIP"` reads as a note on customer and is a free note named customer: a
  /// decoration's name that is also an element's is a warning, which shows how to attach it.
  void named_after_element(const Node& item, const Decoration& d, const std::vector<std::string>& scope) {
    auto found = resolve({*d.name}, scope);
    if (!found) return;
    const std::string what(decoration_word(d.kind));
    std::string message = "\"" + *d.name + "\" names this " + what + " and is also an element's id";
    const bool anchored = item.child(NodeType::Placement) || item.child(NodeType::Around) ||
                          item.child(NodeType::Coord);
    if (!anchored && d.kind == DecorationKind::Legend)
      message += ": to place the legend by the element, write legend below " + *d.name;
    else if (!anchored && d.kind != DecorationKind::Box)
      message += ": to attach the " + what + " to the element, write " + what + " " + quote(*d.text) +
                 " below " + *d.name;
    else
      message += ": give the " + what + " another name";
    report(Severity::Warning, span(*item.child(NodeType::Name)), message);
  }

  std::optional<Decoration> decoration(const Node& item, const std::vector<std::string>& scope) {
    Decoration d;
    d.kind = item.type == NodeType::ViewNote     ? DecorationKind::Note
             : item.type == NodeType::ViewText   ? DecorationKind::Text
             : item.type == NodeType::ViewLegend ? DecorationKind::Legend
                                                 : DecorationKind::Box;
    if (const Node* n = item.child(NodeType::Name)) d.name = std::string(text(*n));
    if (const Node* l = item.child(NodeType::Label)) {
      if (d.kind == DecorationKind::Legend)
        report(Severity::Error, span(*l), "A legend has no text: it lists what the view draws");
      else
        d.text = unquote(text(*l));
    }
    if ((d.kind == DecorationKind::Note || d.kind == DecorationKind::Text) && !d.text) return std::nullopt;
    if (d.name) named_after_element(item, d, scope);
    if (const Node* placement = item.child(NodeType::Placement)) {
      const Node* ref = item.child(NodeType::QualifiedName);
      if (!ref) return std::nullopt;
      auto id = resolve_element(*ref, scope);
      if (!id) return std::nullopt;
      auto word = text(*placement->first_child());
      d.placement = word == "below"   ? Placement::Below
                    : word == "above" ? Placement::Above
                    : word == "left"  ? Placement::LeftOf
                                      : Placement::RightOf;
      d.reference = *id;
    }
    if (const Node* around = item.child(NodeType::Around)) {
      for (const Node* q : around->all(NodeType::QualifiedName)) {
        auto id = resolve_element(*q, scope);
        if (!id) return std::nullopt;
        d.around.push_back(*id);
      }
      if (d.around.empty()) return std::nullopt;
    }
    if (const Node* at = item.child(NodeType::Coord)) {
      auto [x, y] = coord(at);
      if (!x || !y) return std::nullopt;
      d.at = Point2{*x, *y};
      const Node* size = item.child(NodeType::Size);
      auto [w, h] = coord(size ? size->child(NodeType::Coord) : nullptr);
      if (w && h) {
        d.width = w;
        d.height = h;
      }
    }
    if (d.kind == DecorationKind::Box && d.around.empty() && !(d.at && d.width)) return std::nullopt;
    const Node* body = item.child(NodeType::StyleBody);
    const auto& keys = d.kind == DecorationKind::Legend ? legend_style_keys() : decoration_style_keys();
    if (const Node* st = item.child(NodeType::StyleProp)) {
      if (body)
        report(Severity::Error, span(*st), "A decoration's look is its block: delete the style string");
      else if (const Node* value = st->child(NodeType::String))
        look_string_on_decoration(*st, *value, keys, d.kind == DecorationKind::Legend);
    }
    if (body) {
      Style look;
      BlockKeys said_keys;
      std::vector<std::string> from_font_style;  // the keys the fontStyle that counts set
      Style own;  // the keys written on their own lines, as they said them
      for (const Node* decl : body->all(NodeType::StyleDecl)) {
        const Node* key = decl->child(NodeType::Name);
        auto value = decl_value(*decl);
        if (!key || !value) continue;
        std::string k(text(*key));
        // Unlike a style block's, a decoration's keys come from no import: one it does not draw is
        // a mistake, and is left out.
        if (std::find(keys.begin(), keys.end(), k) == keys.end()) {
          const std::string what = (d.kind == DecorationKind::Legend ? "A legend" : "A note, text or box") +
                                   std::string(" does not draw \"") + k + "\"";
          if (ascii_iequals(k, "text")) {
            report(Severity::Warning, span(*key), what + ": the key is fontColor");
          } else if (ascii_iequals(k, "weight") && d.kind != DecorationKind::Legend) {
            report(Severity::Warning, span(*key), what + ": the key is bold");
          } else if (auto synonym = style_key_synonym(k);
                     synonym && !(d.kind == DecorationKind::Legend &&
                                  (ascii_iequals(k, "weight") || ascii_iequals(k, "fontWeight")))) {
            // A legend draws no bold, so a weight's synonyms say nothing it takes.
            report(Severity::Warning, span(*key), what + ": the key is " + std::string(*synonym));
          } else {
            auto near = closest(k, keys);
            report(Severity::Warning, span(*key),
                   what + (near ? "; did you mean " + *near + "?" : "; its look takes " + join(keys, ", ")));
          }
          continue;
        }
        if (!key_wins(said_keys, k, check_block_entry(k, *value, span(*key), *decl), *decl)) continue;
        // A fontStyle written again replaces what the one before set, bold and italic too: back to
        // what their own lines said, if any.
        if (k == "fontStyle") {
          for (const auto& set : from_font_style)
            if (const std::string* said = own.find(set)) look.set(set, *said);
            else look.erase(set);
          from_font_style.clear();
        }
        // A legend reads a fontStyle for its italic alone, and keeps no fontStyle.
        if (k == "fontStyle" && d.kind == DecorationKind::Legend) {
          Style split;
          if (!split_font_style(*value, split)) continue;  // check_block_entry has said why
          const bool italic = split.find("italic") != nullptr;
          const bool more = split.find("bold") || (split.find("fontStyle") && *split.find("fontStyle") != "0");
          if (italic) {
            look.set("italic", "1");
            from_font_style.emplace_back("italic");
          }
          report(Severity::Warning, span(*key),
                 italic ? std::string(more ? "A legend draws only the italic of a fontStyle: write italic true"
                                           : "On a decoration, italic is a key of its own: write italic true")
                        : "A legend draws only the italic of a fontStyle: delete it");
          continue;
        }
        // Bold and italic are keys of their own on a decoration: fontStyle keeps only the rest.
        if (k == "fontStyle") {
          Style split;
          if (split_font_style(*value, split) && (split.find("bold") || split.find("italic"))) {
            report(Severity::Warning, span(*key),
                   "On a decoration, bold and italic are keys of their own: write " + print_style_entries(split));
            for (const auto& [sk, sv] : split)
              if (sk != "fontStyle" || sv != "0") {
                look.set(sk, sv);
                from_font_style.push_back(sk);
              }
            continue;
          }
        }
        std::erase(from_font_style, k);  // set by this line now, not by a fontStyle
        if (k == "fontStyle") from_font_style.emplace_back("fontStyle");
        else own.set(k, *value);
        look.set(std::move(k), std::move(*value));
      }
      if (!look.empty()) d.style = std::move(look);
    }
    return d;
  }

  /// The participants a note or a ref names, as written, one blank between them.
  std::string participants_text(const Node& item) const {
    std::vector<std::string> names;
    for (const Node* n : item.all(NodeType::QualifiedName)) names.emplace_back(text(*n));
    return join(names, " ");
  }

  /// The lines a route by its ends finds, by their ends, in order: a line from its source, and a
  /// two-way line from its target too (a loop once). Built at the first route, once the model's
  /// lines are all lowered (views come after the model), so that each route is one lookup.
  const std::unordered_map<std::string, std::vector<RelationshipId>>& lines_by_ends() {
    if (!lines_by_ends_) {
      auto& lines = lines_by_ends_.emplace();
      for (const auto& r : model().relationships) {
        lines[route_ends_key(r.source, r.target)].push_back(r.id);
        if (r.bidirectional && !(r.source == r.target)) lines[route_ends_key(r.target, r.source)].push_back(r.id);
      }
    }
    return *lines_by_ends_;
  }
  std::optional<std::unordered_map<std::string, std::vector<RelationshipId>>> lines_by_ends_;

  /// The name print would give `line` for a route (name_routed_lines), for a message to suggest:
  /// one per line, and no two lines the same.
  const std::string& suggested_name(const Relationship& line) {
    if (auto it = suggested_.find(line.id); it != suggested_.end()) return it->second;
    if (!suggest_taken_) suggest_taken_ = taken_line_names(model());
    std::string name = routed_line_name(model(), line, *suggest_taken_);
    suggest_taken_->insert(name);
    return suggested_.emplace(line.id, std::move(name)).first->second;
  }
  std::optional<NameSet> suggest_taken_;
  std::map<RelationshipId, std::string, std::less<>> suggested_;

  /// How many lines a route by the ends of `line` finds (from its source to its target).
  std::size_t lines_between(const Relationship& line) {
    auto found = lines_by_ends().find(route_ends_key(line.source, line.target));
    return found == lines_by_ends().end() ? 0 : found->second.size();
  }

  /// The relationship a `route` or a `connector` names: a relationship's name, or `a -> b` when no
  /// other line joins a and b (a `#n` after it is read only to report it); `ref` gets what names it.
  /// `statement` is how the messages write the statement before its line (`route`, or
  /// `connector "A"`).
  std::optional<RelationshipId> route_target(const Node& item, const std::vector<std::string>& scope,
                                             std::optional<RouteSource>& ref, const std::string& statement = "route") {
    const bool route = item.type == NodeType::Route;
    if (const Node* id_node = route ? item.child(NodeType::String) : nullptr) {
      // The id in quotes was the spelling before routes took names and ends.
      std::string rel = unquote(text(*id_node));
      const Relationship* line = model().relationships.find(rel);
      if (line && !is_identifier(rel) && lines_between(*line) > 1)
        report(Severity::Error, span(*id_node),
               "A route names its line, not its id: name the line (name = " + print_endpoint(line->source) + " -> " + print_endpoint(line->target) +
                   ") and write route name");
      else if (line)
        report(Severity::Error, span(*id_node),
               "A route names its line, not its id: write route " + route_reference(model(), rel));
      else
        report(Severity::Error, span(*id_node),
               "A route names its line by its name or its ends: write route a -> b, or route name");
      return std::nullopt;
    }
    auto names = item.all(NodeType::QualifiedName);
    if (names.empty()) return std::nullopt;
    if (!item.child(NodeType::Arrow)) {
      ref = RouteSource{span(*names[0]), std::nullopt, std::nullopt, 1, false};
      std::string rel(text(*names[0]));
      if (!model().relationships.contains(rel)) {
        report(Severity::Error, span(*names[0]),
               "No relationship is named \"" + rel + "\"; name one (" + rel + " = a -> b) or write " + statement +
                   " a -> b");
        return std::nullopt;
      }
      return rel;
    }
    if (names.size() < 2) return std::nullopt;
    const Node* arrow_node = item.child(NodeType::Arrow);
    if (std::string_view a = text(*arrow_node->first_child()); a == "-->")
      report(Severity::Warning, span(*arrow_node),
             std::string(route ? "A route" : "A connector") + " finds its line by its name or its ends: write " + statement +
                 " a -> b");
    else if (a != "->" && a != "<->")
      report(Severity::Warning, span(*arrow_node),
             std::string(route ? "A route" : "A connector") + " finds its line by its name or its ends, not its kind: write " +
                 statement + " a -> b");
    const Node* index_node = item.child(NodeType::RouteIndex);
    ref = RouteSource{Span{names[0]->from, index_node ? index_node->to : names[1]->to},
                      Span{names[0]->from, names[1]->to}, std::nullopt, 1, false};
    if (index_node) ref->number = span(*index_node);
    std::vector<Endpoint> ends;
    for (const Node* end : {names[0], names[1]}) {
      if (library_spelled(*end) || dotted_library_names_.contains(end->from)) {
        // The old spelling (`uml.class`) is reported once, as such.
        if (!dotted_library_names_.contains(end->from)) report(Severity::Error, span(*end), not_an_element(*end));
        return std::nullopt;
      }
      auto path = *qualified(end);
      auto found = resolve(path, scope);
      if (!found && path.size() == 1 && model().relationships.contains(path[0])) {
        // A line on a line, by the name of the line it ends on.
        Endpoint line;
        line.relationship = path[0];
        found = std::move(line);
      }
      if (!found) {
        report(Severity::Error, span(*end), unknown_element(written(*end)));
        return std::nullopt;
      }
      referenced(*end, *found);
      ends.push_back(*found);
    }
    const std::string a = join(*qualified(names[0]), "."), b = join(*qualified(names[1]), ".");
    int wanted = 1;
    if (index_node) {
      const Node* number = index_node->child(NodeType::Number);
      double n = number ? to_number(text(*number)) : 0;
      // Range-check before converting: an out-of-range double to int is UB.
      if (!(n >= 1 && n <= static_cast<double>(std::numeric_limits<int>::max())) || n != std::floor(n)) {
        report(Severity::Error, span(*index_node),
               "A line is named, not numbered: name it (name = " + a + " -> " + b + ") and write " + statement +
                   " name");
        return std::nullopt;
      }
      wanted = static_cast<int>(n);
      ref->written_number = wanted;
    }
    const auto& index = lines_by_ends();
    auto lines = index.find(route_ends_key(ends[0], ends[1]));
    const int count = lines == index.end() ? 0 : static_cast<int>(lines->second.size());
    if (count == 1 && wanted == 1) {
      const RelationshipId& id = lines->second.front();
      if (index_node)
        report(Severity::Error, span(*index_node),
               "A line is named, not numbered; one line goes from " + a + " to " + b + ": write " + statement + " " + a +
                   " -> " + b);
      else {
        const Relationship* line = model().relationships.find(id);
        ref->reversed = line && !(line->source == ends[0] && line->target == ends[1]);
        return id;
      }
    } else if (count > 1 && index_node && wanted <= count) {
      // A number would pick one, until a line before it goes: the line takes a name instead. The
      // number says which line was meant, so the message says what to write.
      const Relationship* line = model().relationships.find(lines->second[static_cast<std::size_t>(wanted - 1)]);
      if (line && is_identifier(line->id))
        report(Severity::Error, ref->ref, "Lines are named, not numbered: write " + statement + " " + line->id);
      else if (line) {
        // The line's own head, as declared, so that what the message shows is that line.
        const std::string& name = suggested_name(*line);
        report(Severity::Error, ref->ref,
               "Lines are named, not numbered: name this one (" + name + " = " + print_endpoint(line->source) + " " +
                   print_arrow(*line) + " " + print_endpoint(line->target) + ") and write " + statement + " " + name);
      }
    } else if (count > 1) {
      // A number would pick one, until a line before it goes: the line takes a name instead.
      report(Severity::Error, ref->ref,
             std::to_string(count) + " lines go from " + a + " to " + b + ": name the one meant (name = " + a + " -> " +
                 b + ") and write " + statement + " name");
    } else if (count > 0) {
      report(Severity::Error, ref->ref,
             "One line goes from " + a + " to " + b + ", so there is no #" + std::to_string(wanted) + ": write " +
                 statement + " " + a + " -> " + b);
    } else {
      // A one-way line the other way round, for the message.
      const bool reverse = index.contains(route_ends_key(ends[1], ends[0]));
      report(Severity::Error, ref->ref,
             "No relationship goes from " + a + " to " + b + (reverse ? "; there is one from " + b + " to " + a : ""));
    }
    // What the ends meant when lines were counted, for the patcher to name.
    if (count > 1 && wanted <= count)
      result_.source_map.unnamed_line_refs.push_back(
          {ref->ref, lines->second[static_cast<std::size_t>(wanted - 1)], scope});
    return std::nullopt;
  }

  /// `layout of api direction right`: the way one container's children flow. It takes a direction
  /// and nothing else; a `spacing` is the view's, which the message says.
  std::optional<LayoutHint> container_layout(const Node& item, const std::vector<std::string>& scope) {
    const Node* ref = item.child(NodeType::QualifiedName);
    auto id = ref ? resolve_element(*ref, scope) : std::nullopt;
    const Node* direction = nullptr;
    for (const auto& opt : item.children) {
      if (opt.type == NodeType::SpacingOption) {
        report(Severity::Warning, span(opt),
               "A container's `layout` sets only its direction; spacing is the view's, on its own `layout` line");
      } else if (opt.type == NodeType::DirectionOption) {
        // A `direction` cut short at the end of the line does not replace one with a value.
        if (direction && direction->child(NodeType::Direction) && !opt.child(NodeType::Direction)) {
          report(Severity::Warning, span(opt), "`direction` has no value here; the one before it stays");
          continue;
        }
        if (direction)
          report(Severity::Warning, span(opt), "`direction` is already set here; the last one wins");
        direction = &opt;
      }
    }
    if (!direction) {
      report(Severity::Error, span(item),
             "Say which way the container's children flow, as `layout of " +
                 std::string(ref ? text(*ref) : std::string_view("api")) + " direction right`");
      return std::nullopt;
    }
    const Node* dir = direction->child(NodeType::Direction);
    if (!dir) {
      report(Severity::Error, span(*direction), "Say which way after `direction`: right, left, down or up");
      return std::nullopt;
    }
    const auto d = direction_named(text(*dir));
    if (!d) {
      report(Severity::Error, span(*dir),
             "Unknown direction \"" + std::string(text(*dir)) + "\"; write right, left, down or up");
      return std::nullopt;
    }
    if (!id) return std::nullopt;
    return DirectionHint{*id, *d};
  }

  /// Warns at each `layout of x` that has no effect: in a view whose layout is not `layered`, the
  /// one that reads it; for the view's own scope, whose children are the view's top level; for an
  /// element the view does not draw; and for one the view draws nothing inside.
  void check_container_layouts(const std::string& view_id, const ViewSource& src) {
    const View* view = model().views.find(view_id);
    if (!view) return;
    std::vector<std::size_t> flows;
    for (std::size_t i = 0; i < view->hints.size() && i < src.hints.size(); ++i)
      if (std::holds_alternative<DirectionHint>(view->hints[i])) flows.push_back(i);
    if (flows.empty()) return;
    const std::string& algorithm = view->layout.algorithm;
    if (is_layout_algorithm(algorithm) && algorithm != "layered") {
      const bool directed = algorithm != "fixed" && algorithm != "sequence" && algorithm != "radial" && algorithm != "force";
      for (std::size_t i : flows)
        report(Severity::Warning, src.hints[i],
               "Only the layered layout flows a container its own way; this view's `" + algorithm + "` " +
                   (directed ? "flows every container the view's way" : "has no direction"));
      return;
    }
    // What the view draws decides the rest, as resolve_view does.
    if (!kind_bases_) kind_bases_ = library::builtin_kind_bases(result_.model.libraries);
    auto resolved = resolve_view(model(), view_id, *kind_bases_);
    if (!resolved) return;
    std::unordered_set<std::string_view> drawn, holders;
    for (const auto& e : resolved->elements) {
      drawn.insert(e.id);
      if (e.parent && !resolved->ports.contains(e.id)) holders.insert(*e.parent);
    }
    for (std::size_t i : flows) {
      const auto& h = std::get<DirectionHint>(view->hints[i]);
      const std::string word(direction_name(h.direction));
      if (view->scope && *view->scope == h.element && !drawn.contains(h.element))
        report(Severity::Warning, src.hints[i],
               "The view draws \"" + h.element + "\"'s children, not \"" + h.element +
                   "\": its direction is the view's, " +
                   (src.layout ? "`direction " + word + "` in the view's `layout`"
                               : "`layout layered direction " + word + "`"));
      else if (!drawn.contains(h.element))
        report(Severity::Warning, src.hints[i],
               "View \"" + view_id + "\" does not draw \"" + h.element + "\", so its direction moves nothing");
      else if (!holders.contains(h.element))
        report(Severity::Warning, src.hints[i],
               "View \"" + view_id + "\" draws no child of \"" + h.element + "\", so its direction moves nothing");
    }
  }

  std::optional<LayoutHint> hint(const Node& item, const std::vector<std::string>& scope,
                                 std::optional<RouteSource>& route_ref) {
    if (item.type == NodeType::Route) {
      auto rel = route_target(item, scope, route_ref);
      if (!rel) return std::nullopt;
      auto point = [&](const Node* n) -> std::optional<Point2> {
        auto [px, py] = coord(n);
        if (!px || !py) return std::nullopt;
        return Point2{*px, *py};
      };
      RouteHint h{*rel, {}, std::nullopt, std::nullopt};
      for (const Node* c : item.all(NodeType::Coord))
        if (auto p = point(c)) h.points.push_back(*p);
      const Node* exit = item.child(NodeType::Exit);
      const Node* entry = item.child(NodeType::Entry);
      h.exit = point(exit ? exit->child(NodeType::Coord) : nullptr);
      h.entry = point(entry ? entry->child(NodeType::Coord) : nullptr);
      return h;
    }
    std::vector<ElementId> ids;
    for (const Node* ref : item.all(NodeType::QualifiedName)) {
      auto id = resolve_element(*ref, scope);
      if (!id) return std::nullopt;
      ids.push_back(*id);
    }
    if (item.type == NodeType::Pin) {
      if (const Node* placement = item.child(NodeType::Placement)) {
        auto word = text(*placement->first_child());
        if (ids.size() < 2) return std::nullopt;
        Placement p = word == "below"   ? Placement::Below
                      : word == "above" ? Placement::Above
                      : word == "left"  ? Placement::LeftOf
                                        : Placement::RightOf;
        return PinHint{ids[0], p, ids[1]};
      }
      auto [x, y] = coord(item.child(NodeType::Coord));
      if (ids.empty() || !x || !y) return std::nullopt;
      PinAtHint h{ids[0], *x, *y, std::nullopt, std::nullopt};
      const Node* size = item.child(NodeType::Size);
      auto [w, hgt] = coord(size ? size->child(NodeType::Coord) : nullptr);
      if (w && hgt) {
        h.width = w;
        h.height = hgt;
      }
      return h;
    }
    if (item.type == NodeType::Resize) {
      auto [w, h] = coord(item.child(NodeType::Coord));
      if (ids.empty() || !w || !h) return std::nullopt;
      if (*w <= 0 || *h <= 0) {
        report(Severity::Error, span(*item.child(NodeType::Coord)), "A size must be wider and taller than 0");
        return std::nullopt;
      }
      return SizeHint{ids[0], *w, *h};
    }
    if (item.type == NodeType::Rotate) {
      const Node* degrees = item.child(NodeType::Number);
      if (ids.empty() || !degrees) return std::nullopt;
      return RotateHint{ids[0], to_number(text(*degrees))};
    }
    if (item.type == NodeType::Align) {
      const Node* axis = item.child(NodeType::Axis);
      return AlignHint{ids, axis && text(*axis) == "vertically" ? Axis::Vertical : Axis::Horizontal};
    }
    return OrderHint{ids};
  }

  std::string_view src_;
  std::vector<std::uint32_t> line_starts_;
  ParseResult result_;
  std::vector<Pending> pending_;
  /// The names of the named lines (`enrol = a -> b`), which an end or an `on` may name.
  std::vector<std::string_view> line_names_;  // sorted
  [[nodiscard]] bool names_a_line(std::string_view name) const {
    return std::binary_search(line_names_.begin(), line_names_.end(), name);
  }
  /// Named lines still waiting when lines that end on each other are reported.
  std::set<std::string, std::less<>> waiting_lines_;
  /// Each element's `on` clauses, resolved once the lines are lowered.
  std::vector<PendingOn> pending_on_;
  ParseOptions options_;  // a copy: `Lowering(source, {}).run()` passes a temporary
  OptionsForUses options_for_;
  std::vector<PendingFacts> pending_facts_;
  /// What element_known and line_known found, by kind as written (a plain line's by its source's).
  std::map<std::string, KnownFacts, std::less<>> element_facts_, line_kind_facts_, source_kind_facts_;
  std::optional<std::set<std::string, std::less<>>> compartment_words_;
  std::map<std::string, KindCompartments, std::less<>> kind_compartments_;
  /// A retired `prop "bpmn.…"` of an element, a kept `bpmn.attr.<name>` a fact may say, or its
  /// `bpmn.element`, with the element's declaration and (for a retired key) its error where the
  /// kind has the fact.
  struct PendingBpmnProp {
    Span at;
    std::string key;
    std::string value;
    const Node* decl;
    std::string message;
    bool on_line = false;
  };
  std::vector<PendingBpmnProp> pending_bpmn_props_;
  /// Fact clauses reported as something else (not_a_fact): whether on a relationship, and the
  /// item's id and the fact's name joined by a line break.
  std::set<std::pair<bool, std::string>> not_facts_;
  /// The kinds the model's items are written with, once resolve_facts needs them (the model's
  /// elements no longer change there).
  std::optional<NameSet> kinds_in_use_;
  /// Whether a library the document uses declares facts (known_libraries_declare_facts).
  bool props_may_be_facts_ = false;
  const NameSet& kinds_in_use() {
    if (!kinds_in_use_) kinds_in_use_ = dd::kinds_in_use(result_.model);
    return *kinds_in_use_;
  }
  std::vector<PendingIn> pending_in_;
  std::vector<PendingCutShort> pending_cut_short_;
  /// The message names of the scenario being lowered, and the names its steps refer to.
  std::set<std::string, std::less<>> step_names_;
  // Names of messages refused with an error: a constraint on one gets no second error.
  std::set<std::string, std::less<>> refused_names_;
  std::vector<std::pair<std::string, Span>> step_refs_;
  // The participants a scenario's steps have named so far, and those destroyed, in step order.
  std::set<ElementId, std::less<>> seen_, destroyed_;
  // In a coregion's steps: its lifeline.
  std::optional<ElementId> coregion_on_;
  /// Scenarios, lowered once every element and relationship is in: their steps name elements.
  std::vector<Pending> scenarios_;
  /// Their ids, known from the start, so a reference to one says what it is.
  std::set<std::string, std::less<>> scenario_ids_;  // ordered: the hint names the same one everywhere
  /// The source's tokens, lexed when a syntax error needs them.
  std::optional<std::vector<Lexeme>> tokens_;
  /// What views look up in the model, gathered again only when elements were added. The sets
  /// view into the elements' ids and kinds, so they are first gathered only after the last
  /// replacement of an element (resolving `in`, `on` and facts, in `run`): a replaced element
  /// frees its strings. Lowering never removes or renames an element.
  struct ModelIndex {
    std::size_t for_size = static_cast<std::size_t>(-1);
    std::unordered_set<std::string_view> parents;  // ids of elements with children
    std::unordered_set<std::string_view> kinds;    // kinds some element has
  };
  ModelIndex index_;
  /// For check_idle_selectors: each element's children, every element, and the built-in
  /// libraries' kind bases, gathered once the views are read (the model no longer changes).
  std::optional<std::unordered_map<std::string_view, std::vector<const Element*>>> children_;
  std::vector<const Element*> all_elements_;
  std::optional<KindBaseResolver> kind_bases_;
  /// Where a name that can only be a library's is written with a dot (`-[nolib.x]->`), the old
  /// spelling: dotted_library_names reported it, and written reads it with a colon.
  std::set<std::uint32_t> dotted_library_names_;
  /// is_port's answers, for as many declared kinds as there were.
  std::unordered_map<std::string, bool, StringHash, std::equal_to<>> port_kinds_;
  std::size_t port_kinds_for_ = 0;
  /// The label of each `connector` in the view being lowered, by its hint's index.
  std::map<std::size_t, Span> connector_labels_;
  const ModelIndex& index() {
    const auto& elements = result_.model.elements;
    if (index_.for_size != elements.size()) {
      index_.parents.clear();
      index_.kinds.clear();
      for (const auto& e : elements) {
        // A port sits on its owner's edge: it does not give a view of the owner anything to show.
        if (e.parent && !is_port(e.kind)) index_.parents.insert(*e.parent);
        index_.kinds.insert(e.kind);
      }
      index_.for_size = elements.size();
    }
    return index_;
  }
  bool theme_known_ = false;  // the document's `theme` that counts is one lowering knows
  const Node* theme_clause_ = nullptr;  // and the clause that says it
  /// Fact values written in quotes where the kind takes a word, or the other way round, among
  /// others written as it takes them: by relationship or not, owner, fact and value index.
  std::set<std::tuple<bool, std::string, std::string, std::size_t>, std::less<>> misquoted_;
  /// Suggestions already worked out, by the unknown word (see `unknown_element`).
  std::map<std::string, std::optional<std::string>, std::less<>> near_style_key_;
  std::map<std::string, std::optional<std::string>, std::less<>> near_element_;
  static constexpr std::size_t kMaxElementSuggestions = 100;
  /// The warnings for bare kinds that are neither built in nor declared, by kind (unknown_kind).
  std::map<std::string, std::string, std::less<>> unknown_kind_messages_;
  /// Built-in libraries' element kinds (`er:entity`) as checked, by kind: what the library lacks,
  /// or nothing (check_library_kind).
  std::map<std::string, std::optional<library::KindMiss>, std::less<>> library_kinds_;
  /// Unknown kinds, where they are written, reported after the model is lowered.
  std::vector<std::pair<Span, std::string>> unknown_kinds_;
  /// Every element's id, and a nested element's own name, for `unknown_element`'s suggestions.
  std::vector<std::string> element_names_;
  std::size_t element_names_for_ = static_cast<std::size_t>(-1);
  /// The kinds or elements of `style` selectors, checked once the model is known.
  std::vector<const Node*> selector_kinds_;
  /// The kinds after `style relationship`, checked as relationship kinds once all are known.
  std::vector<const Node*> relationship_selector_kinds_;
  /// The kinds the rules of declared themes name, and what each rule styles.
  std::vector<std::pair<const Node*, StyleTarget>> theme_selector_kinds_;
  struct RuleShape {
    std::size_t rule;  // index into model.styles
    std::string shape;
    Span at;
  };
  std::vector<RuleShape> rule_shapes_;
  struct RuleSide {
    std::size_t rule;  // index into model.styles
    std::string value;
    Span at;
  };
  /// The `side` keys of rules that name an element or a kind.
  std::vector<RuleSide> rule_sides_;
};

}  // namespace

namespace {

/// Whether only spaces and tabs come before `at` on its line.
bool at_line_start(std::string_view source, std::size_t at) {
  for (std::size_t i = std::min(at, source.size()); i > 0; --i) {
    const char c = source[i - 1];
    if (c == '\n') return true;
    if (c != ' ' && c != '\t') return false;
  }
  return true;
}

/// `b person` or `b flow.task`, a fact clause at `clause_at` on a line of its own whose value is a
/// kind (ids never are): the error for a declaration missing its `=`, or nothing.
std::optional<std::string> missing_equals_message(std::string_view source, const Model& model, Span clause_at,
                                                  const NameSet* in_use) {
  const std::size_t from = std::min<std::size_t>(clause_at.from, source.size());
  if (!at_line_start(source, from)) return std::nullopt;
  const std::string_view clause = source.substr(from, std::min<std::size_t>(clause_at.to, source.size()) - from);
  const std::size_t gap = clause.find_first_of(" \t");
  if (gap == std::string_view::npos) return std::nullopt;
  const std::string_view name = clause.substr(0, gap);
  std::string_view value = clause.substr(gap);
  value.remove_prefix(std::min(value.find_first_not_of(" \t"), value.size()));
  if (value.empty() || value.front() == '"') return std::nullopt;
  // Ids are never kind names, so a kind cannot be a fact's value here.
  const std::size_t dot = value.find(':');
  const bool kind =
      (in_use ? is_kind_name(model, value, *in_use) : is_kind_name(model, value)) ||
      (dot != std::string_view::npos && model.libraries &&
       std::ranges::any_of(*model.libraries, [&](const LibraryUse& use) { return use.alias == value.substr(0, dot); }));
  if (!kind) return std::nullopt;
  return "A declaration starts with its name: " + std::string(name) + " = " + std::string(value) + " \"…\"";
}

}  // namespace

std::pair<Severity, std::string> fact_problem_message(std::string_view source, const Model& model, Span at,
                                                      const library::FactProblem& problem, const NameSet* in_use) {
  const Severity severity = problem.error ? Severity::Error : Severity::Warning;
  if (problem.value || !problem.statement) return std::pair{severity, problem.message};
  if (!at_line_start(source, at.from)) return std::pair{severity, problem.message};
  if (auto message = missing_equals_message(source, model, at, in_use)) return std::pair{Severity::Error, *message};
  return std::pair{severity,
                   problem.message + "; a statement on a line of its own starts with its name: name = kind \"…\""};
}

std::optional<Span> fact_clause_span(const ParseResult& parsed, std::string_view owner, bool relationship,
                                     std::size_t fact, std::optional<std::size_t> value) {
  const std::vector<ClauseSource>* clauses = nullptr;
  const Facts* facts = nullptr;
  const std::string id(owner);
  if (relationship) {
    auto it = parsed.source_map.relationships.find(id);
    const Relationship* r = parsed.model.relationships.find(id);
    if (it == parsed.source_map.relationships.end() || !r) return std::nullopt;
    clauses = &it->second.clauses;
    facts = &r->facts;
  } else {
    auto it = parsed.source_map.elements.find(id);
    const Element* e = parsed.model.elements.find(id);
    if (it == parsed.source_map.elements.end() || !e) return std::nullopt;
    clauses = &it->second.clauses;
    facts = &e->facts;
  }
  if (fact >= facts->size()) return std::nullopt;
  const std::string& name = (*facts)[fact].name;
  std::size_t wanted = value.value_or(0);
  for (const auto& clause : *clauses) {
    if (clause.kind != ClauseSource::Kind::Fact || clause.key != name) continue;
    if (wanted-- == 0) return clause.span;
  }
  return std::nullopt;
}

std::optional<Span> reference_span(const ParseResult& parsed, const library::UnknownReference& u) {
  const SourceMap& map = parsed.source_map;
  if (!u.declared_kind.empty()) {  // a `kind` declaration: at its base or its shape
    const auto& kinds = parsed.model.kinds;
    for (std::size_t i = 0; i < kinds.size() && i < map.kinds.size(); ++i)
      if (kinds[i].name == u.declared_kind) {
        const KindSource& src = map.kinds[i];
        return (u.kind ? src.base : src.shape).value_or(src.name);
      }
    return std::nullopt;
  }
  // A repeated `shape` is the last one written, as lowering keeps it.
  if (u.style_rule) {  // the kind its selector names, or its `shape` entry
    const StyleSource* block = map.style(u.theme, *u.style_rule);
    if (!block) return std::nullopt;
    if (u.kind) return block->kind.value_or(block->selector);
    for (const auto& entry : std::views::reverse(block->entries))
      if (entry.key == "shape") return entry.span;
    return block->decl;
  }
  if (u.relationship) {  // the arrow, which holds the kind
    auto r = map.relationships.find(u.element);
    return r == map.relationships.end() ? std::nullopt : std::optional<Span>(r->second.arrow);
  }
  auto e = map.elements.find(u.element);
  if (e == map.elements.end()) return std::nullopt;
  if (u.kind) return e->second.kind;
  for (const auto& clause : std::views::reverse(e->second.clauses))
    if (clause.kind == ClauseSource::Kind::Shape) return clause.span;
  return e->second.decl;
}

bool reported_by_parse(const ParseResult& parsed, const library::UnknownReference& u) {
  if (!u.kind || u.relationship || u.style_rule) return false;
  const std::optional<Span> at = reference_span(parsed, u);
  if (!at) return false;
  // Sorted by position: only the diagnostics that start where `u` is written.
  const auto& all = parsed.diagnostics;
  auto it = std::ranges::lower_bound(all, at->from, {}, [](const Diagnostic& d) { return d.span.from; });
  std::optional<std::string> message;  // only once a diagnostic starts there
  for (; it != all.end() && it->span.from == at->from; ++it) {
    if (it->span != *at) continue;
    if (!message) message = u.message();
    if (it->message == *message) return true;
  }
  return false;
}

ParseResult parse(std::string_view source) { return Lowering(source, {}).run(); }
ParseResult parse(std::string_view source, const ParseOptions& options) { return Lowering(source, options).run(); }

ParseResult parse(std::string_view source, const OptionsForUses& options_for) {
  Lowering lowering(source, {});
  lowering.ask_options(options_for);
  return lowering.run();
}

}  // namespace dd::dsl
