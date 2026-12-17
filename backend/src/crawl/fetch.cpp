#include "fetch.hpp"

#include <memory>
#include <mutex>

#include <curl/curl.h>

namespace search::crawl {

namespace {

/// libcurl must be initialised once per program before any thread uses it.
void init_curl_once() {
    static std::once_flag once;
    std::call_once(once, [] { curl_global_init(CURL_GLOBAL_DEFAULT); });
}

struct EasyDeleter {
    void operator()(CURL* handle) const { curl_easy_cleanup(handle); }
};

struct Sink {
    std::string* body;
    std::size_t max_bytes;
    bool too_big = false;
};

/// libcurl calls this with each piece of the answer as it arrives.
std::size_t on_data(char* data, std::size_t size, std::size_t count, void* user) {
    auto* sink = static_cast<Sink*>(user);
    const std::size_t bytes = size * count;
    if (sink->body->size() + bytes > sink->max_bytes) {
        sink->too_big = true;
        return 0;  // returning less than given makes libcurl stop the transfer
    }
    sink->body->append(data, bytes);
    return bytes;
}

}  // namespace

FetchResult fetch(const std::string& url, const FetchOptions& options) {
    init_curl_once();
    FetchResult result;

    const std::unique_ptr<CURL, EasyDeleter> curl(curl_easy_init());
    if (!curl) {
        result.error = "could not start a request";
        return result;
    }

    Sink sink{.body = &result.body, .max_bytes = options.max_bytes};
    CURL* h = curl.get();
    curl_easy_setopt(h, CURLOPT_URL, url.c_str());
    curl_easy_setopt(h, CURLOPT_USERAGENT, options.user_agent.c_str());
    curl_easy_setopt(h, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(h, CURLOPT_MAXREDIRS, 5L);
    curl_easy_setopt(h, CURLOPT_PROTOCOLS_STR, "http,https");
    curl_easy_setopt(h, CURLOPT_REDIR_PROTOCOLS_STR, "http,https");
    curl_easy_setopt(h, CURLOPT_TIMEOUT, static_cast<long>(options.timeout.count()));
    curl_easy_setopt(h, CURLOPT_CONNECTTIMEOUT, 10L);
    curl_easy_setopt(h, CURLOPT_ACCEPT_ENCODING, "");  // accept gzip/deflate/br
    curl_easy_setopt(h, CURLOPT_NOSIGNAL, 1L);          // required when used from threads
    curl_easy_setopt(h, CURLOPT_WRITEFUNCTION, on_data);
    curl_easy_setopt(h, CURLOPT_WRITEDATA, &sink);

    const CURLcode code = curl_easy_perform(h);
    if (sink.too_big) {
        result.error = "page is too large";
    } else if (code != CURLE_OK) {
        result.error = curl_easy_strerror(code);
    }

    curl_easy_getinfo(h, CURLINFO_RESPONSE_CODE, &result.status);
    if (char* effective = nullptr; curl_easy_getinfo(h, CURLINFO_EFFECTIVE_URL, &effective) == CURLE_OK && effective) {
        result.final_url = effective;
    }
    if (char* type = nullptr; curl_easy_getinfo(h, CURLINFO_CONTENT_TYPE, &type) == CURLE_OK && type) {
        result.content_type = type;
    }
    return result;
}

}  // namespace search::crawl
