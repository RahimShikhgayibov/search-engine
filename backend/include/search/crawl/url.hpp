#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace search::crawl {

/// The parts of a URL the crawler needs.
struct UrlParts {
    std::string scheme;  ///< "http" or "https"
    std::string host;    ///< lowercase, e.g. "learn.microsoft.com"
    std::string port;    ///< only when written in the URL, e.g. "8080"
    std::string path;    ///< e.g. "/en-us/dotnet/csharp/" ("/" if empty)

    /// "https://learn.microsoft.com" or "http://127.0.0.1:8080": the site
    /// itself. Two URLs are on the same site when their origins are equal.
    [[nodiscard]] std::string origin() const { return scheme + "://" + host + (port.empty() ? "" : ":" + port); }
};

/// Parses an absolute http(s) URL. nullopt for anything else
/// ("mailto:...", "javascript:...", "ftp://...", nonsense).
[[nodiscard]] std::optional<UrlParts> parse_url(std::string_view url);

/// Resolves a link found on a page against the page's address, the way a
/// browser does, and drops the "#fragment" (same page, different spot):
///
///   base "https://a.org/docs/intro.html"
///   "setup.html"       -> "https://a.org/docs/setup.html"
///   "../blog/"         -> "https://a.org/blog/"
///   "/about#team"      -> "https://a.org/about"
///   "https://b.org/x"  -> "https://b.org/x"
///
/// nullopt when the result is not an http(s) URL.
[[nodiscard]] std::optional<std::string> resolve_url(std::string_view base, std::string_view href);

/// The "folder" of a path: "/docs/intro.html" -> "/docs/", "/docs/" -> "/docs/",
/// "" -> "/". The crawler stays inside the start page's folder.
[[nodiscard]] std::string directory_of(std::string_view path);

}  // namespace search::crawl
