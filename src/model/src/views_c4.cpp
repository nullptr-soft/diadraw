// How a view draws the c4 library's kinds (see views_c4.hpp).

#include "views_c4.hpp"

#include <algorithm>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace dd {

bool Model::uses_c4() const
{
    return libraries
        && std::ranges::any_of(*libraries, [](const LibraryUse& u) { return u.name == "c4"; });
}

bool Model::is_c4_instance(std::string_view kind) const
{
    return library_named(libraries, kind_root(kinds, kind)) == kC4Instance;
}

const Element* Model::c4_instance_target(const Element& instance) const
{
    if (!is_c4_instance(instance.kind)) {
        return nullptr;
    }
    const Fact* of = find_fact(instance.facts, "of");
    if (!of || of->values.empty()) {
        return nullptr;
    }
    const Element* target = elements.find(of->values.back());
    // An instance of an instance (itself included) is drawn as it is.
    return target && !is_c4_instance(target->kind) ? target : nullptr;
}

bool Element::written_without_name() const { return name.empty() || name == last_name(id); }

bool draw_as_its_instance(
    const Model& model, const RuleIndex* rules, InstanceTargets& targets, Element& element)
{
    const Element* target = model.c4_instance_target(element);
    if (!target) {
        return false;
    }
    // What it is an instance of, as the view would draw it (its shape: written, a style block's,
    // its declared kind's; its declared kinds), worked out once for all its instances.
    auto found = targets.find(target->id);
    if (found == targets.end()) {
        auto drawn = std::make_shared<Element>(*target);
        if (rules) {
            apply_rule_shape(*rules, *drawn);
        }
        apply_declared_kind(model.kinds, *drawn);
        found = targets.emplace(target->id, std::move(drawn)).first;
    }
    const Element& drawn = *found->second;
    // The instance as written, as much as the cascade reads. Its own blocks are looked at from the
    // kind step on: its `*` blocks are what it is an instance of's.
    auto look = std::make_shared<InstanceLook>();
    look->of = found->second;
    Element& written = look->written;
    written.id = element.id;
    written.kind = element.kind;
    written.tags = element.tags;
    written.shape = element.shape;
    if (rules) {
        apply_rule_shape(*rules, written, 1);
    }
    apply_declared_kind(model.kinds, written);
    look->declared = declared_kind_style(model.kinds, written.declared_kinds);
    // Its compartments are its own kind's words, in that kind's order.
    if (!written.declared_kinds.empty() && element.compartments.size() > 1) {
        element.order_compartments(
            declared_compartments(model.kinds, written.declared_kinds.front()));
    }
    element.kind = drawn.kind;
    element.declared_kinds = drawn.declared_kinds;
    if (element.written_without_name()) {
        element.name = target->name;
    }
    if (element.classifiers.empty()) {
        element.classifiers = target->classifiers;
    }
    if (!element.description) {
        element.description = target->description;
    }
    element.shape = written.shape ? std::move(written.shape) : drawn.shape;
    written.shape.reset();
    if (!element.style) {
        element.style = target->style;
    }
    if (!target->tags.empty()) {
        std::vector<std::string> tags = target->tags;
        for (const auto& tag : element.tags) {
            if (std::ranges::find(tags, tag) == tags.end()) {
                tags.push_back(tag);
            }
        }
        element.tags = std::move(tags);
    }
    element.instance.look = std::move(look);
    return true;
}

} // namespace dd
