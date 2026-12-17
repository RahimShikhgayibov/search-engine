#pragma once

// Downloading one URL with libcurl. Private to the crawl module.

#include <chrono>
#include <string>

namespace search::crawl {

struct FetchResult {
    long status = 0;            ///< HTTP status, e.g. 200 or 404 (0 = no answer)
    std::string final_url;      ///< after redirects
    std::string content_type;   ///< e.g. "text/html; charset=utf-8"
    std::string body;
    std::string error;          ///< non-empty when the request failed
};

struct FetchOptions {
    std::string user_agent;
    std::chrono::seconds timeout{15};
    std::size_t max_bytes = 5 * 1024 * 1024;
};

/// GET with redirects followed (at most 5, http/https only), compressed
/// answers accepted, and the body cut off (error) past max_bytes.
[[nodiscard]] FetchResult fetch(const std::string& url, const FetchOptions& options);

}  // namespace search::crawl
