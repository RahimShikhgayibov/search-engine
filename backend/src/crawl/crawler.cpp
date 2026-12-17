#include "search/crawl/crawler.hpp"

#include <algorithm>
#include <cctype>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <stdexcept>
#include <unordered_set>

#include "fetch.hpp"
#include "search/crawl/html.hpp"
#include "search/crawl/robots.hpp"
#include "search/crawl/url.hpp"

namespace search::crawl {

namespace {

constexpr std::chrono::milliseconds kMaxCrawlDelay{10'000};

bool is_html(const std::string& content_type) {
    return content_type.find("text/html") != std::string::npos ||
           content_type.find("application/xhtml") != std::string::npos;
}

/// Addresses that are clearly not web pages (saves a request each).
bool looks_like_a_file(const std::string& path) {
    static const char* const kSkipped[] = {".pdf", ".jpg", ".jpeg", ".png", ".gif", ".svg", ".webp", ".ico",
                                           ".zip", ".gz",  ".tar",  ".mp3", ".mp4", ".avi", ".mov", ".css",
                                           ".js",  ".json", ".xml", ".woff", ".woff2", ".ttf", ".exe", ".dmg"};
    std::string lower = path;
    std::ranges::transform(lower, lower.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return std::ranges::any_of(kSkipped, [&](const char* ext) { return lower.ends_with(ext); });
}

/// Waits, but wakes up at once when a stop is requested.
void polite_pause(std::chrono::milliseconds delay, std::stop_token stop) {
    if (delay.count() <= 0) return;
    std::mutex mutex;
    std::condition_variable_any cv;
    std::unique_lock lock(mutex);
    cv.wait_for(lock, stop, delay, [] { return false; });
}

/// The path plus query of a URL, which is what robots.txt rules match.
std::string path_for_robots(const std::string& url, const UrlParts& parts) {
    const auto query = url.find('?');
    return query == std::string::npos ? parts.path : parts.path + url.substr(query);
}

}  // namespace

Crawler::Crawler(CrawlerOptions options) : options_(std::move(options)) {}

void Crawler::crawl(const std::string& start_url, int max_pages, std::stop_token stop,
                    const std::function<bool(CrawledPage)>& on_page) const {
    const FetchOptions fetch_options{.user_agent = options_.user_agent, .timeout = options_.timeout,
                                     .max_bytes = options_.max_page_bytes};

    const auto start = parse_url(start_url);
    if (!start) throw std::runtime_error("Not a valid http(s) address: " + start_url);

    // 1. robots.txt of the site. Missing or unreadable means "no rules".
    RobotsRules robots;
    const std::string robots_url = start->origin() + "/robots.txt";
    if (const FetchResult r = fetch(robots_url, fetch_options); r.error.empty() && r.status == 200) {
        robots = RobotsRules::parse(r.body, options_.user_agent);
    }
    if (!robots.allows(path_for_robots(start_url, *start))) {
        throw std::runtime_error("The site's robots.txt does not allow crawling this address.");
    }
    const auto delay = std::clamp(std::max(options_.delay, robots.crawl_delay()), std::chrono::milliseconds{0},
                                  kMaxCrawlDelay);

    // 2. Breadth-first walk. `seen` holds every address ever queued, so no
    //    page is loaded twice, even when many pages link to it.
    std::deque<std::string> queue{start_url};
    std::unordered_set<std::string> seen{start_url};
    std::string origin = start->origin();
    std::string folder = directory_of(start->path);
    int pages = 0;
    int requests = 0;
    const int max_requests = max_pages * 5 + 10;  // cap wasted requests (errors, non-HTML)
    bool first = true;

    while (!queue.empty() && pages < max_pages && requests < max_requests && !stop.stop_requested()) {
        const std::string url = queue.front();
        queue.pop_front();

        if (!first) polite_pause(delay, stop);
        if (stop.stop_requested()) break;
        ++requests;
        const FetchResult response = fetch(url, fetch_options);

        if (first) {
            // The start page must work, otherwise the whole crawl fails
            // with a reason the user can read on the Sources page.
            if (!response.error.empty()) throw std::runtime_error("Could not load the start page: " + response.error);
            if (response.status != 200) {
                throw std::runtime_error("The start page answered with HTTP " + std::to_string(response.status) + ".");
            }
            if (!is_html(response.content_type)) throw std::runtime_error("The start page is not an HTML page.");
            // Follow where a redirect took us ("http://a.org" -> "https://www.a.org/").
            if (const auto final_parts = parse_url(response.final_url)) {
                origin = final_parts->origin();
                folder = directory_of(final_parts->path);
            }
            first = false;
        } else if (!response.error.empty() || response.status != 200 || !is_html(response.content_type)) {
            continue;  // one broken link must not stop the crawl
        }

        const std::string& page_url = response.final_url.empty() ? url : response.final_url;
        const HtmlPage page = parse_html(response.body);

        if (!page.noindex) {
            ++pages;
            if (!on_page(CrawledPage{.url = page_url, .title = page.title, .text = page.text})) return;
        }
        if (page.nofollow) continue;

        for (const std::string& href : page.links) {
            const auto next = resolve_url(page_url, href);
            if (!next || seen.contains(*next)) continue;
            const auto parts = parse_url(*next);
            if (!parts || parts->origin() != origin || !parts->path.starts_with(folder)) continue;  // stay on the site
            if (looks_like_a_file(parts->path) || !robots.allows(path_for_robots(*next, *parts))) continue;
            seen.insert(*next);
            queue.push_back(*next);
        }
    }
}

}  // namespace search::crawl
