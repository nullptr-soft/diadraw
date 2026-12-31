// How a view draws the c4 library's kinds. Private to the model module.

#pragma once

#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>

#include "diadraw/model/model.hpp"

namespace dd {

/// The c4 library's kinds the core draws by name (see docs/dsl-principles.md, C4's notation).
inline constexpr std::string_view kC4Instance = "c4:instance";
inline constexpr std::string_view kC4Environment = "c4:environment";

/// What kinds come down to in the c4 library (`c4:instance` for `alias:instance`, or a kind
/// declared on it), each kind worked out once. The model outlives it.
class C4KindRoots {
public:
    explicit C4KindRoots(const Model& model)
        : model_(model)
    {
    }

    /// Whether `kind` comes down to the c4 library's `root` (kC4Instance, kC4Environment). `kind`
    /// must be a string the model holds (an element's `kind`): the cache keeps a view of it.
    [[nodiscard]] bool is(std::string_view kind, std::string_view root)
    {
        auto it = roots_.find(kind);
        if (it == roots_.end()) {
            it = roots_
                     .emplace(kind, library_named(model_.libraries, kind_root(model_.kinds, kind)))
                     .first;
        }
        return it->second == root;
    }

private:
    const Model& model_;
    std::unordered_map<std::string_view, std::string> roots_; // keys view the model's kinds
};

/// The elements a view's instances are of, by id, each as the view draws it, worked out once.
using InstanceTargets
    = std::unordered_map<std::string, std::shared_ptr<const Element>, StringHash, std::equal_to<>>;

/// A `c4:instance` (or a kind declared on it) drawn as what its `of` names: that element's kind
/// and declared kinds, and its name (when it has none but its id's last part), classifiers,
/// description and inline look where the instance gives none, with that element's tags before
/// its own. Its shape is its own (written, a style block's but a `*` block's, a declared kind's),
/// else that element's; its style is that element's with its own blocks over it (`instance`).
/// `element` is the view's copy, which the view's selectors picked as written; `rules`, when
/// given, holds the blocks that give a shape, and `kinds` are the model's. `target` is what `of`
/// names, as `Model::c4_instance_target` gives it: an instance without one is drawn as it is
/// written. `targets` keeps what it works out for the view's other instances.
void draw_as_its_instance(const Model& model, const KindTable& kinds, const RuleIndex* rules,
    InstanceTargets& targets, const Element& target, Element& element);

} // namespace dd
