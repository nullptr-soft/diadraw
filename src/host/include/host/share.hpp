#pragma once

#include <cstddef>
#include <string>
#include <string_view>

#include "diadraw/base/result.hpp"

namespace dd::host {

/// The web decoder's limit on uncompressed UTF-8 bytes (apps/web/src/share.ts).
inline constexpr std::size_t kMaxSharedSourceBytes = 8U << 20;
inline constexpr std::string_view kShareDetail = "Anyone with the link can read the entire diagram "
                                                 "source, including comments and unsaved edits. "
                                                 "The link opens a copy in the DiaDraw web app.";

/// File › Share Link. Encode the current editor contents locally, even while the text has errors.
[[nodiscard]] Result<std::string> share_link(std::string_view source);

} // namespace dd::host
