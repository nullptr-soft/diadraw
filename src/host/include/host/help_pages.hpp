#pragma once

// Help's pages on the website: Concepts, the tutorial, the language reference, the user guide and
// the libraries. Every app's Help menu (the web app's Help tab) lists them in this order and opens
// each in the browser. The web app keeps its own copy of the list (src/apps/web/src/help-pages.ts),
// whose tests check it against this one: they read each entry's id, title and path, so keep each
// entry's fields in that order, as string literals.

#include <array>
#include <string>
#include <string_view>

namespace dd::host {

/// The configured website address with a trailing slash.
[[nodiscard]] std::string website_url();

/// One page of the website that Help opens.
struct HelpPage {
    std::string_view id; ///< `language`: the page's name in code and in the GTK app's action
    std::string_view title; ///< `Language Reference`: the item in the native Help menus
    std::string_view path; ///< `reference/dsl/`: where the page is, under the website's address
    std::string_view about; ///< what the page is for: the item's tooltip

    /// The address of this page on the website: the website's address, set at build time
    /// (DIADRAW_WEBSITE_URL, by default `https://nullptr-soft.github.io/diadraw/`), then the page's
    /// path.
    [[nodiscard]] std::string url() const;
};

/// The pages, in the Help menus' order.
inline constexpr std::array<HelpPage, 5> kHelpPages { {
    { "concepts", "DiaDraw in Nine Ideas", "concepts/",
        "What a DiaDraw document is made of, in nine ideas, each drawn from text" },
    { "tutorial", "Tutorial", "tutorial/", "Build a diagram of an online shop step by step" },
    { "language", "Language Reference", "reference/dsl/",
        "Everything the text can say, with examples" },
    { "guide", "User Guide", "reference/guide/",
        "What the app's features are for and how to use them" },
    { "libraries", "Libraries", "reference/libraries/",
        "The libraries of element kinds (UML, ER, BPMN, C4, AWS, Google Cloud…) and writing your "
        "own" },
} };

/// The page called `id`, or nothing.
[[nodiscard]] const HelpPage* find_help_page(std::string_view id);

} // namespace dd::host
