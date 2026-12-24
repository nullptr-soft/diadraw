#include "host/share.hpp"

#include "diadraw/io/codec.hpp"
#include "host/help_pages.hpp"

namespace dd::host {

Result<std::string> share_link(std::string_view source)
{
    if (source.size() > kMaxSharedSourceBytes) {
        return fail("The diagram exceeds the 8 MiB share limit. Share the .draw file instead.");
    }
    auto packed = io::compress_raw(source);
    if (!packed) {
        return packed.error();
    }
    return website_url() + "app/#v1:" + io::base64url(*packed);
}

} // namespace dd::host
