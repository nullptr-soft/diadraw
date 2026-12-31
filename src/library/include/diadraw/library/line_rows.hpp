#pragma once

// Names written in an element's compartment and lines that say the same: a UML component's
// `provided "IOrders"` and its `uml:provides` line to that interface. A relationship kind's
// manifest entry says which compartment of its source names its target (`row`), and a notation of
// the library which kinds are drawn as such rows (`listed`).

#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "diadraw/library/library.hpp"
#include "diadraw/model/model.hpp"

namespace dd::library {

/// The manifests of the libraries `model` uses, by alias: what `given` has (ParseOptions's), else
/// the built-in ones. `model` must outlive it.
[[nodiscard]] LibraryLookup known_manifests(const Model& model, LibraryLookup given);
LibraryLookup known_manifests(Model&&, LibraryLookup) = delete;

/// Which compartments the lines of a model name their targets in. Each kind is looked up once.
/// `bases` is what the libraries' kinds are built on. `model` and the manifests must outlive it and
/// stay as they are.
class LineRows {
public:
    LineRows(const Model& model, LibraryLookup manifests, KindBaseResolver bases);
    LineRows(Model&&, LibraryLookup, KindBaseResolver) = delete;

    /// Where a line's target may be written by name.
    struct Row {
        const Element* element; ///< the line's source, or the element its port is on
        std::string_view compartment;
    };
    /// The row of `r`, or nothing when its kind has none or an end is no element.
    [[nodiscard]] std::optional<Row> of(const Relationship& r);
    /// Whether a notation of its library draws `e` as rows (`listed`), as its kind is or is built
    /// on.
    [[nodiscard]] bool lists(const Element& e);

private:
    const Model& model_;
    LibraryLookup manifests_;
    KindTable kinds_;
    std::map<std::string, std::string, std::less<>> lines_; ///< compartments; empty for none
    std::map<std::string, bool, std::less<>> listed_;
};

/// A name written in a compartment that an element the model has goes by, with no line of the kind
/// that says so between the two.
struct UnjoinedName {
    ElementId element;
    std::string compartment;
    std::string name;
    ElementId target; ///< the first element of that name
    std::string line; ///< the kind of line to write, `alias:kind`
};
/// The names of `model`'s own elements (not imported ones) that no line joins to the element they
/// name, in the order written, a name once for each compartment. A name no `listed` element has is
/// not one. The line of a port joins the element it is on.
[[nodiscard]] std::vector<UnjoinedName> unjoined_names(
    const Model& model, const LibraryLookup& manifests, const KindBaseResolver& bases);

} // namespace dd::library
