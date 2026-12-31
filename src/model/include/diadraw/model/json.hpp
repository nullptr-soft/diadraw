#pragma once

// JSON forms of the model, identical in shape to the TypeScript objects (`JSON.stringify` of a
// `Model`, an `Operation` or a `ResolvedView`). Used by the C ABI, the WASM bindings and the
// parity tests against the TypeScript implementation.

#include <optional>
#include <string_view>

#include "diadraw/base/json.hpp"
#include "diadraw/model/operations.hpp"
#include "diadraw/model/views.hpp"

namespace dd {

/// An element: `id`, `kind`, `name`, `tags` and `properties` always, and the rest when it is said.
Json to_json(const Element& e);
/// A line with its two ends and everything it says about itself.
Json to_json(const Relationship& r);
/// A relationship end's facts: `role`, `multiplicity`, `navigable`, `aggregation` (`shared` or
/// `composite`), `owned` and `qualifiers`, each left out when unsaid.
Json to_json(const RelationshipEnd& end);
/// The reverse of to_json(). Like every reader here, it says in the error what is missing or wrong.
Result<RelationshipEnd> relationship_end_from_json(const Json& j);
/// A group: `id`, `name` and `parent`.
Json to_json(const Group& g);
/// A layout hint: its `kind`, such as `pin`, and that hint's fields.
Json to_json(const LayoutHint& h);
/// One step of a scenario: its `kind`, such as `message` or `frame`, and that step's fields.
Json to_json(const SequenceItem& item);
/// A note, text, box, legend or arrow of a view.
Json to_json(const Decoration& d);
/// The side that a decoration's or a pin's JSON names: `below`, `above`, `left-of` or `right-of`.
std::optional<Placement> placement_named(std::string_view side);
/// A view: what it is of, what it shows, its layout, hints and decorations.
Json to_json(const View& v);
/// A scenario: `id`, `name` and `steps`.
Json to_json(const Scenario& s);
/// The whole model, its elements, lines, groups and views as objects by id in the model's order.
Json to_json(const Model& m);
/// A theme declaration: `name`, `extends`, theme keys, and `nodes` as kind → fill, stroke, text.
/// Library manifests use the same shape (keyed by name, without `name`).
Json to_json(const ThemeDef& t);
/// The reverse of to_json(). `name` is required: a library manifest's reader sets it from the key
/// first. Members that are no strings, numbers or `rules` are skipped.
Result<ThemeDef> theme_from_json(const Json& j);
/// A `kind` declaration.
Json to_json(const KindDef& k);
/// The reverse of to_json().
Result<KindDef> kind_from_json(const Json& j);
/// A `style` block: `target` (`elements` or `relationships`), `kind`, `tag` and `style`.
Json to_json(const StyleRule& rule);
/// The reverse of to_json(). Without a `target` the rule is for elements.
Result<StyleRule> style_rule_from_json(const Json& j);
/// An operation: its `type`, such as `addElement`, and its fields.
Json to_json(const Operation& op);
/// What a view shows: its elements, lines and groups after the selectors.
Json to_json(const ResolvedView& rv);

/// The reverse of to_json(), but for `declaredKinds`, which lowering works out. `id` and `kind`
/// must be there.
Result<Element> element_from_json(const Json& j);
/// The reverse of to_json().
Result<Relationship> relationship_from_json(const Json& j);
/// The reverse of to_json().
Result<Group> group_from_json(const Json& j);
/// The reverse of to_json(), picking the hint by its `kind`.
Result<LayoutHint> hint_from_json(const Json& j);
/// The reverse of to_json(), picking the step by its `kind`.
Result<SequenceItem> sequence_item_from_json(const Json& j);
/// The reverse of to_json().
Result<Decoration> decoration_from_json(const Json& j);
/// The reverse of to_json().
Result<View> view_from_json(const Json& j);
/// The reverse of to_json(). Without a `name` it is the last part of the id, as in the text.
Result<Scenario> scenario_from_json(const Json& j);
/// The reverse of to_json(). Only the shape is checked, not whether what is referred to exists.
Result<Model> model_from_json(const Json& j);
/// The reverse of to_json(), picking the operation by its `type`. An unknown one is an error.
Result<Operation> operation_from_json(const Json& j);

} // namespace dd
