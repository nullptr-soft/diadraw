// What the c4 library's kinds check in a document (see c4.hpp).

#include "c4.hpp"

#include <algorithm>
#include <array>
#include <string>
#include <string_view>
#include <utility>

namespace dd::library {

namespace {

    /// What an instance can be an instance of: the kinds C4 deploys.
    constexpr std::array<std::string_view, 4> kDeployed { "system", "container", "database",
        "queue" };

} // namespace

void c4_problems(const Model& model, const LibrarySet& set, std::vector<UnknownReference>& out)
{
    if (!uses_c4(model)) {
        return;
    }
    const KindBaseResolver bases = set.kind_bases();
    auto warn = [&](const Element& e, std::string note) {
        UnknownReference u { e.id, false, { }, { } };
        u.note = std::move(note);
        out.push_back(std::move(u));
    };
    for (const auto& e : model.elements) {
        if (!is_c4_instance(model, e.kind)) {
            continue;
        }
        const Fact* of = find_fact(e.facts, "of");
        if (!of || of->values.empty()) {
            warn(e,
                "An instance says what it is an instance of: write `of` and a system or a "
                "container");
            continue;
        }
        const Element* target = model.elements.find(of->values.back());
        if (!target) {
            continue; // an element fact naming no element is reported where facts are read
        }
        if (!c4_deployable(model, bases, *target)) {
            warn(e,
                "\"" + target->id + "\" is a " + target->kind
                    + ": an instance is of a system, a container, a database or a queue");
        }
    }
}

bool c4_deployable(const Model& model, const KindBaseResolver& bases, const Element& target)
{
    return std::ranges::any_of(
        kind_lineage(model.kinds, target.kind, bases), [](const std::string& k) {
            return std::ranges::find(kDeployed, std::string_view(k)) != kDeployed.end();
        });
}

bool c4_offers_deployed_only(const Model& model, const Element& owner, std::string_view fact)
{
    return fact == "of" && is_c4_instance(model, owner.kind);
}

} // namespace dd::library
