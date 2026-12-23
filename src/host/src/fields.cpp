// The fields of the host's Element and Relationship panes: an item as the text of its fields, and
// the fields as typed written back into the item.

#include "host/document.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "ascii.hpp"
#include "diadraw/dsl/parse.hpp"
#include "diadraw/dsl/print.hpp"
#include "document_detail.hpp"
#include "host/field_editors.hpp"

namespace dd::host {

using detail::facts_text;
using detail::optional_text;
using detail::split_trimmed;
using detail::trimmed;

namespace detail {

    std::string trimmed(std::string_view s) { return std::string(trim_ascii(s)); }

    std::optional<std::string> optional_text(std::string_view s)
    {
        std::string t = trimmed(s);
        if (t.empty()) {
            return std::nullopt;
        }
        return t;
    }

    std::vector<std::string> split_trimmed(std::string_view s, char separator)
    {
        std::vector<std::string> out;
        std::size_t start = 0;
        while (start <= s.size()) {
            auto end = s.find(separator, start);
            if (end == std::string_view::npos) {
                end = s.size();
            }
            std::string part = trimmed(s.substr(start, end - start));
            if (!part.empty()) {
                out.push_back(std::move(part));
            }
            start = end + 1;
        }
        return out;
    }

    std::string facts_text(const Facts& facts)
    {
        std::string out;
        for (const auto& fact : facts) {
            for (const auto& value : fact.values) {
                std::string clause
                    = dsl::print_fact(Fact { fact.name, { value }, fact.value_kind });
                if (!out.empty()) {
                    out += '\n';
                }
                out += std::string_view(clause).substr(
                    1); // print_fact starts each clause with a blank
            }
        }
        return out;
    }

} // namespace detail

namespace {

    std::string joined(const std::vector<std::string>& parts, std::string_view separator)
    {
        std::string out;
        for (std::size_t i = 0; i < parts.size(); ++i) {
            if (i > 0) {
                out += separator;
            }
            out += parts[i];
        }
        return out;
    }

    std::string tags_text(const std::vector<std::string>& tags) { return joined(tags, ", "); }

    /// One per line, as an end's Qualifiers field shows them.
    std::string lines_text(const std::vector<std::string>& lines) { return joined(lines, "\n"); }

    std::string props_text(const Properties& properties)
    {
        std::string out;
        for (const auto& [k, v] : properties) {
            out += (out.empty() ? "" : "\n") + k + "=" + v;
        }
        return out;
    }

    /// One `key=value` per line; a line without `=` is a key with an empty value.
    Properties props_from_text(std::string_view text)
    {
        Properties props;
        for (const auto& line : split_trimmed(text, '\n')) {
            auto eq = line.find('=');
            std::string key = trimmed(std::string_view(line).substr(0, eq));
            if (key.empty()) {
                continue;
            }
            props.set(
                key, eq == std::string::npos ? "" : trimmed(std::string_view(line).substr(eq + 1)));
        }
        return props;
    }

    /// The Facts field read back. A value in quotes is a text; another keeps what the item's fact
    /// of that name was (an element stays an element), else it is a word. Lines of the same name
    /// add values to one fact; a line without a value is left out (problems() reports it).
    Facts facts_from_text(std::string_view text, const Facts& before)
    {
        Facts out;
        for (const auto& line : split_trimmed(text, '\n')) {
            const auto [stated, written] = detail::fact_line(line);
            std::string name(stated);
            std::string value(written);
            if (value.empty()) {
                continue;
            }
            FactValueKind kind = FactValueKind::Word;
            if (value.size() >= 2 && value.front() == '"' && value.back() == '"') {
                value = dsl::unquote(value);
                kind = FactValueKind::Text;
            } else if (const Fact* old = find_fact(before, name);
                old && old->value_kind == FactValueKind::Element) {
                kind = FactValueKind::Element;
            }
            Fact* fact = find_fact(out, name);
            if (!fact) {
                fact = &out.emplace_back(Fact { name, { }, kind });
            }
            // One kind to a fact: a text among words makes them all texts, which the check reports.
            if (kind == FactValueKind::Text) {
                fact->value_kind = kind;
            }
            fact->values.push_back(std::move(value));
        }
        return out;
    }

    void apply_style(std::optional<Style>& style, std::string_view field)
    {
        std::string text = trimmed(field);
        // `style ""` still marks an item as styled; an empty field keeps that as it was.
        if (text.empty()) {
            if (style && !style->empty()) {
                style.reset();
            }
        } else {
            style = dsl::parse_style_text(text);
        }
    }

    /// An end's Navigable field: `navigable`, `not navigable`, or empty when the end does not say.
    std::string navigable_text(std::optional<bool> navigable)
    {
        if (!navigable) {
            return "";
        }
        return *navigable ? "navigable" : "not navigable";
    }

    /// The other way: nothing for a value the field does not offer (the end then stays as it was).
    std::optional<std::optional<bool>> navigable_value(std::string_view text)
    {
        std::string t = trimmed(text);
        if (t.empty()) {
            return std::make_optional(std::optional<bool> { });
        }
        if (t == "navigable") {
            return std::make_optional(std::optional<bool> { true });
        }
        if (t == "not navigable") {
            return std::make_optional(std::optional<bool> { false });
        }
        return std::nullopt;
    }

    /// An end's Aggregation field: `shared`, `composite`, or empty for none.
    std::string aggregation_text(Aggregation aggregation)
    {
        switch (aggregation) {
        case Aggregation::Shared:
            return "shared";
        case Aggregation::Composite:
            return "composite";
        case Aggregation::None:
            break;
        }
        return "";
    }

    /// The other way: nothing for a value the field does not offer (the end then stays as it was).
    std::optional<Aggregation> aggregation_value(std::string_view text)
    {
        std::string t = trimmed(text);
        if (t.empty()) {
            return Aggregation::None;
        }
        if (t == "shared") {
            return Aggregation::Shared;
        }
        if (t == "composite") {
            return Aggregation::Composite;
        }
        return std::nullopt;
    }

    /// An end's Owned field: `owned`, or empty when the end does not say it.
    std::string owned_text(bool owned) { return owned ? "owned" : ""; }

    /// The other way: nothing for a value the field does not offer (the end then stays as it was).
    std::optional<bool> owned_value(std::string_view text)
    {
        std::string t = trimmed(text);
        if (t.empty()) {
            return false;
        }
        if (t == "owned") {
            return true;
        }
        return std::nullopt;
    }

} // namespace

std::string arrow_of(const Relationship& relationship)
{
    return relationship.bidirectional ? "<->" : "->";
}

std::string written_arrow(const RelationshipFields& fields)
{
    Relationship r;
    r.bidirectional = trimmed(fields.arrow) == "<->";
    r.kind = optional_text(fields.kind);
    return dsl::print_arrow(r);
}

RelationshipFields fields_of(const Relationship& relationship)
{
    RelationshipFields f;
    f.id = relationship.id;
    f.source = dsl::print_endpoint(relationship.source);
    f.target = dsl::print_endpoint(relationship.target);
    if (dsl::is_identifier(relationship.id)) {
        f.name = relationship.id;
    }
    f.label = relationship.label.value_or("");
    f.classifiers = tags_text(relationship.classifiers);
    f.arrow = arrow_of(relationship);
    f.kind = relationship.kind.value_or("");
    f.tags = tags_text(relationship.tags);
    if (relationship.style) {
        f.style = dsl::print_style_text(*relationship.style);
    }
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

Relationship apply_fields(Relationship relationship, const RelationshipFields& fields)
{
    relationship.label = optional_text(fields.label);
    // fields_of joined the list with ", ", and a shell may give it back trimmed and without
    // repeats: a field left as it was keeps the list as written, a classifier with a comma in it
    // whole.
    if (split_tags(fields.classifiers) != split_tags(tags_text(relationship.classifiers))) {
        relationship.classifiers = split_trimmed(fields.classifiers, ',');
    }
    std::string arrow = trimmed(fields.arrow);
    if (arrow == "->" || arrow == "<->") {
        relationship.bidirectional = arrow == "<->";
    }
    relationship.kind = optional_text(fields.kind);
    relationship.tags = split_trimmed(fields.tags, ',');
    apply_style(relationship.style, fields.style);
    relationship.properties = props_from_text(fields.props);
    // A field left as it was keeps its end as written, blanks and all; a choice field set to
    // something it does not offer is left as it was.
    auto apply_end
        = [](RelationshipEnd& end, const std::string& role, const std::string& multiplicity,
              const std::string& navigable, const std::string& aggregation,
              const std::string& owned, const std::string& qualifiers) {
              if (role != end.role.value_or("")) {
                  end.role = optional_text(role);
              }
              if (multiplicity != end.multiplicity.value_or("")) {
                  end.multiplicity = optional_text(multiplicity);
              }
              if (navigable != navigable_text(end.navigable)) {
                  if (auto value = navigable_value(navigable)) {
                      end.navigable = *value;
                  }
              }
              if (aggregation != aggregation_text(end.aggregation)) {
                  if (auto value = aggregation_value(aggregation)) {
                      end.aggregation = *value;
                  }
              }
              if (owned != owned_text(end.owned)) {
                  if (auto value = owned_value(owned)) {
                      end.owned = *value;
                  }
              }
              if (qualifiers != lines_text(end.qualifiers)) {
                  end.qualifiers = split_trimmed(qualifiers, '\n');
              }
          };
    apply_end(relationship.source_end, fields.source_role, fields.source_multiplicity,
        fields.source_navigable, fields.source_aggregation, fields.source_owned,
        fields.source_qualifiers);
    apply_end(relationship.target_end, fields.target_role, fields.target_multiplicity,
        fields.target_navigable, fields.target_aggregation, fields.target_owned,
        fields.target_qualifiers);
    // A field left as it was keeps the groups as written, a group named twice included.
    if (fields.in != tags_text(relationship.member_of)) {
        relationship.member_of = split_trimmed(fields.in, ',');
    }
    // A field left as it was keeps the facts as written.
    if (fields.facts != facts_text(relationship.facts)) {
        relationship.facts = facts_from_text(fields.facts, relationship.facts);
    }
    return relationship;
}

std::string compartments_text(const std::vector<Compartment>& compartments)
{
    std::string out;
    for (const auto& c : compartments) {
        for (const auto& line : c.lines) {
            if (!out.empty()) {
                out += '\n';
            }
            out += c.name;
            out += ' ';
            out += line;
        }
    }
    return out;
}

std::vector<Compartment> compartments_from_text(std::string_view text)
{
    Element lines;
    for (const auto& written : split_trimmed(std::string(text), '\n')) {
        // The word, then the line's text after the blanks that follow it.
        auto end = std::find_if(
            written.begin(), written.end(), [](char c) { return c == ' ' || c == '\t'; });
        std::string word(written.begin(), end);
        add_compartment_line(lines, word, trimmed(std::string(end, written.end())));
    }
    return std::move(lines.compartments);
}

ElementFields fields_of(const Element& element)
{
    ElementFields f;
    f.id = element.id;
    f.local_id = dsl::local_name(element);
    f.kind = element.kind;
    f.name = element.name;
    f.classifiers = tags_text(element.classifiers);
    f.shape = element.shape.value_or("");
    f.description = element.description.value_or("");
    f.tags = tags_text(element.tags);
    if (element.style) {
        f.style = dsl::print_style_text(*element.style);
    }
    f.props = props_text(element.properties);
    f.compartments = compartments_text(element.compartments);
    // `on` names an element, or a line (a UML association class on its association).
    f.on = element.on ? *element.on : element.on_relationship.value_or("");
    f.in = tags_text(element.member_of);
    f.facts = facts_text(element.facts);
    return f;
}

Element apply_fields(Element element, const ElementFields& fields, const Model* model)
{
    element.kind = trimmed(fields.kind);
    // An emptied name falls back to the identifier, as the DSL does without a label.
    std::string name = trimmed(fields.name);
    element.name = name.empty() ? dsl::local_name(element) : name;
    if (split_tags(fields.classifiers) != split_tags(tags_text(element.classifiers))) { // as above
        element.classifiers = split_trimmed(fields.classifiers, ',');
    }
    element.shape = optional_text(fields.shape);
    element.description = optional_text(fields.description);
    element.tags = split_trimmed(fields.tags, ',');
    apply_style(element.style, fields.style);
    element.properties = props_from_text(fields.props);
    // A field left as it was keeps the lines as written: an empty one, one with blanks around it or
    // a line break in it.
    if (fields.compartments != compartments_text(element.compartments)) {
        element.compartments = compartments_from_text(fields.compartments);
    }
    // An `on` left as it was stays as it was; an edited one names an element, or else a line, as
    // the DSL reads it.
    const std::string was = element.on ? *element.on : element.on_relationship.value_or("");
    if (std::optional<std::string> on = optional_text(fields.on); on.value_or("") != was) {
        element.on.reset();
        element.on_relationship.reset();
        if (on && model && is_line_name(*on) && !model->elements.contains(*on)
            && model->relationships.contains(*on)) {
            element.on_relationship = std::move(on);
        } else {
            element.on = std::move(on);
        }
    }
    if (fields.in != tags_text(element.member_of)) {
        element.member_of = split_trimmed(fields.in, ','); // as above
    }
    if (fields.facts != facts_text(element.facts)) {
        element.facts = facts_from_text(fields.facts, element.facts); // as above
    }
    return element;
}

} // namespace dd::host
