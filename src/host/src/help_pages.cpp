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

std::string help_page_url(const HelpPage& page)
{
    std::string url = DIADRAW_WEBSITE_URL;
    if (!url.ends_with('/')) {
        url += '/';
    }
    url += page.path;
    return url;
}

} // namespace dd::host
