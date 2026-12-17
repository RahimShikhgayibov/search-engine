#pragma once

#include <chrono>
#include <cstddef>
#include <functional>
#include <stop_token>
#include <string>

namespace search::crawl {

struct CrawlerOptions {
    /// How the crawler introduces itself to sites (and robots.txt groups).
    std::string user_agent = "SearchEngineBot/1.0 (personal search engine)";
    /// Pause between two requests, to be gentle with the site. A longer
    /// Crawl-delay in robots.txt wins (up to 10 s).
    std::chrono::milliseconds delay{500};
    /// Give up on one request after this long.
    std::chrono::seconds timeout{15};
    /// Pages bigger than this are skipped.
    std::size_t max_page_bytes = 5 * 1024 * 1024;
};

/// One crawled page, ready to be indexed.
struct CrawledPage {
    std::string url;    ///< final address, after redirects
    std::string title;
    std::string text;
};

/// A polite, breadth-first website crawler.
///
///   1. Read the site's robots.txt.
///   2. Load the start page; links found there go into a queue.
///   3. Take the next address from the queue (oldest first = breadth-first:
///      pages close to the start page come before deep ones), load it,
///      add its links, and so on.
///   4. Stop at `max_pages` pages, or when the queue is empty, or when told.
///
/// It only follows links that stay on the same host and inside the start
/// page's folder (start "https://a.org/docs/" -> only "https://a.org/docs/...").
/// It skips what robots.txt forbids, non-HTML responses, pages marked
/// "noindex", and never loads the same address twice.
class Crawler {
public:
    explicit Crawler(CrawlerOptions options = {});

    /// Calls `on_page` for every page it reads; stops early when `on_page`
    /// returns false or `stop` is requested. Throws std::runtime_error when
    /// the start page itself can't be loaded or is forbidden by robots.txt.
    void crawl(const std::string& start_url, int max_pages, std::stop_token stop,
               const std::function<bool(CrawledPage)>& on_page) const;

private:
    CrawlerOptions options_;
};

}  // namespace search::crawl
