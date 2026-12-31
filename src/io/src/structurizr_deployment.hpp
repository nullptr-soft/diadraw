// Structurizr's deployment model as the c4 library's kinds. Private to the io module.

#pragma once

#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "diadraw/io/builder.hpp"
#include "structurizr_ir.hpp"

namespace dd::io::structurizr {

/// Writes a workspace's deployment model as the c4 library's kinds: each environment a
/// `c4:environment` holding its top-level nodes, a deployment node a `c4:node` (its instance
/// count the fact `instances`), an infrastructure node a `c4:infrastructure`, and a container or
/// software system instance a `c4:instance of` what it is an instance of, saying only what it
/// says that this does not. Lines between instances are drawn by the view from the lines between
/// what they are of, so the ones Structurizr copied onto them are not written.
class Deployment {
public:
    using Elements = std::map<std::string, const IrElement*, std::less<>>;

    /// `by_key`, the workspace's elements by key, outlives it, and so do `ws` and `b`.
    Deployment(const Workspace& ws, const Elements& by_key, ModelBuilder& b)
        : ws_(ws)
        , by_key_(by_key)
        , b_(b)
    {
    }

    /// Whether it is an element of a deployment: a node, an infrastructure node or an instance.
    [[nodiscard]] static bool is_deployment(ElementType type);
    /// Whether it is an instance of a container or of a software system.
    [[nodiscard]] static bool is_instance(ElementType type);

    /// The tags whose styles an element takes: an instance's own, not what it is of's, which it is
    /// drawn with anyway.
    [[nodiscard]] std::vector<std::string> style_tags(
        const IrElement& e, std::vector<std::string> tags) const;

    /// Makes `init`, written for `e` as any element, the c4 kind `e` is. Does nothing for an
    /// element that is not a deployment element; an instance of an element the workspace does not
    /// have keeps the kind it was written with.
    void write(const IrElement& e, ElementInit& init);

    /// Sets each instance's `of`, once every element is added, and reports what is not read.
    void finish();

    /// Whether a line is one Structurizr copied onto two instances from the line between what they
    /// are of (a workspace JSON's `linkedRelationshipId`), which the view draws: it is left out,
    /// and its bends with it (note_lost_bends).
    [[nodiscard]] bool left_out(const IrRelationship& r);

    /// Reports the views, kept as positioned, whose bends were on lines left out.
    void note_lost_bends();

private:
    /// The element with this key, or nullptr.
    [[nodiscard]] const IrElement* find(const std::optional<std::string>& key) const;
    /// The alias of the c4 library, which is imported at the first call.
    const std::string& alias();
    /// The source key of the environment named `name`, added the first time it is asked for.
    const std::string& environment(const std::string& name);

    const Workspace& ws_;
    const Elements& by_key_;
    ModelBuilder& b_;
    /// Environment name → its source key.
    std::map<std::string, std::string, std::less<>> environments_;
    /// The instances added, by source key, with the source key of what each is of.
    std::vector<std::pair<std::string, std::string>> instances_;
    /// The keys of the lines left out.
    std::set<std::string, std::less<>> left_out_;
    std::string alias_;
    bool grouped_ = false; // some instance names deployment groups
};

} // namespace dd::io::structurizr
