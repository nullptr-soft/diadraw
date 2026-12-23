// Structurizr's deployment model as the c4 library's kinds (see structurizr_deployment.hpp).

#include "structurizr_deployment.hpp"

#include <algorithm>
#include <string_view>
#include <utility>

namespace dd::io::structurizr {

namespace {

    constexpr std::string_view kEnvironmentKey = "environment:";

} // namespace

bool Deployment::is_deployment(ElementType type)
{
    return type == ElementType::DeploymentNode || type == ElementType::InfrastructureNode
        || is_instance(type);
}

bool Deployment::is_instance(ElementType type)
{
    return type == ElementType::ContainerInstance || type == ElementType::SoftwareSystemInstance;
}

const std::string& Deployment::environment(const std::string& name)
{
    auto it = environments_.find(name);
    if (it != environments_.end()) {
        return it->second;
    }
    std::string key = std::string(kEnvironmentKey) + name;
    ElementInit init;
    init.kind = alias() + ":environment";
    init.name = name;
    auto identifier = ws_.environment_identifiers.find(name);
    init.local = identifier != ws_.environment_identifiers.end() ? identifier->second : name;
    b_.add_element(key, std::move(init));
    return environments_.emplace(name, std::move(key)).first->second;
}

const std::string& Deployment::alias()
{
    if (alias_.empty()) {
        alias_ = b_.use_library("c4", "^1", "c4");
    }
    return alias_;
}

const IrElement* Deployment::find(const std::optional<std::string>& key) const
{
    if (!key) {
        return nullptr;
    }
    auto it = by_key_.find(*key);
    return it == by_key_.end() ? nullptr : it->second;
}

std::vector<std::string> Deployment::style_tags(
    const IrElement& e, std::vector<std::string> tags) const
{
    const IrElement* of = is_instance(e.type) ? find(e.instance_of) : nullptr;
    if (!of) {
        return tags;
    }
    std::erase_if(tags,
        [&](const std::string& t) { return std::ranges::find(of->tags, t) != of->tags.end(); });
    return tags;
}

void Deployment::write(const IrElement& e, ElementInit& init)
{
    if (!is_deployment(e.type)) {
        return;
    }
    // A top-level node is in its environment, added before the first.
    if (!init.parent && truthy(e.environment)) {
        init.parent = environment(*e.environment);
    }
    switch (e.type) {
    case ElementType::DeploymentNode: {
        init.kind = alias() + ":node";
        const std::string* written = init.properties ? init.properties->find("instances") : nullptr;
        if (written) {
            std::string instances = *written;
            init.properties->erase("instances");
            // One is how many there are when none is said.
            if (!instances.empty() && instances != "1") {
                init.facts.push_back(
                    Fact { "instances", { std::move(instances) }, FactValueKind::Text });
            }
        }
        break;
    }
    case ElementType::InfrastructureNode:
        init.kind = alias() + ":infrastructure";
        break;
    default: {
        // An instance of nothing the workspace has stays the box it was written as.
        const IrElement* of = find(e.instance_of);
        if (!of) {
            if (truthy(e.instance_of)) {
                if (!init.properties) {
                    init.properties.emplace();
                }
                init.properties->set("instanceOf", *e.instance_of);
            }
            break;
        }
        init.kind = alias() + ":instance";
        instances_.emplace_back(e.key, of->key);
        if (init.properties && init.properties->find("deploymentGroups")) {
            grouped_ = true;
        }
        // It is drawn as what it is an instance of: it says only what that does not.
        if (init.name == of->name) {
            init.name.clear();
        }
        if (init.description == of->description) {
            init.description.reset();
        }
        if (of->technology) {
            std::erase(init.classifiers, *of->technology);
        }
        if (init.tags) {
            std::erase_if(*init.tags, [&](const std::string& t) {
                return std::ranges::find(of->tags, t) != of->tags.end();
            });
        }
        // Named as a top-level element is (an unnamed instance of `s` is `s`), its `of s` would
        // name itself: elements resolve from the innermost scope out.
        const IrElement* top = of;
        for (std::size_t step = 0; top && truthy(top->parent) && step <= by_key_.size(); ++step) {
            const IrElement* up = find(top->parent);
            if (!up) {
                break;
            }
            top = up;
        }
        const std::string local = to_identifier(init.local ? *init.local : e.key);
        if (const auto top_id = top ? b_.id(top->key) : std::nullopt; top_id && local == *top_id) {
            init.local = local + "Instance";
        }
        break;
    }
    }
}

void Deployment::finish()
{
    std::size_t shadowed = 0;
    for (const auto& [instance, of] : instances_) {
        auto target = b_.id(of);
        if (!target) {
            continue;
        }
        b_.patch(instance, [&](Element& el) {
            el.facts.push_back(Fact { "of", { *target }, FactValueKind::Element });
            // Written without a name, it is named by its id's last part, and drawn with what it is
            // an instance of's.
            if (el.name.empty()) {
                el.name = el.id.substr(el.id.rfind('.') + 1);
            }
            // `of` names the element from the instance's scope out: an element there with the same
            // path (a node named as a system) would be read instead.
            for (std::string_view scope
                = el.parent ? std::string_view(*el.parent) : std::string_view();
                !scope.empty();) {
                if (b_.model().elements.contains(std::string(scope) + "." + *target)) {
                    ++shadowed;
                    break;
                }
                const std::size_t dot = scope.rfind('.');
                scope = dot == std::string_view::npos ? std::string_view() : scope.substr(0, dot);
            }
        });
    }
    if (shadowed > 0) {
        b_.note(std::to_string(shadowed)
            + " deployment instance(s) have an `of` that reads as another element (an element in "
              "their node or "
              "environment, or the instance itself, has the same name): rename that element");
    }
    if (grouped_) {
        b_.note("Deployment groups are not read: instances in one environment are joined whatever "
                "their groups");
    }
}

bool Deployment::left_out(const IrRelationship& r)
{
    if (!r.properties.get("linkedRelationshipId")) {
        return false;
    }
    const IrElement* source = find(r.source);
    const IrElement* destination = find(r.destination);
    if (!source || !destination || !is_instance(source->type) || !is_instance(destination->type)) {
        return false;
    }
    if (truthy(r.key)) {
        left_out_.insert(*r.key);
    }
    return true;
}

void Deployment::note_lost_bends()
{
    if (left_out_.empty()) {
        return;
    }
    for (const auto& v : ws_.views) {
        if (v->auto_layout || v->positions.empty()) {
            continue; // laid out afresh: no bends are kept
        }
        const auto lost = std::ranges::count_if(v->vertices, [&](const auto& line) {
            return !line.second.empty() && left_out_.contains(line.first);
        });
        if (lost > 0) {
            b_.drop("View \"" + v->key + "\": the bends of " + std::to_string(lost)
                    + " line(s) between instances were not kept: the view draws those lines",
                v->line, "instance relationship vertices");
        }
    }
}

} // namespace dd::io::structurizr
