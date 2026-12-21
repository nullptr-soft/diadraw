#include "host/document.hpp"

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <iterator>
#include <map>
#include <memory>
#include <mutex>
#include <tuple>
#include <utility>

#include "diadraw/base/text.hpp"
#include "diadraw/dsl/format.hpp"
#include "diadraw/dsl/names.hpp"
#include "diadraw/dsl/patch.hpp"
#include "diadraw/dsl/print.hpp"
#include "diadraw/export/export.hpp"
#include "diadraw/io/bpmn.hpp"
#include "diadraw/io/drawio.hpp"
#include "diadraw/io/import.hpp"
#include "diadraw/library/builtin.hpp"
#include "diadraw/library/library.hpp"
#include "diadraw/model/views.hpp"
#include "diadraw/render/svg.hpp"
#include "host/diagram.hpp"
#include "host/field_editors.hpp"
#include "host/libraries.hpp"
#include "host/styles.hpp"
#include "ascii.hpp"

namespace dd::host {

namespace {

/// `1 error`, `2 errors`: a count and its noun, as the status line and the web app write it.
std::string counted(std::size_t n, std::string_view noun) {
  std::string out = std::to_string(n) + " ";
  out += noun;
  if (n != 1) out += 's';
  return out;
}

std::string trimmed(std::string_view s) {
  auto space = [](char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; };
  while (!s.empty() && space(s.front())) s.remove_prefix(1);
  while (!s.empty() && space(s.back())) s.remove_suffix(1);
  return std::string(s);
}

std::optional<std::string> optional_text(std::string_view s) {
  std::string t = trimmed(s);
  if (t.empty()) return std::nullopt;
  return t;
}

/// Splits on `separator`, trimming each part and dropping empty ones.
std::vector<std::string> split_trimmed(std::string_view s, char separator) {
  std::vector<std::string> out;
  std::size_t start = 0;
  while (start <= s.size()) {
    auto end = s.find(separator, start);
    if (end == std::string_view::npos) end = s.size();
    std::string part = trimmed(s.substr(start, end - start));
    if (!part.empty()) out.push_back(std::move(part));
    start = end + 1;
  }
  return out;
}

std::string joined(const std::vector<std::string>& parts, std::string_view separator) {
  std::string out;
  for (std::size_t i = 0; i < parts.size(); ++i) {
    if (i > 0) out += separator;
    out += parts[i];
  }
  return out;
}

std::string tags_text(const std::vector<std::string>& tags) { return joined(tags, ", "); }

/// One per line, as an end's Qualifiers field shows them.
std::string lines_text(const std::vector<std::string>& lines) { return joined(lines, "\n"); }

std::string props_text(const Properties& properties) {
  std::string out;
  for (const auto& [k, v] : properties) out += (out.empty() ? "" : "\n") + k + "=" + v;
  return out;
}

/// One `key=value` per line; a line without `=` is a key with an empty value.
Properties props_from_text(std::string_view text) {
  Properties props;
  for (const auto& line : split_trimmed(text, '\n')) {
    auto eq = line.find('=');
    std::string key = trimmed(std::string_view(line).substr(0, eq));
    if (key.empty()) continue;
    props.set(key, eq == std::string::npos ? "" : trimmed(std::string_view(line).substr(eq + 1)));
  }
  return props;
}

/// One `name value` clause per line, as print_fact writes it without a model: a text in quotes,
/// an element by its full id.
std::string facts_text(const Facts& facts) {
  std::string out;
  for (const auto& fact : facts)
    for (const auto& value : fact.values) {
      std::string clause = dsl::print_fact(Fact{fact.name, {value}, fact.value_kind});
      if (!out.empty()) out += '\n';
      out += std::string_view(clause).substr(1);  // print_fact starts each clause with a blank
    }
  return out;
}

/// The Facts field read back. A value in quotes is a text; another keeps what the item's fact of
/// that name was (an element stays an element), else it is a word. Lines of the same name add
/// values to one fact; a line without a value is left out (problems() reports it).
Facts facts_from_text(std::string_view text, const Facts& before) {
  Facts out;
  for (const auto& line : split_trimmed(text, '\n')) {
    const auto [stated, written] = detail::fact_line(line);
    std::string name(stated);
    std::string value(written);
    if (value.empty()) continue;
    FactValueKind kind = FactValueKind::Word;
    if (value.size() >= 2 && value.front() == '"' && value.back() == '"') {
      value = dsl::unquote(value);
      kind = FactValueKind::Text;
    } else if (const Fact* old = find_fact(before, name); old && old->value_kind == FactValueKind::Element) {
      kind = FactValueKind::Element;
    }
    Fact* fact = find_fact(out, name);
    if (!fact) fact = &out.emplace_back(Fact{name, {}, kind});
    // One kind to a fact: a text among words makes them all texts, which the check reports.
    if (kind == FactValueKind::Text) fact->value_kind = kind;
    fact->values.push_back(std::move(value));
  }
  return out;
}

/// The problems of a Facts field: a line without a value, and what the item's kind says of its
/// facts.
template <class Item>
std::vector<editor::FieldProblem> facts_problems(std::string_view text, const Model& model, const Item& edited,
                                                 const library::LibrarySet& set) {
  std::vector<editor::FieldProblem> out;
  for (const auto& line : split_trimmed(text, '\n'))
    if (auto [name, value] = detail::fact_line(line); value.empty()) {
      const std::string fact(name);
      out.push_back({"facts", "Give \"" + fact + "\" a value: " + fact + " value"});
    }
  for (auto& p : library::edited_fact_problems(model, edited, set)) out.push_back({"facts", std::move(p.message)});
  return out;
}

void apply_style(std::optional<Style>& style, std::string_view field) {
  std::string text = trimmed(field);
  // `style ""` still marks an item as styled; an empty field keeps that as it was.
  if (text.empty()) {
    if (style && !style->empty()) style.reset();
  } else {
    style = dsl::parse_style_text(text);
  }
}

/// What an item's own style block says, as the Shape and Style fields show it: the `shape` key
/// and the other keys as `k=v;…`.
std::pair<std::string, std::string> own_look(const Model& model, std::string_view id) {
  auto own = host::own_style(model, id);
  if (!own) return {};
  const Style& style = model.styles[*own].style;
  Style rest;
  for (const auto& [k, v] : style)
    if (k != "shape") rest.set(k, v);
  const std::string* shape = style.find("shape");
  return {shape ? *shape : "", rest.empty() ? "" : dsl::print_style_text(rest)};
}

/// The own block the Shape and Style fields ask for: `shape` first, then the typed keys.
Style wanted_look(std::string_view shape, std::string_view style) {
  Style out;
  if (std::string s = trimmed(shape); !s.empty()) out.set("shape", s);
  if (std::string s = trimmed(style); !s.empty())
    for (const auto& [k, v] : dsl::parse_style_text(s)) out.set(k, v);
  return out;
}

/// An end's Navigable field: `navigable`, `not navigable`, or empty when the end does not say.
std::string navigable_text(std::optional<bool> navigable) {
  if (!navigable) return "";
  return *navigable ? "navigable" : "not navigable";
}

/// The other way: nothing for a value the field does not offer (the end then stays as it was).
std::optional<std::optional<bool>> navigable_value(std::string_view text) {
  std::string t = trimmed(text);
  if (t.empty()) return std::make_optional(std::optional<bool>{});
  if (t == "navigable") return std::make_optional(std::optional<bool>{true});
  if (t == "not navigable") return std::make_optional(std::optional<bool>{false});
  return std::nullopt;
}

/// An end's Aggregation field: `shared`, `composite`, or empty for none.
std::string aggregation_text(Aggregation aggregation) {
  switch (aggregation) {
    case Aggregation::Shared: return "shared";
    case Aggregation::Composite: return "composite";
    case Aggregation::None: break;
  }
  return "";
}

/// The other way: nothing for a value the field does not offer (the end then stays as it was).
std::optional<Aggregation> aggregation_value(std::string_view text) {
  std::string t = trimmed(text);
  if (t.empty()) return Aggregation::None;
  if (t == "shared") return Aggregation::Shared;
  if (t == "composite") return Aggregation::Composite;
  return std::nullopt;
}

/// An end's Owned field: `owned`, or empty when the end does not say it.
std::string owned_text(bool owned) { return owned ? "owned" : ""; }

/// The other way: nothing for a value the field does not offer (the end then stays as it was).
std::optional<bool> owned_value(std::string_view text) {
  std::string t = trimmed(text);
  if (t.empty()) return false;
  if (t == "owned") return true;
  return std::nullopt;
}

}  // namespace

std::string arrow_of(const Relationship& relationship) {
  return relationship.bidirectional ? "<->" : "->";
}

std::string written_arrow(const RelationshipFields& fields) {
  Relationship r;
  r.bidirectional = trimmed(fields.arrow) == "<->";
  r.kind = optional_text(fields.kind);
  return dsl::print_arrow(r);
}

RelationshipFields fields_of(const Relationship& relationship) {
  RelationshipFields f;
  f.id = relationship.id;
  f.source = dsl::print_endpoint(relationship.source);
  f.target = dsl::print_endpoint(relationship.target);
  if (dsl::is_identifier(relationship.id)) f.name = relationship.id;
  f.label = relationship.label.value_or("");
  f.classifiers = tags_text(relationship.classifiers);
  f.arrow = arrow_of(relationship);
  f.kind = relationship.kind.value_or("");
  f.tags = tags_text(relationship.tags);
  if (relationship.style) f.style = dsl::print_style_text(*relationship.style);
  f.props = props_text(relationship.properties);
  auto end_fields = [](const RelationshipEnd& end, std::string& role, std::string& multiplicity,
                       std::string& navigable, std::string& aggregation, std::string& owned,
                       std::string& qualifiers) {
    role = end.role.value_or("");
    multiplicity = end.multiplicity.value_or("");
    navigable = navigable_text(end.navigable);
    aggregation = aggregation_text(end.aggregation);
    owned = owned_text(end.owned);
    qualifiers = lines_text(end.qualifiers);
  };
  end_fields(relationship.source_end, f.source_role, f.source_multiplicity, f.source_navigable,
             f.source_aggregation, f.source_owned, f.source_qualifiers);
  end_fields(relationship.target_end, f.target_role, f.target_multiplicity, f.target_navigable,
             f.target_aggregation, f.target_owned, f.target_qualifiers);
  f.in = tags_text(relationship.member_of);
  f.facts = facts_text(relationship.facts);
  return f;
}

Relationship apply_fields(Relationship relationship, const RelationshipFields& fields) {
  relationship.label = optional_text(fields.label);
  // fields_of joined the list with ", ", and a shell may give it back trimmed and without repeats:
  // a field left as it was keeps the list as written, a classifier with a comma in it whole.
  if (split_tags(fields.classifiers) != split_tags(tags_text(relationship.classifiers)))
    relationship.classifiers = split_trimmed(fields.classifiers, ',');
  std::string arrow = trimmed(fields.arrow);
  if (arrow == "->" || arrow == "<->") relationship.bidirectional = arrow == "<->";
  relationship.kind = optional_text(fields.kind);
  relationship.tags = split_trimmed(fields.tags, ',');
  apply_style(relationship.style, fields.style);
  relationship.properties = props_from_text(fields.props);
  // A field left as it was keeps its end as written, blanks and all; a choice field set to
  // something it does not offer is left as it was.
  auto apply_end = [](RelationshipEnd& end, const std::string& role, const std::string& multiplicity,
                      const std::string& navigable, const std::string& aggregation, const std::string& owned,
                      const std::string& qualifiers) {
    if (role != end.role.value_or("")) end.role = optional_text(role);
    if (multiplicity != end.multiplicity.value_or("")) end.multiplicity = optional_text(multiplicity);
    if (navigable != navigable_text(end.navigable)) {
      if (auto value = navigable_value(navigable)) end.navigable = *value;
    }
    if (aggregation != aggregation_text(end.aggregation)) {
      if (auto value = aggregation_value(aggregation)) end.aggregation = *value;
    }
    if (owned != owned_text(end.owned)) {
      if (auto value = owned_value(owned)) end.owned = *value;
    }
    if (qualifiers != lines_text(end.qualifiers)) end.qualifiers = split_trimmed(qualifiers, '\n');
  };
  apply_end(relationship.source_end, fields.source_role, fields.source_multiplicity, fields.source_navigable,
            fields.source_aggregation, fields.source_owned, fields.source_qualifiers);
  apply_end(relationship.target_end, fields.target_role, fields.target_multiplicity, fields.target_navigable,
            fields.target_aggregation, fields.target_owned, fields.target_qualifiers);
  // A field left as it was keeps the groups as written, a group named twice included.
  if (fields.in != tags_text(relationship.member_of)) relationship.member_of = split_trimmed(fields.in, ',');
  // A field left as it was keeps the facts as written.
  if (fields.facts != facts_text(relationship.facts)) relationship.facts = facts_from_text(fields.facts, relationship.facts);
  return relationship;
}

std::string compartments_text(const std::vector<Compartment>& compartments) {
  std::string out;
  for (const auto& c : compartments)
    for (const auto& line : c.lines) {
      if (!out.empty()) out += '\n';
      out += c.name;
      out += ' ';
      out += line;
    }
  return out;
}

std::vector<Compartment> compartments_from_text(std::string_view text) {
  Element lines;
  for (const auto& written : split_trimmed(std::string(text), '\n')) {
    // The word, then the line's text after the blanks that follow it.
    auto end = std::find_if(written.begin(), written.end(), [](char c) { return c == ' ' || c == '\t'; });
    std::string word(written.begin(), end);
    add_compartment_line(lines, word, trimmed(std::string(end, written.end())));
  }
  return std::move(lines.compartments);
}

ElementFields fields_of(const Element& element) {
  ElementFields f;
  f.id = element.id;
  f.local_id = dsl::local_name(element);
  f.kind = element.kind;
  f.name = element.name;
  f.classifiers = tags_text(element.classifiers);
  f.shape = element.shape.value_or("");
  f.description = element.description.value_or("");
  f.tags = tags_text(element.tags);
  if (element.style) f.style = dsl::print_style_text(*element.style);
  f.props = props_text(element.properties);
  f.compartments = compartments_text(element.compartments);
  // `on` names an element, or a line (a UML association class on its association).
  f.on = element.on ? *element.on : element.on_relationship.value_or("");
  f.in = tags_text(element.member_of);
  f.facts = facts_text(element.facts);
  return f;
}

Element apply_fields(Element element, const ElementFields& fields, const Model* model) {
  element.kind = trimmed(fields.kind);
  // An emptied name falls back to the identifier, as the DSL does without a label.
  std::string name = trimmed(fields.name);
  element.name = name.empty() ? dsl::local_name(element) : name;
  if (split_tags(fields.classifiers) != split_tags(tags_text(element.classifiers)))  // as above
    element.classifiers = split_trimmed(fields.classifiers, ',');
  element.shape = optional_text(fields.shape);
  element.description = optional_text(fields.description);
  element.tags = split_trimmed(fields.tags, ',');
  apply_style(element.style, fields.style);
  element.properties = props_from_text(fields.props);
  // A field left as it was keeps the lines as written: an empty one, one with blanks around it or
  // a line break in it.
  if (fields.compartments != compartments_text(element.compartments))
    element.compartments = compartments_from_text(fields.compartments);
  // An `on` left as it was stays as it was; an edited one names an element, or else a line, as
  // the DSL reads it.
  const std::string was = element.on ? *element.on : element.on_relationship.value_or("");
  if (std::optional<std::string> on = optional_text(fields.on); on.value_or("") != was) {
    element.on.reset();
    element.on_relationship.reset();
    if (on && model && is_line_name(*on) && !model->elements.contains(*on) && model->relationships.contains(*on))
      element.on_relationship = std::move(on);
    else
      element.on = std::move(on);
  }
  if (fields.in != tags_text(element.member_of)) element.member_of = split_trimmed(fields.in, ',');  // as above
  if (fields.facts != facts_text(element.facts)) element.facts = facts_from_text(fields.facts, element.facts);  // as above
  return element;
}

Result<Imported> import_file(const std::string& path, bool keep_drawio_properties) {
  auto bytes = read_file(path);
  std::string name = path_utf8(utf8_path(path).filename());
  if (!bytes) return Error{"Cannot read " + name};
  auto format = io::detect_format(path, *bytes);
  if (!format) return Error{"Cannot tell the format of " + name};
  auto result = import_text(*bytes, *format, path, true, keep_drawio_properties);
  if (!result) return result.error();
  Imported out{print_imported(result->model), ""};
  std::size_t dropped = result->report.dropped.size();
  if (dropped || !result->report.notes.empty()) {
    out.report = "Imported " + name + ": " + std::to_string(dropped) + " item" + (dropped == 1 ? "" : "s") +
                 " not carried over";
    if (!result->report.notes.empty()) out.report += " · " + result->report.notes[0];
  }
  return out;
}

namespace {

/// A built-in library whose kinds Add offers, under its group's name. A new `use` of it is
/// library::new_library_use's.
struct AddLibrary {
  std::string_view name;
  std::string_view group;
};
constexpr AddLibrary kAddLibraries[] = {
    {"flowchart", "Flowchart"}, {"uml", "UML"}, {"er", "ER"}, {"c4", "C4"}, {"gcp", "Google Cloud"},
    {"aws", "AWS"}};

const AddLibrary* add_library(std::string_view name) {
  for (const auto& l : kAddLibraries)
    if (l.name == name) return &l;
  return nullptr;
}

}  // namespace

const std::vector<AddChoice>& add_choices() {
  static const std::vector<AddChoice> choices = [] {
    std::vector<AddChoice> out;
    for (const char* k : {"process", "decision", "start", "end", "person", "system", "container", "component",
                          "database", "queue", "note"})
      out.push_back({k, k, "", ""});
    for (const auto& l : kAddLibraries) {
      // From the table of the library's kinds: opening the Add panel parses no library.
      const auto kinds = library::builtin_kind_infos(l.name);
      // One section per category, in the order the categories first come in the manifest, so a
      // category whose kinds are written apart (uml's `initial` and its `merge`) is one section.
      const std::size_t first = out.size();
      for (const auto& kind : kinds)
        out.push_back({std::string(l.name).append(":").append(kind.id),
                       std::string(kind.label.empty() ? kind.id : kind.label), std::string(l.group),
                       std::string(kind.category)});
      std::vector<std::string> sections;
      for (auto it = out.begin() + static_cast<std::ptrdiff_t>(first); it != out.end(); ++it)
        if (std::ranges::find(sections, it->section) == sections.end()) sections.push_back(it->section);
      std::ranges::stable_sort(out.begin() + static_cast<std::ptrdiff_t>(first), out.end(), {},
                               [&](const AddChoice& c) { return std::ranges::find(sections, c.section) - sections.begin(); });
    }
    return out;
  }();
  return choices;
}

bool is_add_choice(std::string_view value) {
  const auto& all = add_choices();
  return std::any_of(all.begin(), all.end(), [&](const AddChoice& c) { return c.value == value; });
}

namespace {

/// Whether `text` holds `query`, ASCII letter case aside; `query` is lowercase already.
bool holds_lowercase(std::string_view text, std::string_view query) {
  return query.empty() || !std::ranges::search(text, query, {}, ascii_lower).empty();
}

/// The id of the one element an Add icon's document declares.
constexpr std::string_view kIconElement = "icon";

/// An Add icon's document: one element of the entry's kind named `name` (`icon = process ""`),
/// with the `use` line a library's kind needs.
std::optional<std::string> icon_source(std::string_view value, std::string_view name) {
  if (!is_add_choice(value)) return std::nullopt;
  std::string head, kind(value);
  if (auto colon = value.find(':'); colon != std::string_view::npos) {
    LibraryUse use = library::new_library_use(Model{}, value.substr(0, colon));
    head = dsl::print_use(use) + "\n";
    kind = use.alias + ':' + std::string(value.substr(colon + 1));
  }
  return head + "model {\n  " + std::string(kIconElement) + " = " + kind + " " + dsl::quote(name) + "\n}\n";
}

/// An Add icon at the size its kind is laid out: the element alone (no background), with the page
/// its box and a little room for the outline's stroke. Nothing when it draws nothing.
std::optional<draw::DisplayList> lay_out_icon(std::string_view value, std::string_view name) {
  auto source = icon_source(value, name);
  if (!source) return std::nullopt;
  Document doc(*source, "");
  auto refreshed = doc.refresh();
  if (!refreshed.render) return std::nullopt;
  const Box* box = refreshed.render->geometry.nodes.find(std::string(kIconElement));
  auto svg = doc.svg();
  if (!box || !svg) return std::nullopt;
  auto list = draw::display_list_from_svg(*svg);
  if (!list) return std::nullopt;
  // The renderer paints the page's background first, a rect that belongs to no diagram item.
  std::erase_if(list->items, [](const draw::Item& i) {
    return i.kind == draw::Item::Path && i.owner.empty() && i.paint.fill;
  });
  if (std::ranges::none_of(list->items, [](const draw::Item& i) {
        return i.kind == draw::Item::Path || i.kind == draw::Item::Label;
      }))
    return std::nullopt;
  constexpr double kRoom = 2;
  list->root = draw::Matrix::translate(kRoom - box->x, kRoom - box->y);
  list->width = box->width + 2 * kRoom;
  list->height = box->height + 2 * kRoom;
  return list;
}

/// An Add icon: the element unnamed, or named after its entry when a kind draws only its name (a
/// generalization set's text, an attribute's row).
std::optional<draw::DisplayList> lay_out_icon(std::string_view value) {
  if (auto icon = lay_out_icon(value, "")) return icon;
  const auto& all = add_choices();
  auto it = std::ranges::find(all, value, &AddChoice::value);
  return it == all.end() ? std::nullopt : lay_out_icon(value, it->label);
}

}  // namespace

std::string add_choice_heading(const AddChoice& choice) {
  if (choice.group.empty()) return "Basic";
  return choice.section.empty() ? choice.group : choice.group + " · " + choice.section;
}

bool add_choice_matches(const AddChoice& choice, std::string_view query) {
  std::string lower(detail::trim_ascii(query));
  std::ranges::transform(lower, lower.begin(), ascii_lower);
  return holds_lowercase(choice.label, lower) || holds_lowercase(choice.value, lower) ||
         holds_lowercase(add_choice_heading(choice), lower);
}

std::shared_ptr<const draw::DisplayList> add_choice_icon(std::string_view value, double size) {
  if (size <= 0 || !is_add_choice(value)) return nullptr;
  static std::mutex lock;
  // Each kind laid out once; each picture scaled once per size a panel asks for.
  static std::map<std::string, std::optional<draw::DisplayList>, std::less<>> laid_out;
  static std::map<std::pair<std::string, double>, std::shared_ptr<const draw::DisplayList>> scaled;
  std::scoped_lock hold(lock);
  auto key = std::pair(std::string(value), size);
  if (auto it = scaled.find(key); it != scaled.end()) return it->second;
  auto at = laid_out.find(value);
  if (at == laid_out.end()) at = laid_out.emplace(std::string(value), lay_out_icon(value)).first;
  std::shared_ptr<const draw::DisplayList> out;
  if (const auto& icon = at->second; icon && icon->width > 0 && icon->height > 0) {
    auto fitted = std::make_shared<draw::DisplayList>(*icon);
    double scale = std::min(size / icon->width, size / icon->height);
    fitted->root = draw::Matrix::translate((size - icon->width * scale) / 2, (size - icon->height * scale) / 2) *
                   draw::Matrix::scale(scale, scale) * icon->root;
    fitted->width = fitted->height = size;
    out = std::move(fitted);
  }
  scaled.emplace(std::move(key), out);
  return out;
}

std::optional<std::string> selected_line(const editor::Selection& selection) {
  if (selection.relationships.size() != 1 || !selection.elements.empty()) return std::nullopt;
  return selection.relationships.front();
}

Document::Document(std::string text, std::string file)
    : session_(std::move(text),
               [file](const Model& model) {
                 return resolve_for_model(model, file).set.renderer();
               }),
      file_(std::move(file)) {
  // The facts of a library on disk are read and checked as a built-in library's.
  session_.set_parse_options([file = file_](const Model& model) {
    return library::parse_options(std::make_shared<const library::LibrarySet>(resolve_for_model(model, file).set));
  });
}

void Document::set_text(const std::string& text) {
  typing_parse_.reset();
  if (text != session_.source()) session_.set_source(text);
}

Document::Refreshed Document::refresh() {
  views_ = session_.model().views.keys();
  if (std::find(views_.begin(), views_.end(), view_) == views_.end()) view_ = views_.empty() ? "" : views_.front();
  Refreshed out;
  std::string first;
  std::size_t errors = 0;
  for (const auto& d : session_.parsed().diagnostics)
    if (d.severity == dsl::Severity::Error && errors++ == 0) first = "line " + std::to_string(d.line) + ": " + d.message;
  if (!view_.empty()) {
    if (auto r = session_.render(view_)) {
      if (!r->geometry.ignored_hints.empty() && errors == 0)
        out.status = counted(r->geometry.ignored_hints.size(), "layout hint") + " could not be honoured.";
      out.render = std::move(*r);
    } else {
      out.status = "Layout failed: " + r.error().message;
      out.error = true;
    }
  }
  if (errors) {
    out.status = counted(errors, "error") + ", first on " + first + ". The diagram shows what could be read.";
    out.error = true;
  }
  return out;
}

Result<std::optional<Change>> Document::changed(Result<dsl::SourceUpdate> update, const std::string& before) {
  if (!update) return update.error();
  if (update->source == before) return std::optional<Change>{};
  Change change;
  change.edits = update->edits;
  if (change.edits.empty()) change.edits.push_back({0, static_cast<std::uint32_t>(before.size()), update->source});
  std::sort(change.edits.begin(), change.edits.end(), [](const auto& a, const auto& b) { return a.from > b.from; });
  if (!update->minimal) change.note = "Reformatted the file to apply that change";
  change.renamed_lines = std::move(update->renamed_lines);
  return std::optional(std::move(change));
}

Result<std::optional<Change>> Document::drop(const std::string& element, const Box& box, bool freeform) {
  std::string before = session_.source();
  auto r = session_.drop(view_, element, box, freeform);
  if (!r) return r.error();
  if (!*r) return std::optional<Change>{};
  return changed(std::move(**r), before);
}

Result<std::optional<Change>> Document::reparent(const std::string& element, const std::string& parent, const Box& box,
                                                  bool freeform, std::string* moved) {
  std::string before = session_.source();
  auto r = session_.reparent(view_, element, parent.empty() ? std::nullopt : std::optional<ElementId>(parent), box,
                              freeform);
  if (!r) return r.error();
  if (!*r) return std::optional<Change>{};
  if (moved) *moved = (*r)->id;
  return changed(std::move((*r)->update), before);
}

Result<std::optional<Change>> Document::move(const std::vector<std::string>& elements, const Point& offset) {
  std::string before = session_.source();
  auto r = session_.move(view_, elements, offset);
  if (!r) return r.error();
  if (!*r) return std::optional<Change>{};
  return changed(std::move(**r), before);
}

Result<std::optional<Change>> Document::move_decoration(std::size_t index, const Point& at) {
  if (view_.empty()) return std::optional<Change>{};
  std::string before = session_.source();
  auto r = session_.move_decoration(view_, index, at);
  if (!r) return r.error();
  if (!*r) return std::optional<Change>{};
  return changed(std::move(**r), before);
}

Result<std::optional<Change>> Document::resize(const std::string& element, const Box& box) {
  std::string before = session_.source();
  auto r = session_.resize(view_, element, box);
  if (!r) return r.error();
  if (!*r) return std::optional<Change>{};
  return changed(std::move(**r), before);
}

Result<std::optional<Change>> Document::fit(const std::vector<std::string>& elements) {
  if (view_.empty() || elements.empty()) return std::optional<Change>{};
  std::string before = session_.source();
  auto r = session_.fit(view_, elements);
  if (!r) return r.error();
  if (!*r) return std::optional<Change>{};
  return changed(std::move(**r), before);
}

std::vector<editor::StyleSwatch> Document::style_swatches(const editor::Selection& selection) const {
  if (view_.empty()) return {};
  auto swatches = editor::style_swatches(session_.model(), selection, session_.tag_looks(view_));
  // As `#rrggbb`, which every shell's colour helper reads; a colour that is not one is not drawn.
  for (auto& s : swatches)
    for (std::string* colour : {&s.fill, &s.stroke, &s.text}) *colour = normalized_color(*colour).value_or("");
  return swatches;
}

Result<std::optional<Change>> Document::set_style_tag(const editor::Selection& selection, const std::string& tag) {
  if (view_.empty()) return std::optional<Change>{};
  std::string before = session_.source();
  auto r = session_.set_tag_look(view_, selection, tag);
  if (!r) return r.error();
  if (!*r) return std::optional<Change>{};
  return changed(std::move(**r), before);
}

Result<std::optional<Change>> Document::rotate(const std::string& element, double degrees) {
  std::string before = session_.source();
  auto r = session_.rotate(view_, element, degrees);
  if (!r) return r.error();
  if (!*r) return std::optional<Change>{};
  return changed(std::move(**r), before);
}

Result<std::optional<Change>> Document::reroute(const std::string& relationship, const std::vector<Point>& points) {
  std::string before = session_.source();
  auto r = session_.reroute(view_, relationship, points);
  if (!r) return r.error();
  if (!*r) return std::optional<Change>{};
  return changed(std::move(**r), before);
}

Result<std::optional<Change>> Document::set_connector(const std::string& relationship,
                                                      std::optional<std::string> label) {
  if (view_.empty()) return Error{"Lines are drawn as connectors in a view; add a view first"};
  if (!label && session_.model().relationships.contains(relationship) && !connector_label(relationship))
    return Error{"This line has no connectors in this view"};
  std::string before = session_.source();
  // A label typed with spaces around it is the label without them.
  if (label) *label = trimmed(*label);
  auto r = session_.set_connector(view_, relationship, label);
  if (!r) return r.error();
  if (!*r) return std::optional<Change>{};
  return changed(std::move(**r), before);
}

std::optional<std::string> Document::connector_label(const std::string& relationship) const {
  return editor::connector_label(session_.model(), view_, relationship);
}

std::string Document::suggested_connector_label(const std::string& relationship) const {
  if (auto label = connector_label(relationship)) return *label;
  return editor::free_connector_label(session_.model(), view_);
}

Result<std::optional<Change>> Document::connect(const std::string& source, const std::string& target) {
  std::string before = session_.source();
  return changed(session_.connect(source, target), before);
}

Result<std::optional<Change>> Document::reconnect(const std::string& relationship, editor::End end,
                                                  const std::string& element, std::string* reconnected) {
  // Dropping an end back on its own element keeps it as it was, port and all.
  if (const Relationship* r = session_.model().relationships.find(relationship))
    if ((end == editor::End::Source ? r->source : r->target).element == element) return std::optional<Change>{};
  std::string before = session_.source();
  auto r = session_.reconnect(relationship, end, Endpoint{element});
  if (!r) return r.error();
  if (!*r) return std::optional<Change>{};
  if (reconnected) *reconnected = (*r)->id;
  return changed(std::move((*r)->update), before);
}

Result<std::optional<Change>> Document::rename(const std::string& element, const std::string& name) {
  std::string before = session_.source();
  return changed(session_.apply(op::RenameElement{element, name}), before);
}

Result<std::optional<Change>> Document::relabel(const std::string& relationship, const std::optional<std::string>& label) {
  std::string before = session_.source();
  return changed(session_.apply(op::SetRelationshipLabel{relationship, label}), before);
}

Result<std::optional<Change>> Document::remove(const editor::Selection& selection) {
  std::string before = session_.source();
  auto r = session_.remove(selection, view_);
  if (!r) return r.error();
  if (!*r) return std::optional<Change>{};
  return changed(std::move(**r), before);
}

Result<std::optional<Change>> Document::add(const std::string& kind, std::string* created,
                                            const editor::Selection& selection) {
  if (view_.empty()) return std::optional<Change>{};
  const View* view = session_.model().views.find(view_);
  const std::optional<ElementId> scope = view ? view->scope : std::nullopt;
  // A row (an ER attribute) goes into the selected table or row; anything else into the scope.
  const std::optional<ElementId> selected =
      selection.elements.size() == 1 ? std::optional(selection.elements.front()) : std::nullopt;
  auto parent = [&](const std::string& written, std::optional<bool> row = {}) {
    std::optional<ElementId> into = session_.row_parent(view_, written, selected, row);
    return into ? into : scope;
  };
  std::string before = session_.source();
  auto colon = kind.find(':');
  if (colon == std::string::npos) {
    auto r = session_.create(kind, parent(kind));
    if (!r) return r.error();
    if (created) *created = r->first;
    return changed(std::move(r->second), before);
  }
  // A built-in library's kind, under the alias the document uses for the library or a new `use`.
  std::string_view name = std::string_view(kind).substr(0, colon), id = std::string_view(kind).substr(colon + 1);
  const AddLibrary* library = add_library(name);
  if (!library || !library::builtin_kind_ids(name).contains(id)) return Error{"Unknown kind " + kind};
  const Model& model = session_.parsed().model;
  std::vector<Operation> operations;
  std::optional<std::string> alias;
  if (model.libraries)
    for (const auto& u : *model.libraries)
      if (u.name == name) {
        alias = u.alias;
        break;
      }
  std::optional<bool> row;  // whether it is drawn as a row, when the session cannot say yet
  if (!alias) {
    LibraryUse use = library::new_library_use(model, name);
    alias = use.alias;
    // Measured as the library draws it once used, in the selected table.
    if (const Json* bundle = selected ? library::builtin_bundle(name) : nullptr) {
      const library::LibrarySet set({{use, std::make_shared<const Json>(*bundle)}});
      const LibraryArt art = set.renderer();
      Element added;
      added.kind = *alias + ':' + std::string(id);
      row = create_measure(default_theme(), art.shapes, art.kinds).outline(added) == "row";
    }
    operations.emplace_back(op::UseLibrary{std::move(use), std::nullopt});
  }
  const std::string written = *alias + ':' + std::string(id);
  const std::optional<ElementId> into = parent(written, row);
  // Named after the manifest's label, or not at all for a kind that hides its name (a UML
  // initial node's dot), as Session::create names a kind whose library the document uses.
  const auto named = library::builtin_kind_name(name, id);
  const std::string element_name = editor::new_element_name(editor::fresh_element_id(model, id, into),
                                                            named ? named->label : std::string(id),
                                                            named && named->hide_name);
  editor::Created c = editor::create_operation(model, written, into, element_name);
  operations.push_back(std::move(c.operation));
  auto update = session_.apply(operations.size() == 1 ? std::move(operations.front())
                                                       : Operation{op::Batch{std::move(operations)}});
  if (!update) return update.error();
  if (created) *created = c.id;
  return changed(std::move(*update), before);
}

Result<std::optional<Change>> Document::open_inside(const std::string& element, std::string* opened) {
  const Model& declared = session_.parsed().model;
  if (!declared.elements.contains(element)) return Error{"Element \"" + element + "\" not found"};
  // The view on the canvas when it is one of the element already, else the first one.
  const View* current = declared.views.find(view_);
  const View* found = current && current->scope == element ? current : nullptr;
  for (const View& view : declared.views)
    if (!found && view.scope == element) found = &view;
  if (found) {
    view_ = found->id;
    if (opened) *opened = view_;
    return std::optional<Change>{};
  }
  // Views the document draws without writing them (`default`, a scenario's) are taken too.
  const Model drawn = with_default_view(declared);
  std::string base(last_name(element)), id = base;
  for (int n = 2; drawn.views.contains(id); ++n) id = base + std::to_string(n);
  auto op = editor::add_view_operation(declared, id, element);
  if (!op) return op.error();
  std::string before = session_.source();
  auto change = changed(session_.apply(*op), before);
  if (change && *change) {
    view_ = id;
    if (opened) *opened = id;
  }
  return change;
}

Result<std::optional<Change>> Document::add_port(const std::string& owner, std::string* created) {
  if (!session_.model().elements.contains(owner)) return Error{"Element \"" + owner + "\" not found"};
  // Session::create refuses a port as the owner.
  std::string before = session_.source();
  auto r = session_.create("port", owner);
  if (!r) return r.error();
  if (created) *created = r->first;
  return changed(std::move(r->second), before);
}

std::string Document::scenario() const {
  const View* view = session_.model().views.find(view_);
  return view && view->scenario ? *view->scenario : std::string();
}

std::vector<editor::StepRow> Document::steps() const {
  std::string id = scenario();
  return id.empty() ? std::vector<editor::StepRow>() : editor::scenario_steps(session_.parsed().model, id);
}

std::vector<editor::StepTemplate> Document::step_templates() const {
  std::string id = scenario();
  return id.empty() ? std::vector<editor::StepTemplate>() : editor::step_templates(session_.parsed().model, id);
}

Result<std::optional<Change>> Document::edit_steps(editor::StepEdit edit, std::optional<std::size_t> row,
                                                   const std::string& text, std::optional<std::size_t>* selected) {
  if (selected) *selected = row;
  std::string id = scenario();
  if (id.empty()) return Error{"This view draws no scenario"};
  std::string before = session_.source();
  auto change = session_.edit_steps(id, edit, row, text);
  if (!change) return change.error();
  if (!*change) return std::optional<Change>();
  if (selected) *selected = (*change)->row;
  return changed(std::move((*change)->update), before);
}

Result<std::optional<Change>> Document::edit_steps_on_canvas(const editor::StepGesture& gesture,
                                                             std::optional<std::size_t>* selected) {
  if (selected) selected->reset();
  std::string id = scenario();
  if (id.empty()) return Error{"This view draws no scenario"};
  std::string before = session_.source();
  auto change = session_.edit_steps_on_canvas(id, gesture);
  if (!change) return change.error();
  if (!*change) return std::optional<Change>();
  if (selected) *selected = (*change)->row;
  return changed(std::move((*change)->update), before);
}

std::string Document::fresh_view() const { return editor::fresh_view_id(session_.model()); }

Result<std::optional<Change>> Document::add_view(const std::string& id_typed) {
  std::string id(dd::trim(id_typed));
  const View* current = session_.model().views.find(view_);
  auto op = editor::add_view_operation(session_.parsed().model, id, current ? current->scope : std::nullopt);
  if (!op) return op.error();
  std::string before = session_.source();
  auto change = changed(session_.apply(*op), before);
  if (change && *change) view_ = id;
  return change;
}

Result<std::optional<Change>> Document::remove_view() {
  auto op = editor::remove_view_operation(session_.parsed().model, view_);
  if (!op) return op.error();
  std::string before = session_.source();
  return changed(session_.apply(*op), before);  // refresh() moves to the first view left
}

Result<std::optional<Change>> Document::rename_view(const std::string& to_typed) {
  std::string to(dd::trim(to_typed));
  auto op = editor::rename_view_operation(session_.parsed().model, view_, to);
  if (!op) return op.error();
  if (!*op) return std::optional<Change>{};
  std::string before = session_.source();
  auto change = changed(session_.apply(**op), before);
  if (change && *change) view_ = to;
  return change;
}

Result<std::optional<Change>> Document::clear() {
  if (session_.source() == kEmptyText) return std::optional<Change>{};
  auto size = static_cast<std::uint32_t>(session_.source().size());
  session_.set_source(std::string(kEmptyText));
  Change change;
  change.edits.push_back({0, size, std::string(kEmptyText)});
  return std::optional(std::move(change));
}

Result<std::optional<Change>> Document::format(const dsl::FormatOptions& options) {
  const std::string& before = session_.source();  // read only before set_source below
  std::string after = dsl::format_source(before, options);
  if (after == before) return std::optional<Change>{};
  // One edit over what differs, so the caret and the scroll position stay put elsewhere.
  Change change;
  change.edits = dsl::diff_edit(before, after);
  session_.set_source(std::move(after));
  return std::optional(std::move(change));
}

Result<std::optional<Change>> Document::rename_element(const std::string& element, const std::string& to_typed,
                                                       std::string* renamed) {
  if (renamed) *renamed = element;
  std::string before = session_.source();
  auto r = session_.rename_element(element, dd::trim(to_typed));
  if (!r) return r.error();
  if (!*r) return std::optional<Change>{};
  if (renamed) *renamed = (*r)->id;
  return changed(std::move((*r)->update), before);
}

std::optional<std::string> Document::element_at(std::size_t offset) const {
  auto target = editor::rename_target(session_.parsed(), offset);
  if (!target || target->relationship) return std::nullopt;  // a line is renamed in its inspector
  return target->element;
}

std::optional<std::string> Document::element_to_rename(const editor::Selection& selection, bool text_focused,
                                                       std::size_t caret) const {
  if (!text_focused && selection.elements.size() == 1 && selection.relationships.empty())
    return selection.elements.front();
  return element_at(caret);
}

editor::Selection Document::follow_rename(editor::Selection selection, const std::string& from,
                                          const std::string& to) const {
  for (auto& id : selection.elements)
    if (is_within(id, from)) id = to + id.substr(from.size());
  const auto& model = session_.model();
  std::erase_if(selection.relationships, [&](const std::string& id) { return !model.relationships.contains(id); });
  return selection;
}

Result<std::optional<Change>> Document::update(const ElementFields& typed, std::string* renamed) {
  if (renamed) *renamed = typed.id;
  if (!session_.model().elements.contains(typed.id)) return Error{"Element \"" + typed.id + "\" not found"};
  // A new id first, so the other fields apply to the renamed element; as one change.
  std::string before = session_.source();
  ElementFields fields = typed;
  std::optional<Change> rename;
  if (const Element* e = session_.model().elements.find(typed.id); trimmed(typed.local_id) != dsl::local_name(*e)) {
    std::string was_name = e->name;
    std::string id;
    auto r = rename_element(typed.id, typed.local_id, &id);
    if (!r) return r.error();
    rename = std::move(*r);
    fields.id = id;
    if (renamed) *renamed = id;
    // A name left as it was shown follows the id when the text writes none.
    if (trimmed(fields.name) == was_name) fields.name = session_.model().elements.find(id)->name;
  }
  auto rest = update_fields(fields);
  if (!rename) return rest;
  if (!rest) {
    // The rename stands (the session holds it), so the shell must still apply it.
    rename->note = rest.error().message;
    return rename;
  }
  if (!*rest) return rename;
  // Both: one change from the text before the rename to the text now.
  Change both;
  both.edits = dsl::diff_edit(before, session_.source());
  both.note = rename->note ? rename->note : (*rest)->note;
  return std::optional(std::move(both));
}

Result<std::optional<Change>> Document::update_fields(const ElementFields& fields) {
  const Element* existing = session_.model().elements.find(fields.id);
  if (!existing) return Error{"Element \"" + fields.id + "\" not found"};
  Element updated = apply_fields(*existing, fields, &session_.model());
  library::mark_element_facts(session_.model(), *existing, updated, libraries().set);
  // Outside a draw.io import the Shape and Style fields are the element's own style block: only
  // when one of them was edited, as for Shared styles below.
  std::optional<Style> look;
  if (!keeps_inline_look(existing->properties)) {
    updated.shape = existing->shape;
    updated.style = existing->style;
    auto [shape, style] = own_look(session_.model(), existing->id);
    if (trimmed(fields.shape) != shape || trimmed(fields.style) != style) look = wanted_look(fields.shape, fields.style);
  }
  // A kind's name is not an id: no kind may take an element's, a line's or a scenario's name.
  if (updated.kind != existing->kind)
    if (auto clash = editor::kind_name_problem(session_.model(), updated.kind)) return Error{std::move(*clash)};
  std::vector<Operation> ops;
  if (!(updated == *existing)) ops.push_back(op::UpdateElement{updated});
  // Shared styles: only when the field was edited, so a kind or tag change alone never touches them.
  const KindBaseResolver bases = kind_bases(session_.art().kinds);
  if (fields.shared_styles != shared_styles(session_.model(), *existing, bases)) {
    auto styles = shared_styles_operation(session_.model(), updated, fields.shared_styles, bases);
    if (!styles) return styles.error();
    if (*styles) ops.push_back(std::move(**styles));
  }
  if (look) {
    // The own block after the others, so the indices it uses are the ones they leave; all in one
    // operation, so an edit is applied whole or not at all.
    Model after = session_.model();
    if (!ops.empty()) {
      auto applied = apply_operation(after, ops.size() == 1 ? ops[0] : Operation{op::Batch{ops}});
      if (!applied) return applied.error();
      after = std::move(applied->model);
    }
    auto own = own_style_operation(after, fields.id, *look);
    if (!own) return own.error();
    if (*own) ops.push_back(std::move(**own));
  }
  if (ops.empty()) return std::optional<Change>{};
  std::string before = session_.source();
  return changed(session_.apply(ops.size() == 1 ? ops[0] : Operation{op::Batch{std::move(ops)}}), before);
}

std::vector<editor::FieldProblem> Document::problems(const ElementFields& typed) const {
  const Element* existing = session_.model().elements.find(typed.id);
  if (!existing) return {};
  Element edited = apply_fields(*existing, typed, &session_.model());
  // The Id apart, so its dry run is kept while only other fields change.
  std::string own = dsl::local_name(*existing);
  std::string local = trimmed(typed.local_id);
  auto out = editor::element_problems(session_.source(), session_.parsed(), edited, own, session_.art().kinds);
  if (local != own) {
    const std::string& source = session_.source();
    if (!id_check_ || id_check_->element != typed.id || id_check_->local_id != local || id_check_->source != source)
      id_check_ = IdCheck{source, typed.id, local, editor::element_id_problem(source, session_.parsed(), typed.id, local)};
    if (id_check_->problem) out.insert(out.begin(), {"id", *id_check_->problem});
  }
  // As update_fields: shared styles count only when the field was edited.
  const KindBaseResolver bases = kind_bases(session_.art().kinds);
  if (typed.shared_styles != shared_styles(session_.model(), *existing, bases))
    if (auto styles = shared_styles_operation(session_.model(), edited, typed.shared_styles, bases); !styles)
      out.push_back({"shared-styles", std::move(styles.error().message)});
  if (typed.facts != facts_text(existing->facts)) {
    auto facts = facts_problems(typed.facts, session_.model(), edited, libraries().set);
    out.insert(out.end(), std::make_move_iterator(facts.begin()), std::make_move_iterator(facts.end()));
  }
  return out;
}

std::vector<editor::FieldProblem> Document::problems(const RelationshipFields& typed) const {
  const Relationship* existing = session_.model().relationships.find(typed.id);
  if (!existing) return {};
  Relationship edited = apply_fields(*existing, typed);
  auto out = editor::relationship_problems(session_.model(), edited, optional_text(typed.name));
  if (typed.facts != facts_text(existing->facts)) {
    auto facts = facts_problems(typed.facts, session_.model(), edited, libraries().set);
    out.insert(out.end(), std::make_move_iterator(facts.begin()), std::make_move_iterator(facts.end()));
  }
  return out;
}

Result<std::optional<Change>> Document::apply(const Operation& operation) {
  std::string before = session_.source();
  return changed(session_.apply(operation), before);
}

Result<std::optional<Change>> Document::update(const RelationshipFields& fields, std::string* renamed) {
  if (renamed) *renamed = fields.id;
  const Relationship* existing = session_.model().relationships.find(fields.id);
  if (!existing) return Error{"Relationship \"" + fields.id + "\" not found"};
  std::string arrow = trimmed(fields.arrow);
  if (arrow != "->" && arrow != "<->") return Error{"The arrow is -> or <->, not \"" + arrow + "\""};
  std::string before = session_.source();
  Relationship updated = apply_fields(*existing, fields);
  // Outside a draw.io import the Style field is the line's own style block, which needs a name.
  std::optional<Style> look;
  std::string name = trimmed(fields.name);
  if (!keeps_inline_look(existing->properties)) {
    updated.style = existing->style;
    std::string shown = dsl::is_identifier(existing->id) ? own_look(session_.model(), existing->id).second : "";
    if (trimmed(fields.style) != shown) look = wanted_look("", fields.style);
    // A line with no name, and none typed, gets the name a route would give it (from its label,
    // else its ends). A name typed is checked as typed.
    if (look && !look->empty() && name.empty()) {
      if (dsl::is_identifier(existing->id)) return Error{"A styled line keeps its name: its look is the style block that names it"};
      name = dsl::routed_line_name(session_.model(), *existing, dsl::taken_line_names(session_.model()));
    }
  }
  std::string id = fields.id;
  auto edit = editor::update_relationship_operation(session_.model(), updated, optional_text(name), &id);
  if (!edit) return edit.error();
  std::vector<Operation> ops;
  if (*edit) ops.push_back(std::move(**edit));
  if (look && look->empty()) {
    // Clearing the style goes first, so that the name it needed may go with it.
    auto own = own_style_operation(session_.model(), fields.id, *look);
    if (!own) return own.error();
    if (*own) ops.insert(ops.begin(), std::move(**own));
  } else if (look && dsl::is_identifier(id)) {
    Model after = session_.model();
    if (!ops.empty()) {
      auto applied = apply_operation(after, ops.front());
      if (!applied) return applied.error();
      after = std::move(applied->model);
    }
    auto own = own_style_operation(after, id, *look);
    if (!own) return own.error();
    if (*own) ops.push_back(std::move(**own));
  }
  if (ops.empty()) {
    if (renamed) *renamed = id;
    return std::optional<Change>{};
  }
  auto change = changed(session_.apply(ops.size() == 1 ? ops[0] : Operation{op::Batch{std::move(ops)}}), before);
  if (change && renamed) *renamed = id;
  return change;
}

std::optional<RelationshipFields> Document::relationship_fields(const std::string& relationship) const {
  const Relationship* r = session_.model().relationships.find(relationship);
  if (!r) return std::nullopt;
  RelationshipFields f = fields_of(*r);
  if (!keeps_inline_look(r->properties)) f.style = dsl::is_identifier(r->id) ? own_look(session_.model(), r->id).second : "";
  const auto& set = libraries().set;
  f.facts_hint = library::facts_hint(library::relationship_fact_specs(session_.model(), *r, set.lookup(), set.kind_bases()));
  return f;
}

std::optional<ElementFields> Document::fields(const std::string& element) const {
  const Element* e = session_.model().elements.find(element);
  if (!e) return std::nullopt;
  ElementFields f = fields_of(*e);
  if (!keeps_inline_look(e->properties)) std::tie(f.shape, f.style) = own_look(session_.model(), e->id);
  f.shared_styles = shared_styles(session_.model(), *e, kind_bases(session_.art().kinds));
  const auto& set = libraries().set;
  f.facts_hint = library::facts_hint(library::element_fact_specs(session_.model().kinds, e->written_kind(), set.lookup(), set.kind_bases()));
  for (auto& found : library::element_fact_choices(session_.model(), *e, set)) {
    FactPicker& picker = f.fact_pickers.emplace_back();
    picker.fact = std::move(found.fact);
    picker.description = std::move(found.description);
    picker.choices.reserve(found.elements.size() + 1);
    picker.choices.push_back({"", "(none)", ""});
    for (auto& option : found.elements) picker.choices.push_back({std::move(option.id), std::move(option.label), ""});
  }
  f.port = session_.is_port(e->id);
  // A bodyFill the element already has stays in view, so it can be seen and cleared.
  f.body = session_.takes_body_fill(e->id) || style_value(f.style, "bodyFill").has_value();
  return f;
}

const Document::Libraries& Document::libraries() const {
  std::string key = library_uses_key(session_.model().libraries);
  if (!libraries_ || libraries_->key != key) {
    auto set = resolve_for_file(session_.model().libraries.value_or(std::vector<LibraryUse>{}), file_).set;
    FieldChoices choices = library_choices(set);
    libraries_.emplace(Libraries{std::move(key), std::move(set), std::move(choices), std::nullopt});
  }
  return *libraries_;
}

complete::Result Document::complete(std::string_view text, std::size_t caret) const {
  libraries();  // resolved for the document's `use` lines
  Libraries& libs = *libraries_;
  if (!libs.completion) {
    auto available = complete::builtin_available();
    for (const auto& [name, versions] : list_cache(cache_dir()))
      if (std::ranges::none_of(available, [&](const auto& a) { return a.name == name; }))
        available.push_back({name, versions[0], std::nullopt});
    libs.completion.emplace(libs.set, std::move(available));
  }
  // The text view is a keystroke or so ahead of the document while the person types: its parse
  // is read up to the first change. A new line typed before the document has it is parsed once,
  // and the rest of that line reads that parse.
  const complete::Libraries* completion_libs = &*libs.completion;
  if (auto r = complete::complete_reading(text, caret, session_.parsed(), session_.source(), completion_libs))
    return std::move(*r);
  if (typing_parse_)
    if (auto r = complete::complete_reading(text, caret, typing_parse_->parsed, typing_parse_->text, completion_libs))
      return std::move(*r);
  typing_parse_.emplace(TypingParse{std::string(text), dsl::parse(text)});
  return complete::complete(text, caret, typing_parse_->parsed, completion_libs);
}

const std::vector<Choice>& Document::notations() const { return libraries().choices.notations; }

FieldChoices Document::choices() const {
  FieldChoices out = libraries().choices;
  add_model_choices(out, session_.model());
  return out;
}

std::optional<LayoutHint> Document::preview_drop(const std::string& element, const Box& box, bool freeform) {
  auto r = session_.drop_hint(view_, element, box, freeform);
  return r ? *r : std::nullopt;
}

std::string Document::name_of(const std::string& element) const {
  const Element* e = session_.model().elements.find(element);
  return e ? e->name : element;
}

std::string Document::label_of(const std::string& relationship) const {
  const Relationship* r = session_.model().relationships.find(relationship);
  return r && r->label ? *r->label : "";
}

std::optional<dsl::Span> Document::declaration_of(const std::string& element) const {
  const auto& elements = session_.parsed().source_map.elements;
  auto it = elements.find(element);
  if (it == elements.end()) return std::nullopt;
  return it->second.name;
}

std::optional<dsl::Span> Document::revealed(const editor::Selection& selection) const {
  if (selection.elements.size() == 1) return declaration_of(selection.elements[0]);
  if (!selection.elements.empty()) return std::nullopt;
  if (selection.groups.empty() && selection.decorations.size() == 1) {
    const auto& views = session_.parsed().source_map.views;
    auto v = views.find(view_);
    if (v == views.end() || selection.decorations[0] >= v->second.decorations.size()) return std::nullopt;
    return v->second.decorations[selection.decorations[0]];
  }
  if (selection.groups.size() != 1) return std::nullopt;
  const auto& groups = session_.parsed().source_map.groups;
  auto it = groups.find(selection.groups[0]);
  if (it == groups.end() || it->second.body.from < it->second.decl.from) return std::nullopt;
  // The head, up to the body's brace, without the blanks before it.
  const std::string& text = session_.source();
  std::uint32_t to = it->second.body.from;
  while (to > it->second.decl.from && (text[to - 1] == ' ' || text[to - 1] == '\t')) --to;
  return dsl::Span{it->second.decl.from, to};
}

void Document::attach(canvas::Canvas& canvas) {
  canvas.callbacks.preview_drop = [this](const std::string& id, const Box& box, bool freeform) {
    return preview_drop(id, box, freeform);
  };
  canvas.callbacks.name_of = [this](const std::string& id) { return name_of(id); };
  canvas.callbacks.label_of = [this](const std::string& id) { return label_of(id); };
}

Result<std::string> Document::svg() {
  if (view_.empty()) return Error{"There is no view to export"};
  return session_.export_svg(view_);
}

Result<std::string> Document::png() {
  auto s = svg();
  if (!s) return s.error();
  auto rasterizer = exporting::make_rasterizer();
  if (!rasterizer) return Error{"PNG export is not available in this build"};
  return rasterizer->png(*s, {2, std::nullopt});
}

Result<std::string> Document::pdf() {
  auto s = svg();
  if (!s) return s.error();
  auto writer = exporting::make_pdf_writer();
  if (!writer) return Error{"PDF export is not available in this build"};
  return writer->pdf(*s);
}

namespace {

std::vector<io::DrawioPage> pages(editor::Session& session, const std::vector<std::string>& views,
                                  const std::string& current) {
  std::vector<io::DrawioPage> out;
  for (const auto& id : views) {
    // The export writes the model's elements and lines: a notation that draws others (Chen's
    // diamonds) is written in the library's own drawing.
    const View* view = session.model().views.find(id);
    const bool own_drawing = view && notation_redraws(session.art(), view->notation);
    auto r = session.render(id, !own_drawing);
    if (r)
      out.push_back({id, std::move(r->geometry.nodes), std::move(r->geometry.edges), std::move(r->geometry.lanes),
                     own_drawing, std::move(r->geometry.sequence)});
  }
  if (!current.empty()) (void)session.render(current);  // the canvas's view stays the last laid out
  return out;
}

}  // namespace

std::string Document::drawio() {
  return io::export_drawio(session_.model(), pages(session_, views_, view_), session_.art());
}
std::string Document::bpmn() { return io::export_bpmn(session_.model(), pages(session_, views_, view_)); }

}  // namespace dd::host
