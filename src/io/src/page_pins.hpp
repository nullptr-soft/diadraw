#pragma once

// The pins of a fixed view as a file writes places, all from the page's corner, for the importers
// and the exporters. A view writes a nested one from its container's corner. Private to the module.

#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "diadraw/layout/layout.hpp"
#include "diadraw/model/model.hpp"
#include "diadraw/render/svg.hpp"

namespace dd::io {

/// Converts the pins of a model's fixed views. A file can have thousands of pages, so what the
/// views share is worked out once, and a page that names its elements, as most importers write
/// them, costs what is on it and not what is in the model.
class PagePins {
public:
    /// The model must outlive this and keep its elements, lines, kinds and styles; its views may
    /// change.
    explicit PagePins(const Model& model);
    PagePins(const PagePins&) = delete;
    PagePins& operator=(const PagePins&) = delete;

    /// The hints of `view`, whose pins are all measured from the page, with each nested one from
    /// its container. A container the page gives no place, but whose contents it does, is pinned
    /// where it is drawn round them. Nothing when no pin is nested.
    [[nodiscard]] std::optional<std::vector<LayoutHint>> from_page(const View& view);
    /// The other way round: the hints of `view` with every pin measured from the page, upright.
    [[nodiscard]] std::vector<LayoutHint> to_page(const View& view);

private:
    /// Whether `view` is fixed and pins something that has a parent.
    [[nodiscard]] bool nests(const View& view) const;
    /// What each element of the view is drawn in (PinFrames), for those pinned and what is round
    /// them.
    [[nodiscard]] PinFrames frames(const View& view);
    /// Whether an element stands on a spot of its parent's box, whatever its pin says.
    [[nodiscard]] bool adorns(std::string_view id);
    /// The view resolved and drawn in its notation, with the art it is drawn with.
    [[nodiscard]] std::optional<ResolvedView> drawn(const View& view);
    /// How the elements of a view are measured, with the shapes and kinds of its notation.
    [[nodiscard]] Measure measure(const View& view);
    /// The drawings of the libraries the document uses, looked up at the first call. Only built-in
    /// libraries are found.
    [[nodiscard]] const LibraryArt& art();
    /// The model with only what a view that names its elements draws, or the whole model for one
    /// that picks them another way.
    [[nodiscard]] const Model& around(const View& view);
    void add_to_page(std::string_view id);

    const Model& model_;
    KindBaseResolver bases_;
    /// The model's kinds, styles and libraries, with the elements, lines and view of one page.
    Model page_;
    /// The lines from each element, made for the first view with a notation, which can draw an
    /// element outside its parent.
    std::optional<std::unordered_map<std::string_view, std::vector<std::string_view>>> lines_from_;
    std::optional<NamedLooks> looks_; ///< made when first asked for
    std::optional<LibraryArt> art_; ///< of the built-in libraries, made when first asked for
};

} // namespace dd::io
