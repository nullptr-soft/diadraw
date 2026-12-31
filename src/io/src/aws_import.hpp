#pragma once

// AWS's services, resources and groups as the aws library's kinds, in the PlantUML and Structurizr
// importers: a macro of PlantUML's AWS sets (`Lambda(fn, "Handler")`, `VPCGroup(vpc) {`) and an
// element tagged by Structurizr's AWS themes (`Amazon Web Services - Lambda`) become `aws:lambda`
// and `aws:vpc`. Another look of a kind (an alternate icon, AWS's user icons) is that kind with an
// aws shape; a service the library does not list, and a category icon, is `aws:service` with its
// category. AWS's coloured generic groups are the built-in group with AWS's colour. The names are
// generated into aws_names.inc (tools/gen/aws_import_names.mjs).

#include <string>
#include <string_view>
#include <vector>

#include "diadraw/io/builder.hpp"

namespace dd::io {

/// The built-in library whose kinds AWS's icons are.
inline constexpr std::string_view kAwsLibrary = "aws";

namespace plantuml {
    struct Parser;
    /// Makes the element `key`, imported from the icon macro `macro`, the aws kind the macro names,
    /// when the diagram includes an AWS set and the macro is one of its icons: the kind draws the
    /// icon, so the element's icon properties go and its shape is the aws shape the macro draws, if
    /// any. A classifier that only repeats the kind's name goes too. An AWS group the macro wrote
    /// without a label (`unlabelled`) is titled with the group's name. Whether it did; anything
    /// else is left as it is. A macro of the older `aws` set that two of its files define (`TOPIC`,
    /// of SNS and of IoT) is the kind of the one the diagram included last before `line`, where it
    /// is used.
    bool aws_kind(Parser& parser, const std::string& key, std::string_view macro, int line,
        bool unlabelled = false);
    /// Whether the icon macro `macro` is one of the PlantUML stdlib's older `aws` set
    /// (`LAMBDAFUNCTION(fn, "Handler", node)`), in a diagram that includes an AWS set: what it
    /// takes after the label is PlantUML's element type, not a technology.
    [[nodiscard]] bool aws_type_argument(const Parser& parser, std::string_view macro);
} // namespace plantuml

namespace structurizr {
    struct IrElement;
    /// The aws kinds of a workspace's elements. `write` makes an element the aws kind its AWS theme
    /// tag names, and drops that tag (the kind says it); a tag that names a built-in kind's AWS
    /// look
    /// (`Users`) keeps the element's kind and gives it the aws shape, a person's too. Left as it
    /// is: an instance (drawn as what it is an instance of), a person with any other tag, a
    /// deployment node that says how many `instances` it has (a c4 kind's fact), and an element
    /// with no such tag. The library's alias is taken in `finish`, once every element has its id,
    /// so that a workspace's own `aws` keeps it.
    class AwsKinds {
    public:
        /// `b` outlives it.
        explicit AwsKinds(ModelBuilder& b)
            : b_(b)
        {
        }
        /// Whether it gave the element an aws kind or shape.
        bool write(const IrElement& e, ElementInit& init);
        /// Imports the aws library when a kind of it was used, and renames the kinds when its alias
        /// had to be another.
        void finish();

    private:
        ModelBuilder& b_;
        /// The elements written with an aws kind or shape, by key.
        std::vector<std::string> keys_;
    };
} // namespace structurizr

} // namespace dd::io
