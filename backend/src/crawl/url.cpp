// URLs are parsed with libcurl's URL API, which follows the URL standard
// (relative links, "..", percent-encoding, default ports) so we don't have
// to get those corner cases right by hand.

#include "search/crawl/url.hpp"

#include <algorithm>
#include <cctype>
#include <memory>

#include <curl/curl.h>

namespace search::crawl {

namespace {

// RAII wrappers: libcurl hands out C objects that must be freed with its
// own functions. unique_ptr with a custom deleter frees them automatically.
struct UrlDeleter {
    void operator()(CURLU* url) const { curl_url_cleanup(url); }
};
struct CurlStringDeleter {
    void operator()(char* text) const { curl_free(text); }
};
using UrlHandle = std::unique_ptr<CURLU, UrlDeleter>;
using CurlString = std::unique_ptr<char, CurlStringDeleter>;

std::optional<std::string> get_part(CURLU* url, CURLUPart part) {
    char* raw = nullptr;
    if (curl_url_get(url, part, &raw, 0) != CURLUE_OK) {
        return std::nullopt;
    }
    const CurlString owned(raw);
    return std::string(owned.get());
}

bool is_http(CURLU* url) {
    const auto scheme = get_part(url, CURLUPART_SCHEME);
    return scheme && (*scheme == "http" || *scheme == "https");
}

}  // namespace

std::optional<UrlParts> parse_url(std::string_view url) {
    const UrlHandle handle(curl_url());
    const std::string text(url);  // libcurl wants a NUL-terminated string
    if (!handle || curl_url_set(handle.get(), CURLUPART_URL, text.c_str(), 0) != CURLUE_OK || !is_http(handle.get())) {
        return std::nullopt;
    }
    auto host = get_part(handle.get(), CURLUPART_HOST);
    if (!host || host->empty()) {
        return std::nullopt;
    }
    UrlParts parts;
    parts.scheme = *get_part(handle.get(), CURLUPART_SCHEME);
    // Host names are case-insensitive: "Learn.Microsoft.com" is the same site.
    std::ranges::transform(*host, host->begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    parts.host = std::move(*host);
    parts.port = get_part(handle.get(), CURLUPART_PORT).value_or("");
    parts.path = get_part(handle.get(), CURLUPART_PATH).value_or("/");
    if (parts.path.empty()) parts.path = "/";
    return parts;
}

std::optional<std::string> resolve_url(std::string_view base, std::string_view href) {
    const UrlHandle handle(curl_url());
    const std::string base_text(base);
    const std::string href_text(href);
    if (!handle || curl_url_set(handle.get(), CURLUPART_URL, base_text.c_str(), 0) != CURLUE_OK) {
        return std::nullopt;
    }
    // Setting a second URL on the same handle resolves it against the
    // first one, exactly like a link on that page. CURLU_URLENCODE fixes
    // spaces and other characters that are not allowed in URLs.
    if (curl_url_set(handle.get(), CURLUPART_URL, href_text.c_str(), CURLU_URLENCODE) != CURLUE_OK ||
        !is_http(handle.get())) {
        return std::nullopt;
    }
    curl_url_set(handle.get(), CURLUPART_FRAGMENT, nullptr, 0);  // drop "#..."
    return get_part(handle.get(), CURLUPART_URL);
}

std::string directory_of(std::string_view path) {
    const auto slash = path.find_last_of('/');
    if (slash == std::string_view::npos) return "/";
    return std::string(path.substr(0, slash + 1));
}

}  // namespace search::crawl
