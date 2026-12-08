// Port of packages/import/src/mermaid.ts. The regular expressions are the TypeScript ones without
// their leading `^` (see match_start), run by std::regex in its ECMAScript grammar.

#include <map>
#include <memory>
#include <regex>
#include <set>
#include <string_view>
#include <utility>

#include "diadraw/base/text.hpp"
#include "diadraw/io/import.hpp"

namespace dd::io {

namespace {

struct ShapeSpec {
  std::string_view open, close, kind, shape;
};

/// Node shapes, longest delimiters first so `([` wins over `(`.
constexpr ShapeSpec kShapes[] = {
    {"([", "])", "start", "stadium"},       {"[(", ")]", "database", ""},      {"[[", "]]", "process", ""},
    {"((", "))", "process", "circle"},      {"{{", "}}", "process", "hexagon"}, {"[/", "/]", "process", "parallelogram"},
    {"[\\", "\\]", "process", "parallelogram"}, {">", "]", "process", "flag"}, {"[", "]", "process", ""},
    {"(", ")", "process", ""},              {"{", "}", "decision", ""},
};

struct NodeRef {
  std::string id;
  std::optional<std::string> label, kind, shape;
};

struct Link {
  /// A dotted link (`-.->`), read as an asynchronous flow.
  bool dotted = false;
  bool arrow = false;
  bool both = false;
  std::optional<std::string> label;
};

// Every pattern below is anchored at the start of the text it reads. std::regex_search would still
// try each later position and fail there, which made a line's work grow with the square of its
// length (a long chain of links on one line); match_continuous tries the start only. The rest of
// a line is passed on as a view into it, so the matches and views below point into `line`.

using SvMatch = std::match_results<std::string_view::const_iterator>;

bool match_start(std::string_view text, SvMatch& m, const std::regex& re) {
  return std::regex_search(text.begin(), text.end(), m, re, std::regex_constants::match_continuous);
}
// A match points into its text: matching a temporary string would leave it dangling.
bool match_start(std::string&&, SvMatch&, const std::regex&) = delete;

/// A group of a match, without a copy.
std::string_view view(const std::sub_match<std::string_view::const_iterator>& g) {
  if (!g.matched) return {};
  return {std::to_address(g.first), static_cast<std::size_t>(g.length())};
}

std::string_view trim_start(std::string_view s) {
  std::string_view t = js_trim(s);
  // js_trim also trims the end; keep the end as it was.
  return s.substr(static_cast<std::size_t>(t.data() - s.data()));
}

std::string_view strip_class(std::string_view rest) {
  static const std::regex re(":::[\\w-]+");
  SvMatch m;
  if (match_start(rest, m, re)) rest.remove_prefix(static_cast<std::size_t>(m.length(0)));
  return rest;
}

/// Reads `A`, `A[Label]`, `A{Label}` … at the start of `text`.
std::optional<std::pair<NodeRef, std::string_view>> read_node(std::string_view text) {
  static const std::regex id_re("[A-Za-z0-9_]\\w*");
  SvMatch m;
  if (!match_start(text, m, id_re)) return std::nullopt;
  std::string id = m.str(0);
  std::string_view rest = text.substr(id.size());
  for (const auto& s : kShapes) {
    if (!rest.starts_with(s.open)) continue;
    auto end = rest.find(s.close, s.open.size());
    if (end == std::string_view::npos) continue;
    std::string_view label = js_trim(rest.substr(s.open.size(), end - s.open.size()));
    if (label.size() >= 1 && label.front() == '"' && label.back() == '"')
      label = label.size() >= 2 ? label.substr(1, label.size() - 2) : std::string_view();
    rest = rest.substr(end + s.close.size());
    NodeRef node{std::move(id), plain_text(label), std::string(s.kind), std::nullopt};
    if (!s.shape.empty()) node.shape = std::string(s.shape);
    return std::pair{std::move(node), strip_class(rest)};
  }
  return std::pair{NodeRef{std::move(id), std::nullopt, std::nullopt, std::nullopt}, strip_class(rest)};
}

bool arrowish(std::string_view op) { return op.find_first_of(">ox") != std::string_view::npos; }

/// Reads a link operator such as `-->`, `-.->`, `==>`, `-- text -->` or `-->|text|`.
std::optional<std::pair<Link, std::string_view>> read_link(std::string_view text) {
  static const std::regex inline_re(
      "(<?)(--|-\\.|==)\\s+([^-.=>][^>]*?)\\s+(-->|--o|--x|---|\\.->|\\.-|==>|===)");
  static const std::regex plain_re("(<?)(-{2,}>|-{3,}|-\\.+->|-\\.+-|={2,}>|={3,}|--o|--x)");
  static const std::regex pipe_re("\\s*\\|([^|]*)\\|");
  std::string_view t = trim_start(text);
  SvMatch m;
  Link link;
  std::string_view rest;
  if (match_start(t, m, inline_re)) {
    link.dotted = view(m[2]).find('.') != std::string_view::npos || view(m[4]).find('.') != std::string_view::npos;
    link.arrow = arrowish(view(m[4]));
    link.both = view(m[1]) == "<";
    link.label = plain_text(m[3].str());
    rest = t.substr(static_cast<std::size_t>(m.length(0)));
  } else if (match_start(t, m, plain_re)) {
    std::string_view op = view(m[2]);
    link.dotted = op.find('.') != std::string_view::npos;
    link.arrow = arrowish(op);
    link.both = view(m[1]) == "<";
    rest = t.substr(static_cast<std::size_t>(m.length(0)));
  } else {
    return std::nullopt;
  }
  if (match_start(rest, m, pipe_re)) {
    link.label = plain_text(m[1].str());
    rest = rest.substr(static_cast<std::size_t>(m.length(0)));
  }
  return std::pair{std::move(link), rest};
}

/// Reads `A & B & C`.
std::optional<std::pair<std::vector<NodeRef>, std::string_view>> read_group(std::string_view text) {
  std::vector<NodeRef> nodes;
  std::string_view rest = trim_start(text);
  while (true) {
    auto r = read_node(rest);
    if (!r) {
      if (nodes.empty()) return std::nullopt;
      return std::pair{std::move(nodes), rest};
    }
    nodes.push_back(std::move(r->first));
    rest = trim_start(r->second);
    if (rest.empty() || rest.front() != '&') return std::pair{std::move(nodes), rest};
    rest = trim_start(rest.substr(1));
  }
}

std::vector<std::string> split_lines(std::string_view s) {
  std::vector<std::string> out;
  std::size_t start = 0;
  while (true) {
    auto nl = s.find('\n', start);
    std::string_view line = s.substr(start, nl == std::string_view::npos ? std::string_view::npos : nl - start);
    if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
    out.emplace_back(line);
    if (nl == std::string_view::npos) break;
    start = nl + 1;
  }
  return out;
}

}  // namespace

ImportResult import_mermaid(std::string_view source) {
  static const std::map<std::string, Direction> kDirections{
      {"TD", Direction::Down}, {"TB", Direction::Down}, {"BT", Direction::Up}, {"LR", Direction::Right}, {"RL", Direction::Left}};
  static const std::regex head_re("(flowchart|graph)\\b\\s*(\\w+)?");
  static const std::regex sub_re("subgraph\\s+(?:([\\w-]+)\\s*\\[\\s*\"?([^\\]\"]*)\"?\\s*\\]|\"([^\"]*)\"|(.+))$");
  static const std::regex dir_re("direction\\s+(\\w+)$");
  static const std::regex style_re("(classDef|class|style|linkStyle|click|accTitle|accDescr)\\b");

  ModelBuilder b;
  Direction direction = Direction::Down;
  std::vector<GroupId> groups;
  std::map<std::string, NodeRef> nodes;
  std::vector<std::string> order;
  struct LinkAt {
    std::string from, to;
    Link link;
    int line;
  };
  std::vector<LinkAt> links;
  std::map<std::string, GroupId> group_of;
  bool header = false;

  auto lines = split_lines(source);
  for (std::size_t i = 0; i < lines.size(); ++i) {
    const int line_no = static_cast<int>(i) + 1;
    std::string line = lines[i];
    if (auto pct = line.find("%%"); pct != std::string::npos) line.erase(pct);
    line = std::string(js_trim(line));
    if (!line.empty() && line.back() == ';') line.pop_back();
    if (line.empty()) continue;
    SvMatch m;
    if (match_start(line, m, head_re)) {
      header = true;
      if (m[2].matched) {
        std::string d = m[2].str();
        for (auto& c : d) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        if (auto it = kDirections.find(d); it != kDirections.end()) direction = it->second;
      }
      continue;
    }
    if (!header) {
      b.drop("Not a flowchart line: " + line, line_no);
      continue;
    }
    if (match_start(line, m, sub_re)) {
      std::string name = m[2].matched ? m[2].str() : m[3].matched ? m[3].str() : m[4].matched ? m[4].str() : m[1].matched ? m[1].str() : "Group";
      name = std::string(js_trim(name));
      groups.push_back(b.add_group(name, groups.empty() ? std::nullopt : std::optional<GroupId>(groups.back())));
      continue;
    }
    if (line == "end") {
      if (groups.empty())
        b.drop("Unmatched \"end\"", line_no);
      else
        groups.pop_back();
      continue;
    }
    if (match_start(line, m, dir_re)) {
      b.drop("Per-subgraph direction is not supported; using the chart direction", line_no);
      continue;
    }
    if (match_start(line, m, style_re)) {
      auto space = line.find_first_of(" \t\n\r\f\v");
      b.drop("Styling and interaction are not imported: " + line.substr(0, space), line_no);
      continue;
    }

    // A statement: group (link group)*
    auto first = read_group(line);
    if (!first) {
      b.drop("Could not read: " + line, line_no);
      continue;
    }
    auto remember = [&](const NodeRef& n) {
      auto known = nodes.find(n.id);
      if (known == nodes.end()) order.push_back(n.id);
      if (known == nodes.end()) {
        nodes[n.id] = n;
      } else if (n.label) {
        // { ...known, ...n }: fields n has replace those of known.
        NodeRef& k = known->second;
        k.label = n.label;
        if (n.kind) k.kind = n.kind;
        if (n.shape) k.shape = n.shape;
      }
      if (!groups.empty() && !group_of.count(n.id)) group_of[n.id] = groups.back();
    };
    for (const auto& n : first->first) remember(n);
    std::string_view rest = first->second;
    while (!js_trim(rest).empty()) {
      auto l = read_link(rest);
      auto next = l ? read_group(l->second) : std::nullopt;
      if (!l || !next) {
        b.drop("Could not read the rest of the line: " + std::string(js_trim(rest)), line_no);
        break;
      }
      for (const auto& n : next->first) remember(n);
      for (const auto& from : first->first)
        for (const auto& to : next->first) links.push_back({from.id, to.id, l->first, line_no});
      first = next;
      rest = next->second;
    }
  }

  if (!header) b.drop("No \"flowchart\" or \"graph\" header; nothing imported");

  // Stadium nodes read as start or end depending on where links go.
  std::set<std::string> incoming, outgoing;
  for (const auto& l : links) {
    incoming.insert(l.to);
    outgoing.insert(l.from);
  }
  for (const auto& id : order) {
    const NodeRef& n = nodes.at(id);
    std::string kind = n.kind.value_or("process");
    if (n.shape == std::optional<std::string>("stadium"))
      kind = !incoming.count(id) ? "start" : !outgoing.count(id) ? "end" : "process";
    ElementInit init;
    init.kind = kind;
    init.name = n.label && !n.label->empty() ? *n.label : id;
    if (n.shape && !n.shape->empty() && *n.shape != "stadium") init.shape = n.shape;
    if (auto g = group_of.find(id); g != group_of.end()) init.group = g->second;
    b.add_element(id, std::move(init));
  }
  bool undirected = false;
  for (const auto& l : links) {
    if (!l.link.arrow) undirected = true;
    RelationshipInit init;
    if (l.link.dotted) init.kind = std::string(kAsyncKind);
    init.bidirectional = l.link.both;
    if (l.link.label && !l.link.label->empty()) init.label = l.link.label;
    b.add_relationship(l.from, l.to, std::move(init), l.line);
  }
  if (undirected) b.note("Links without arrowheads were imported as directed relationships");
  ViewInit view;
  view.direction = direction;
  b.add_view("main", std::move(view));
  return b.result();
}

}  // namespace dd::io
