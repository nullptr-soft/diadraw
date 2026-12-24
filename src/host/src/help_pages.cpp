#include "host/help_pages.hpp"

#include <algorithm>

#ifndef DIADRAW_WEBSITE_URL
#error "DIADRAW_WEBSITE_URL is set by src/host/CMakeLists.txt"
#endif

namespace dd::host {

const HelpPage* find_help_page(std::string_view id)
{
    // An iterator of std::array is a pointer in libstdc++ and libc++, but a class in MSVC's
    // library.
    const auto page = std::ranges::find(kHelpPages, id, &HelpPage::id);
    return page == kHelpPages.end() ? nullptr : &*page;
}

std::string website_url()
{
    std::string out = DIADRAW_WEBSITE_URL;
    if (!out.ends_with('/')) {
        out += '/';
    }
    return out;
}

std::string HelpPage::url() const
{
    auto out = website_url();
    out += path;
    return out;
}

} // namespace dd::host
