#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace search::crawl {

/// What the crawler takes from one HTML page.
struct HtmlPage {
    std::string title;               ///< <title>, else the first <h1>
    std::string text;                ///< visible text, one paragraph per line
    std::vector<std::string> links;  ///< href of every <a>, as written
    bool noindex = false;            ///< <meta name="robots" content="noindex">
    bool nofollow = false;           ///< <meta name="robots" content="nofollow">
};

/// Parses HTML with gumbo (Google's HTML5 parser: it copes with broken
/// pages the way browsers do) and keeps what a reader sees:
///   - text of the page, without <script>, <style>, <nav>, <svg>, ...
///   - line breaks around blocks (<p>, <div>, <li>, <h1>, <br>, ...)
///   - HTML entities decoded ("&amp;" -> "&")
[[nodiscard]] HtmlPage parse_html(std::string_view html);

}  // namespace search::crawl
