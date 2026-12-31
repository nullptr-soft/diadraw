#pragma once

// Google Cloud's products as the gcp library's kinds, in the PlantUML and Structurizr importers:
// a macro of PlantUML's Google Cloud sets (`CloudRun(api, "API")`) and an element tagged by
// Structurizr's Google Cloud themes (`Google Cloud Platform - Cloud Run`) become `gcp:cloudrun`.
// A product Google has retired, and a category icon, become `gcp:product` with its category.
// The names are generated into gcp_names.inc (tools/gen/gcp_import_names.mjs).

#include <string>
#include <string_view>
#include <vector>

#include "diadraw/io/builder.hpp"

namespace dd::io {

/// The built-in library whose kinds Google Cloud's icons are.
inline constexpr std::string_view kGcpLibrary = "gcp";

namespace plantuml {
    struct Parser;
    /// Makes the element `key`, imported from the icon macro `macro`, the gcp kind the macro names,
    /// when the diagram includes a Google Cloud set and the macro is one of its icons: the kind
    /// draws the icon, so the element's shape and icon properties go, and a classifier that only
    /// repeats the product's name goes too. Whether it did; anything else is left as it is.
    bool gcp_kind(Parser& parser, const std::string& key, std::string_view macro);
} // namespace plantuml

namespace structurizr {
    struct IrElement;
    /// The gcp kinds of a workspace's elements. `write` makes an element the gcp kind its Google
    /// Cloud theme tag names, and drops that tag (the kind says it). Left as it is: an instance
    /// (drawn as what it is an instance of), a person, a deployment node that says how many
    /// `instances` it has (a c4 kind's fact), and an element with no such tag. The library's alias
    /// is taken in `finish`, once every element has its id, so that a workspace's own `gcp` keeps
    /// it.
    class GcpKinds {
    public:
        /// `b` outlives it.
        explicit GcpKinds(ModelBuilder& b)
            : b_(b)
        {
        }
        /// Whether it gave the element a gcp kind.
        bool write(const IrElement& e, ElementInit& init);
        /// Imports the gcp library when a kind of it was used, and renames the kinds when its alias
        /// had to be another.
        void finish();

    private:
        ModelBuilder& b_;
        /// The elements written as gcp kinds, by key.
        std::vector<std::string> keys_;
    };
} // namespace structurizr

} // namespace dd::io
