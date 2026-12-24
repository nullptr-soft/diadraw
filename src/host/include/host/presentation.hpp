#pragma once

#include <optional>
#include <string>

#include "diadraw/canvas/canvas.hpp"

namespace dd::host {

class Document;

/// Keep the editor on its own view until exit. Borrow its page when presenting that view,
/// and hold at most one other drawing. Never retain a reference across event callbacks.
class Presentation {
public:
    explicit Presentation(const Document& document);
    bool step(Document& document, bool forward);
    [[nodiscard]] const std::optional<draw::DisplayList>& page(const canvas::Canvas& editor) const;
    [[nodiscard]] const std::string& caption() const { return caption_; }
    /// Choose the last view if still present. Returns whether to refresh the editor.
    bool finish(Document& document);

private:
    void set_caption(const Document& document);
    std::string original_, current_, caption_;
    std::optional<draw::DisplayList> slide_;
};

struct PageFit {
    double scale, x, y;
};

/// Scale the whole page, including small drawings, to the available space above the controls.
[[nodiscard]] std::optional<PageFit> fit_page(
    double page_width, double page_height, double width, double height);

} // namespace dd::host
