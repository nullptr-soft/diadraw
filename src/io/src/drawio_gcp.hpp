#pragma once

// What a draw.io drawing means in Google Cloud: the gcp library's kind of a shape from draw.io's
// Google Cloud palettes (gcp3's 2025 icons, gcp2's and the first set's product icons, gcp2's
// product cards and zones), and the tag a Google Cloud path's colour says. The gcp library's own
// manifest names the products, so a label that names one ("Cloud SQL", "Kubernetes Engine")
// finds it. See docs/decisions/drawios-google-cloud-shapes-are-read-as-the-gcp-kinds.md.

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

namespace dd::io::drawio_gcp {

using drawio::Values;

/// One vertex of a page, as the reader needs it.
using Vertex = drawio_cloud::Vertex;

/// What a vertex stands for.
struct Meaning {
  /// A gcp kind without its alias (`cloudsql`, `product`, `region`), or with `library` false a
  /// built-in kind (`group`).
  std::string kind;
  bool library = true;
  std::optional<std::string> category;  // gcp:product's `category` fact
  /// The element's name, when the label says more than it (a card's first line) or only the
  /// product (an empty name: the kind draws the product); none keeps the label as the name.
  std::optional<std::string> name;
  std::optional<std::string> classifier;   // gcp:product's: the product the label names
  std::optional<std::string> description;  // a card's lines between its name and its product
  std::optional<std::string> tag;          // a zone's: `on-premises`, `optional`, `account`, `firewall`
  /// A product: the kind draws Google's icon, so draw.io's look of the card or icon is dropped.
  bool product = false;
  /// A zone: it holds the boxes drawn inside it.
  bool zone = false;
};

/// What a page's vertices mean in Google Cloud. Empty on a page that draws no shape of draw.io's
/// Google Cloud palettes (`google`).
struct Page {
  std::map<std::string, Meaning, std::less<>> meanings;  // by cell id
  /// Cells read into the cell they are drawn on (a card's icon, the Google Cloud logo on its
  /// zone), by cell id, with that cell's id: they are no element of their own.
  std::map<std::string, std::string, std::less<>> absorbed;
  /// For a cell drawn inside a zone that is not its draw.io parent (a sibling of it), that zone's
  /// cell id: the smallest that holds it whole.
  std::map<std::string, std::string, std::less<>> holder;
  /// Whether the page draws a shape of draw.io's Google Cloud palettes (an icon, a pictogram, the
  /// Google Cloud logo): only then are its pictures, zones and path colours read.
  bool google = false;
};

/// Reads a page; only a page that draws a shape of draw.io's Google Cloud palettes (`google`).
/// A zone (draw.io's Google Cloud zone palette: a box with no outline, filled with one of its
/// colours) is a boundary kind by its fill, else by its label (`Region`, `Zone 1`), else a group
/// when it holds something; a product card (a box holding only an icon) is the product its icon
/// or label names; an icon of draw.io's Google Cloud palettes is its product. Linear in the page,
/// but for the zones: O(cells × zones).
[[nodiscard]] Page read_page(std::span<const Vertex> vertices);

/// Makes `init`, read from a vertex as draw.io drew it, the element `meaning` says, its kind of
/// the gcp library under `alias` (unused for a built-in kind). A product drops draw.io's look and
/// keeps no `drawio.style`, so it is drawn and exported as any gcp element; a zone keeps its look.
void apply(ElementInit& init, const Meaning& meaning, std::string_view alias);

/// The tags a line's colour and dashes say on a Google Cloud page, as draw.io's Google Cloud
/// paths draw them: grey `secondary`, dotted `optional`, green `success`, red `failure`; the blue
/// primary path and any other line none.
[[nodiscard]] std::vector<std::string> line_tags(const Values& style);

/// What the export writes for an element of a gcp kind: draw.io's gcp3 icon for a product (its
/// own for a core product, its category's for the rest) with the name, the description and the
/// product as the label's lines, so the import reads it back as the same element; Google's zone
/// for a boundary kind. `kind` is without its alias (`cloudsql`). None for a kind of another
/// library, or no kind of gcp.
struct Cell {
  std::string style;
  std::string label;
  /// The Google Cloud logo's style, for draw.io's Google Cloud zone (gcp:cloud); empty for none.
  std::string logo;
};
[[nodiscard]] std::optional<Cell> vertex_cell(std::string_view kind, const std::string& name,
                                              std::span<const std::string> classifiers,
                                              const std::optional<std::string>& description, const Facts& facts,
                                              bool container);

}  // namespace dd::io::drawio_gcp
