#include "host/presentation.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>

#include "host/document.hpp"

namespace dd::host {

Presentation::Presentation(const Document& document)
    : original_(document.view())
    , current_(original_)
{
    set_caption(document);
}

void Presentation::set_caption(const Document& document)
{
    const auto& views = document.views();
    caption_ = current_;
    if (views.size() > 1) {
        auto at = std::ranges::find(views, current_);
        if (at != views.end()) {
            caption_ += "  " + std::to_string(at - views.begin() + 1) + " / "
                + std::to_string(views.size());
        }
    }
}

bool Presentation::step(Document& document, bool forward)
{
    const auto& views = document.views();
    if (views.size() < 2) {
        return false;
    }
    auto at = std::ranges::find(views, current_);
    if (at == views.end()) {
        return false;
    }
    if (forward) {
        current_ = std::next(at) == views.end() ? views.front() : *std::next(at);
    } else {
        current_ = at == views.begin() ? views.back() : *std::prev(at);
    }
    slide_.reset();
    if (current_ != original_) {
        if (auto render = document.session().render(current_)) {
            slide_ = canvas::render_page(*render);
        }
    }
    set_caption(document);
    return true;
}

const std::optional<draw::DisplayList>& Presentation::page(const canvas::Canvas& editor) const
{
    return current_ == original_ ? editor.page() : slide_;
}

bool Presentation::finish(Document& document)
{
    slide_.reset();
    const auto& views = document.views();
    if (current_ == document.view() || std::ranges::find(views, current_) == views.end()) {
        return false;
    }
    document.choose_view(current_);
    return true;
}

std::optional<PageFit> fit_page(double page_width, double page_height, double width, double height)
{
    for (double size : { page_width, page_height, width, height }) {
        if (!(size > 0) || !std::isfinite(size)) {
            return std::nullopt;
        }
    }
    const double scale = std::min(width / page_width, height / page_height);
    if (!(scale > 0) || !std::isfinite(scale)) {
        return std::nullopt;
    }
    return PageFit { scale, (width - page_width * scale) / 2, (height - page_height * scale) / 2 };
}

} // namespace dd::host
