#pragma once

// `style` blocks and themes as inspector fields, and the operations that write the fields back.
//
// The element inspector's Shared styles field lists the blocks that apply to the element; the
// document inspector (nothing selected) has the document's and the view's theme, every block,
// and the keys and style rules of the declared theme the view is drawn with. Each field is text,
// as in the element inspector; committing one becomes one operation (one undo step) that patches
// only the blocks, entries and statements that changed.

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "diadraw/base/result.hpp"
#include "diadraw/model/operations.hpp"

namespace dd::host {

/// Style blocks as text, one `selector: key=value;…` per line in document order:
/// `container: fill=#438dd5;stroke=#3c7fc0`, `tag "external": dashed=1`, `relationship: …`.
std::string style_lines(const std::vector<StyleRule>& rules, const std::vector<std::size_t>& shown);
/// Reads lines written as `style_lines` writes them; empty lines are skipped.
Result<std::vector<StyleRule>> parse_style_lines(std::string_view text);

/// The operation that turns the blocks at `shown` (indices into `rules`, ascending) into
/// `wanted`: blocks are matched by selector, changed ones are updated in place, dropped ones
/// removed and new ones added after the last shown block. Nothing when nothing changes.
std::optional<Operation> style_operation(const std::vector<StyleRule>& rules,
    const std::vector<std::size_t>& shown, std::vector<StyleRule> wanted);

/// The block that names an element or a named relationship by its id and nothing else
/// (`style shop.db { … }`), whose keys the inspector's Shape and Style fields edit; none when the
/// item has none (or the id is also a kind in use, so the block styles the kind).
std::optional<std::size_t> own_style(const Model& model, std::string_view id);
/// The operation that makes `id`'s own block say `wanted`: adds it after the other blocks,
/// updates it, or removes it when `wanted` is empty. Nothing when it already says that; an error
/// when `id` is also a kind in use, which only a document with an error can have (a kind's name
/// is not an id).
Result<std::optional<Operation>> own_style_operation(
    const Model& model, std::string_view id, const Style& wanted);

/// The indices of the blocks that apply to an element, in document order, but for its own block.
/// A kind's block applies to the kinds built on it: `library` says what a library's kinds are
/// built on (kind_bases of the document's LibraryArt); without it, the built-in libraries'.
std::vector<std::size_t> styles_for(
    const Model& model, const Element& element, const KindBaseResolver& library = { });
/// The element inspector's Shared styles field.
std::string shared_styles(
    const Model& model, const Element& element, const KindBaseResolver& library = { });
/// The operation for a typed Shared styles field; an error when a line does not apply to the
/// element or cannot be read.
Result<std::optional<Operation>> shared_styles_operation(const Model& model, const Element& element,
    std::string_view typed, const KindBaseResolver& library = { });

/// The document inspector's fields, as text.
struct DocumentFields {
    /// The model's title (`model "Shop"`); empty when it has none.
    std::string title;
    /// The model's description, its lines as they are; empty when it has none.
    std::string description;
    /// The document's `theme`; empty when it has none.
    std::string theme;
    /// The current view's own `theme`; empty when it uses the document's.
    std::string view_theme;
    /// The current view's `notation` (`alias:name`); empty when it draws the libraries' own way.
    std::string view_notation;
    /// Every `style` block, as `style_lines` writes them.
    std::string styles;
    /// The declared theme the current view is drawn with, whose keys follow; empty when the view
    /// uses a built-in or library theme. Not editable.
    std::string declared;
    /// Its `extends`.
    std::string extends;
    /// Its theme-wide keys, one `key=value` per line.
    std::string theme_keys;
    /// Its `style` rules, as `style_lines` writes them (`*: fill=#ffffff`, `relationship:
    /// stroke=#555555`).
    std::string theme_rules;
    bool operator==(const DocumentFields&) const = default;
};

/// The theme a view is drawn with: its own, else the document's; nothing for `default`.
std::optional<std::string> view_theme(const Model& model, const std::string& view);
DocumentFields document_fields(const Model& model, const std::string& view);
/// The operation for typed document fields (compared with the model's). A title or description
/// typed empty, or with blanks only, clears it. A theme name that is neither built in, declared
/// nor a library's declares a new theme extending the one it replaces.
Result<std::optional<Operation>> document_operation(
    const Model& model, const std::string& view, const DocumentFields& typed);

} // namespace dd::host
