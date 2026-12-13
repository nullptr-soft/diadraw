#pragma once

// What a draw.io drawing means in AWS: the aws library's kind of a shape from draw.io's AWS
// palettes (mxgraph.aws4's resource icons, product icons, plain resource shapes and groups, and
// the legacy mxgraph.aws3's shapes), and the AWS group a plain box on an AWS page is drawn as
// (an Availability Zone, a security group, a generic group). The aws library's own manifest
// names the services and resources, so a label that names one ("Amazon S3", "Lambda function")
// is that kind's own. See docs/decisions/drawios-aws-shapes-are-read-as-the-aws-kinds.md.

#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "diadraw/io/builder.hpp"
#include "diadraw/model/model.hpp"
#include "drawio_cloud.hpp"
#include "drawio_style.hpp"

namespace dd::io::drawio_aws {

using drawio::Values;
/// One vertex of a page, as the Google Cloud reader takes it too.
using Vertex = drawio_cloud::Vertex;

/// What a vertex stands for.
struct Meaning {
  /// An aws kind without its alias (`lambda`, `s3bucket`, `region`), or with `library` false a
  /// built-in kind (`person`, `database`, `group`).
  std::string kind;
  bool library = true;
  /// The aws library's shape that draws it (`users`, `aurorainstancealternate`): another look
  /// of the kind.
  std::optional<std::string> shape;
  std::optional<std::string> category;  // aws:service's `category` fact
  /// The element's name, when the label says more than it or only the kind (an empty name: the
  /// kind draws its own label); none keeps the label as the name.
  std::optional<std::string> name;
  std::optional<std::string> classifier;   // aws:service's service, or what follows the kind
  std::optional<std::string> description;  // a label's lines between its name and its kind
  /// An icon: the kind draws AWS's icon, so draw.io's look of it is dropped.
  bool icon = false;
  /// A group: it holds the boxes drawn inside it. One of AWS's draws as its kind does (draw.io's
  /// look of it is dropped); the built-in group keeps draw.io's look.
  bool group = false;
};

/// What a page's vertices mean in AWS. Empty on a page that draws no shape of draw.io's AWS
/// palettes (`aws`).
struct Page {
  std::map<std::string, Meaning, std::less<>> meanings;  // by cell id
  /// For a cell drawn inside a group that is not its draw.io parent (a sibling of it, as draw.io's
  /// Availability Zone and security group boxes are drawn), that group's cell id: the smallest
  /// that holds it whole.
  std::map<std::string, std::string, std::less<>> holder;
  /// Whether the page draws a shape of draw.io's AWS palettes (mxgraph.aws4 or mxgraph.aws3):
  /// only then are its plain boxes read as AWS groups.
  bool aws = false;
};

/// Reads a page; only a page that draws a shape of draw.io's AWS palettes (`aws`). An icon of
/// those palettes is the kind its name gives (a category icon the kind its label names, else
/// aws:service of that category); a group shape the group kind its icon gives; a plain box with
/// the look of the AWS palette's Availability Zone, security group or generic group that group,
/// when its look or label says so or it holds something. Linear in the page, but for the groups:
/// O(cells × groups).
[[nodiscard]] Page read_page(std::span<const Vertex> vertices);

/// Makes `init`, read from a vertex as draw.io drew it, the element `meaning` says, its kind of
/// the aws library under `alias` (a built-in kind keeps its own name, and a shape is the aws
/// library's under `alias` too). An icon drops draw.io's look and keeps no `drawio.style`, so it
/// is drawn and exported as any aws element; a group keeps its look.
void apply(ElementInit& init, const Meaning& meaning, std::string_view alias);

/// What the export writes for an element of an aws kind (`kind` without its alias, `lambda`), or
/// one an aws shape draws (`shape` without its alias, `users`; empty for none): draw.io's aws4
/// resource icon for a service, its plain resource shape for a resource or a shape, with the
/// name, the description and the kind's label as the label's lines, so the import reads it back
/// as the same element; draw.io's AWS group for a group kind or a service holding others. A
/// kind without a draw.io shape of its own goes as its category's icon, labelled with the kind.
/// An aws shape that is a look of another kind than the element's is not written: the kind is.
/// Classifiers follow the kind's label ("Amazon RDS: MySQL 8"), several joined by commas. Not
/// read back as itself: aws:service holding others, written as a generic group labelled with its
/// name over its classifier, which reads back as the service its classifier names, if any, else
/// a `group`; several classifiers, which read back as one; the classifiers of an item drawn with
/// an aws shape, which are not written. None for a kind of another library and no aws shape.
struct Cell {
  std::string style;
  std::string label;
  /// An icon: it keeps its aspect.
  bool icon = false;
};
[[nodiscard]] std::optional<Cell> vertex_cell(std::string_view kind, std::string_view shape, const std::string& name,
                                              std::span<const std::string> classifiers,
                                              const std::optional<std::string>& description, const Facts& facts,
                                              bool container);

}  // namespace dd::io::drawio_aws
