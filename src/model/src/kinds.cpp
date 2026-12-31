// The kinds a document declares and the ones they are built on: every walk from a kind to its
// bases, and the KindTable that keeps what the walks find.

#include <algorithm>
#include <array>
#include <cstddef>
#include <forward_list>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "diadraw/model/model.hpp"

namespace dd {

/// The kinds by name; the first of two with one name counts.
KindIndex index_kinds(const std::vector<KindDef>& kinds)
{
    KindIndex out;
    out.reserve(kinds.size());
    for (const KindDef& k : kinds) {
        out.try_emplace(k.name, &k);
    }
    return out;
}

const KindDef* find_kind(const std::vector<KindDef>& kinds, std::string_view name)
{
    const auto it = std::ranges::find(kinds, name, &KindDef::name);
    return it == kinds.end() ? nullptr : &*it;
}

/// The declared kind of that name, or nullptr.
static const KindDef* find_kind(const KindIndex& kinds, std::string_view name)
{
    const auto it = kinds.find(name);
    return it == kinds.end() ? nullptr : it->second;
}

namespace {

    /// The kinds a walk has been at, so that a cycle of bases ends. Kinds are built on few others,
    /// so the first are looked at in turn; only a longer walk needs a set.
    class Passed {
    public:
        /// Notes `name`; false when it was noted before. Keeps a view of it.
        bool add(std::string_view name)
        {
            if (count_ < first_.size()) {
                const auto end = first_.begin() + static_cast<std::ptrdiff_t>(count_);
                if (std::find(first_.begin(), end, name) != end) {
                    return false;
                }
                first_[count_++] = name;
                return true;
            }
            if (!more_) {
                more_.emplace(first_.begin(), first_.end());
            }
            return more_->insert(name).second;
        }

    private:
        std::array<std::string_view, 8> first_;
        std::size_t count_ = 0;
        std::optional<std::unordered_set<std::string_view>> more_;
    };

    /// Calls `visit(name, declaration)` with `kind` and each kind it is built on, nearest first,
    /// until it returns false. The declaration is null for a kind the document does not declare,
    /// whose base `library` knows. Each kind is visited once, so a cycle of bases ends. `kinds` are
    /// the document's, as a list or a KindIndex. Everything a kind takes from its bases is worked
    /// out with this one walk.
    template <class Kinds, class Visit>
    void walk_bases(const Kinds& kinds, std::string_view kind, const KindBaseResolver& library,
        const Visit& visit)
    {
        Passed passed;
        std::forward_list<std::string> from_library; // the names the library gave, which stay put
        while (!kind.empty() && passed.add(kind)) {
            const KindDef* def = find_kind(kinds, kind);
            if (!visit(kind, def)) {
                return;
            }
            if (def) {
                if (!def->base) {
                    return;
                }
                kind = *def->base;
            } else if (library && kind.find(':') != std::string_view::npos) {
                auto base = library(std::string(kind));
                if (!base) {
                    return;
                }
                kind = from_library.emplace_front(std::move(*base));
            } else {
                return;
            }
        }
    }

    /// The declared kinds `kind` comes from, itself first; none for one that is not declared.
    template <class Kinds>
    std::vector<const KindDef*> declared_chain(const Kinds& kinds, std::string_view kind)
    {
        std::vector<const KindDef*> out;
        walk_bases(kinds, kind, { }, [&](std::string_view, const KindDef* def) {
            if (def) {
                out.push_back(def);
            }
            return def != nullptr;
        });
        return out;
    }

    /// kind_lineage, for the kinds as a list or a KindIndex.
    template <class Kinds>
    std::vector<std::string> lineage_of(
        const Kinds& kinds, std::string_view kind, const KindBaseResolver& library)
    {
        std::vector<std::string> out;
        walk_bases(kinds, kind, library, [&](std::string_view name, const KindDef*) {
            const bool more = name != kRelationshipBase;
            if (more) {
                out.emplace_back(name);
            }
            return more;
        });
        return out;
    }

    /// is_port_kind, for the kinds as a list or a KindIndex.
    template <class Kinds>
    bool is_port_in(const Kinds& kinds, std::string_view kind, const KindBaseResolver& library)
    {
        bool port = false;
        walk_bases(kinds, kind, library, [&](std::string_view name, const KindDef*) {
            port = name == kPortKind;
            return !port && name != kRelationshipBase;
        });
        return port;
    }

    /// dd::can_contain, for the kinds as a list or a KindIndex.
    template <class Kinds>
    bool can_contain_in(const Kinds& kinds, std::string_view kind, const KindBaseResolver& library)
    {
        static constexpr std::array<std::string_view, 5> kHoldNothing { "person", "decision",
            "start", "end", kPortKind };
        // The nearest answer, `true` unless the kind turns out to be a port further up.
        std::optional<bool> can;
        walk_bases(kinds, kind, library, [&](std::string_view name, const KindDef*) {
            if (name == kRelationshipBase) {
                return false;
            }
            if (name == kPortKind) {
                can = false;
            } else if (!can && name.find(':') == std::string_view::npos) {
                // A declared kind cannot take a built-in's name, so the name is the built-in's.
                if (std::ranges::find(kHoldNothing, name) != kHoldNothing.end()) {
                    can = false;
                }
            } else if (!can && library.can_contain) {
                can = library.can_contain(std::string(name));
            }
            return can != false;
        });
        return can.value_or(true);
    }

    /// What an element takes from its declared kind; `chain` is that kind and its declared bases.
    DeclaredKind taken_from(const std::vector<const KindDef*>& chain)
    {
        DeclaredKind out;
        for (const KindDef* def : chain) {
            out.kinds.push_back(def->name);
            if (!out.shape) {
                out.shape = def->shape;
            }
        }
        // A chain that ends in a kind of the document, or in a cycle, leaves the kind as it is.
        if (const auto& base = chain.back()->base;
            base && std::ranges::find(out.kinds, *base) == out.kinds.end()) {
            out.kind = base;
        }
        return out;
    }

    /// The compartments `chain`'s kinds add, the furthest base's first (declared_compartment_defs).
    std::vector<CompartmentDef> compartments_of(const std::vector<const KindDef*>& chain)
    {
        std::vector<CompartmentDef> out;
        std::unordered_map<std::string_view, std::size_t> at; // a name's place in `out`
        for (auto it = chain.rbegin(); it != chain.rend(); ++it) {
            for (const auto& c : (*it)->compartments) {
                const auto [place, added] = at.try_emplace(c.name, out.size());
                if (added) {
                    out.push_back(c);
                    continue;
                }
                CompartmentDef& had = out[place->second];
                if (c.title) {
                    had.title = c.title;
                }
                if (c.keep_empty) {
                    had.keep_empty = c.keep_empty;
                }
                had.corner = had.corner || c.corner;
            }
        }
        return out;
    }

    /// is_relationship_kind, for the kinds as a list or a KindIndex.
    template <class Kinds> bool is_relationship(const Kinds& kinds, std::string_view kind)
    {
        bool found = false;
        walk_bases(kinds, kind, { }, [&](std::string_view name, const KindDef* def) {
            found = name == kAsyncKind || (def && def->base == kRelationshipBase);
            return !found;
        });
        return found;
    }

} // namespace

KindTable::KindTable(const std::vector<KindDef>& kinds, KindBaseResolver library)
    : kinds_(&kinds)
    , library_(std::move(library))
{
}

KindTable::Entry& KindTable::entry(std::string_view kind) const
{
    auto it = entries_.find(kind);
    if (it == entries_.end()) {
        if (!index_) {
            index_ = index_kinds(*kinds_);
        }
        it = entries_.try_emplace(std::string(kind)).first;
    }
    return it->second;
}

const std::vector<std::string>& KindTable::lineage(std::string_view kind) const
{
    Entry& e = entry(kind);
    if (!e.lineage) {
        e.lineage = lineage_of(*index_, kind, library_);
    }
    return *e.lineage;
}

bool KindTable::is_port(std::string_view kind) const
{
    Entry& e = entry(kind);
    if (!e.port) {
        e.port = is_port_in(*index_, kind, library_);
    }
    return *e.port;
}

bool KindTable::can_contain(std::string_view kind) const
{
    Entry& e = entry(kind);
    if (!e.can_contain) {
        e.can_contain = can_contain_in(*index_, kind, library_);
    }
    return *e.can_contain;
}

bool KindTable::is_closed(std::string_view kind) const
{
    if (!library_.closed) {
        return false;
    }
    Entry& e = entry(kind);
    if (!e.closed) {
        bool closed = false;
        walk_bases(*index_, kind, library_, [&](std::string_view name, const KindDef*) {
            closed = name != kRelationshipBase && library_.closed(std::string(name));
            return !closed && name != kRelationshipBase;
        });
        e.closed = closed;
    }
    return *e.closed;
}

const DeclaredKind* KindTable::declared(std::string_view kind) const
{
    if (kinds_->empty()) {
        return nullptr;
    }
    Entry& e = entry(kind);
    if (!e.declared) {
        const auto chain = declared_chain(*index_, kind);
        e.declared
            = chain.empty() ? nullptr : std::make_shared<const DeclaredKind>(taken_from(chain));
    }
    return e.declared->get();
}

std::shared_ptr<const CompartmentSet> KindTable::compartments(std::string_view kind) const
{
    if (kinds_->empty()) {
        return nullptr;
    }
    Entry& e = entry(kind);
    if (!e.compartments) {
        e.compartments
            = std::make_shared<const CompartmentSet>(declared_compartment_defs(*index_, kind));
    }
    return e.compartments;
}

std::vector<CompartmentDef> declared_compartment_defs(
    const std::vector<KindDef>& kinds, std::string_view kind)
{
    return declared_compartment_defs(index_kinds(kinds), kind);
}

std::vector<CompartmentDef> declared_compartment_defs(const KindIndex& kinds, std::string_view kind)
{
    return compartments_of(declared_chain(kinds, kind));
}

std::vector<std::string> declared_compartments(
    const std::vector<KindDef>& kinds, std::string_view kind)
{
    std::vector<std::string> out;
    for (auto& c : declared_compartment_defs(kinds, kind)) {
        out.push_back(std::move(c.name));
    }
    return out;
}

std::optional<DeclaredKind> declared_kind(const std::vector<KindDef>& kinds, std::string_view kind)
{
    const auto chain = declared_chain(kinds, kind);
    return chain.empty() ? std::nullopt : std::optional(taken_from(chain));
}

void apply_declared_kind(const std::vector<KindDef>& kinds, Element& element)
{
    if (kinds.empty() || !element.declared_kinds.empty()) {
        return;
    }
    if (auto declared = declared_kind(kinds, element.kind)) {
        apply_declared_kind(std::move(*declared), element);
    }
}

void apply_declared_kind(DeclaredKind declared, Element& element)
{
    element.declared_kinds = std::move(declared.kinds);
    if (declared.kind) {
        element.kind = std::move(*declared.kind);
    }
    if (!element.shape) {
        element.shape = std::move(declared.shape);
    }
}

Style declared_kind_style(const std::vector<KindDef>& kinds, std::span<const std::string> declared)
{
    Style out;
    for (auto it = declared.rbegin(); it != declared.rend(); ++it) {
        if (const KindDef* def = find_kind(kinds, *it)) {
            for (const auto& [k, v] : def->style) {
                out.set(k, v);
            }
        }
    }
    return out;
}

KindBaseResolver first_of(KindBaseResolver first, KindBaseResolver then)
{
    if (!first) {
        return then;
    }
    if (!then) {
        return first;
    }
    const auto both = std::make_shared<const std::pair<KindBaseResolver, KindBaseResolver>>(
        std::move(first), std::move(then));
    return { [both](const std::string& kind) {
                auto base = both->first(kind);
                return base ? base : both->second(kind);
            },
        [both](const std::string& kind) {
            return both->first.is_closed(kind) || both->second.is_closed(kind);
        },
        [both](const std::string& kind) -> std::optional<bool> {
            for (const KindBaseResolver* from : { &both->first, &both->second }) {
                if (const auto said = from->can_contain ? from->can_contain(kind) : std::nullopt) {
                    return said;
                }
            }
            return std::nullopt;
        } };
}

std::vector<std::string> kind_lineage(
    const std::vector<KindDef>& kinds, std::string_view kind, const KindBaseResolver& library)
{
    return lineage_of(kinds, kind, library);
}

bool has_element_drawn_as_note(const Model& model)
{
    return std::ranges::any_of(model.elements, [&](const Element& e) {
        bool note = false;
        walk_bases(model.kinds, e.kind, { }, [&](std::string_view name, const KindDef*) {
            note = name == kNoteBase;
            return !note;
        });
        return note;
    });
}

bool is_port_kind(
    const std::vector<KindDef>& kinds, std::string_view kind, const KindBaseResolver& library)
{
    return is_port_in(kinds, kind, library);
}

bool can_contain(
    const std::vector<KindDef>& kinds, std::string_view kind, const KindBaseResolver& library)
{
    return can_contain_in(kinds, kind, library);
}

bool is_relationship_kind(const std::vector<KindDef>& kinds, std::string_view name)
{
    return is_relationship(kinds, name);
}

bool is_relationship_kind(const KindIndex& kinds, std::string_view name)
{
    return is_relationship(kinds, name);
}

std::string kind_root(const std::vector<KindDef>& kinds, std::string_view kind)
{
    if (kinds.empty()) {
        return std::string(kind);
    }
    std::string_view root = kind;
    walk_bases(kinds, kind, { }, [&](std::string_view name, const KindDef* def) {
        if (!def || !def->base) {
            root = name;
        }
        return true;
    });
    return std::string(root);
}

std::string relationship_kind_root(const std::vector<KindDef>& kinds, std::string_view kind)
{
    return kind_root(kinds, kind);
}

Style relationship_kind_style(const std::vector<KindDef>& kinds,
    const std::optional<std::string>& kind, const RelationshipKindResolver& library)
{
    Style out;
    if (!kind) {
        return out;
    }
    // The chain from the kind as written down to its root; the root's look goes first.
    std::vector<const KindDef*> chain;
    walk_bases(kinds, *kind, { }, [&](std::string_view name, const KindDef* def) {
        if (def) {
            chain.push_back(def);
        } else if (name == kAsyncKind) {
            out.set("dashed", "1");
        } else if (library && name.find(':') != std::string_view::npos) {
            out = library(std::string(name)).value_or(Style { });
        }
        return true;
    });
    for (auto it = chain.rbegin(); it != chain.rend(); ++it) {
        for (const auto& [k, v] : (*it)->style) {
            out.set(k, v);
        }
    }
    return out;
}

} // namespace dd
