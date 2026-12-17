// Crawls a small website served by a local test server (cpp-httplib), so
// the whole crawler is tested for real, without the internet.

#include "search/crawl/crawler.hpp"

#include <gtest/gtest.h>

#include <atomic>
#include <map>
#include <mutex>
#include <stdexcept>
#include <thread>

#include <httplib.h>

using namespace search::crawl;

namespace {

class TestSite {
public:
    TestSite() {
        page("/docs/", "Docs home",
             R"(<nav><a href="a">A</a></nav>
                <p>Welcome to the docs.</p>
                <a href="/docs/b#section">B</a>
                <a href="/docs/private/secret">Secret</a>
                <a href="/other/page">Outside the folder</a>
                <a href="http://example.invalid/x">Other site</a>
                <a href="/docs/file.pdf">A PDF</a>
                <a href="mailto:me@example.org">Mail</a>)");
        page("/docs/a", "Page A", R"(<p>About tries.</p><a href="c">C</a> <a href="/docs/">Home again</a>)");
        page("/docs/b", "Page B", R"(<p>Hidden from search.</p><a href="d">D</a>)", "noindex");
        page("/docs/c", "Page C", R"(<p>BM25 details.</p><a href="image">Image</a>)");
        page("/docs/d", "Page D", R"(<p>Reached through a noindex page.</p>)");
        page("/docs/private/secret", "Secret", "<p>Must never be fetched.</p>");
        page("/other/page", "Other", "<p>Outside.</p>");

        server_.Get("/robots.txt", [this](const httplib::Request& req, httplib::Response& res) {
            count(req.path);
            res.set_content("User-agent: *\nDisallow: /docs/private\n", "text/plain");
        });
        server_.Get("/docs/image", [this](const httplib::Request& req, httplib::Response& res) {
            count(req.path);
            res.set_content("PNG...", "image/png");
        });
        server_.Get("/moved", [this](const httplib::Request& req, httplib::Response& res) {
            count(req.path);
            res.set_redirect("/docs/");
        });
        server_.Get("/missing", [this](const httplib::Request& req, httplib::Response& res) {
            count(req.path);
            res.status = 404;
        });

        port_ = server_.bind_to_any_port("127.0.0.1");
        thread_ = std::thread([this] { server_.listen_after_bind(); });
        server_.wait_until_ready();
    }

    ~TestSite() {
        server_.stop();
        thread_.join();
    }

    [[nodiscard]] std::string url(const std::string& path) const {
        return "http://127.0.0.1:" + std::to_string(port_) + path;
    }

    [[nodiscard]] int requests(const std::string& path) {
        std::lock_guard lock(mutex_);
        return hits_[path];
    }

private:
    void page(const std::string& path, const std::string& title, const std::string& body,
              const std::string& robots = "") {
        server_.Get(path, [this, title, body, robots](const httplib::Request& req, httplib::Response& res) {
            count(req.path);
            std::string meta = robots.empty() ? "" : R"(<meta name="robots" content=")" + robots + R"(">)";
            res.set_content("<html><head><title>" + title + "</title>" + meta + "</head><body>" + body + "</body></html>",
                            "text/html; charset=utf-8");
        });
    }

    void count(const std::string& path) {
        std::lock_guard lock(mutex_);
        ++hits_[path];
    }

    httplib::Server server_;
    int port_ = 0;
    std::thread thread_;
    std::mutex mutex_;
    std::map<std::string, int> hits_;
};

Crawler fast_crawler() {
    CrawlerOptions options;
    options.delay = std::chrono::milliseconds(0);  // no pauses in tests
    options.timeout = std::chrono::seconds(5);
    return Crawler(options);
}

std::vector<std::string> crawl_titles(const Crawler& crawler, const std::string& start, int max_pages) {
    std::vector<std::string> titles;
    crawler.crawl(start, max_pages, std::stop_token{}, [&](CrawledPage page) {
        titles.push_back(page.title);
        return true;
    });
    return titles;
}

}  // namespace

TEST(Crawler, WalksTheSiteBreadthFirstAndStaysInsideTheFolder) {
    TestSite site;

    const auto titles = crawl_titles(fast_crawler(), site.url("/docs/"), 50);

    // Breadth-first: the start page, then its links (A, B), then theirs.
    // B is "noindex": loaded (its links are followed) but not returned.
    EXPECT_EQ(titles, (std::vector<std::string>{"Docs home", "Page A", "Page C", "Page D"}));
    EXPECT_EQ(site.requests("/docs/private/secret"), 0);  // forbidden by robots.txt
    EXPECT_EQ(site.requests("/other/page"), 0);           // outside the start folder
    EXPECT_EQ(site.requests("/docs/file.pdf"), 0);        // clearly not a page
    EXPECT_EQ(site.requests("/docs/"), 1);                // linked twice, loaded once
    EXPECT_EQ(site.requests("/docs/b"), 1);
    EXPECT_EQ(site.requests("/robots.txt"), 1);
}

TEST(Crawler, ReturnsTheTextOfEachPage) {
    TestSite site;
    std::vector<CrawledPage> pages;

    fast_crawler().crawl(site.url("/docs/"), 2, std::stop_token{}, [&](CrawledPage page) {
        pages.push_back(page);
        return true;
    });

    ASSERT_EQ(pages.size(), 2u);
    EXPECT_EQ(pages[1].url, site.url("/docs/a"));
    EXPECT_EQ(pages[1].text, "About tries.\nC Home again");
}

TEST(Crawler, StopsAtTheLimit) {
    TestSite site;
    EXPECT_EQ(crawl_titles(fast_crawler(), site.url("/docs/"), 2),
              (std::vector<std::string>{"Docs home", "Page A"}));
}

TEST(Crawler, StopsWhenTheCallerSaysSo) {
    TestSite site;
    int seen = 0;
    fast_crawler().crawl(site.url("/docs/"), 50, std::stop_token{}, [&](CrawledPage) {
        ++seen;
        return false;
    });
    EXPECT_EQ(seen, 1);
}

TEST(Crawler, StopsWhenAStopIsRequested) {
    TestSite site;
    std::stop_source stop;
    stop.request_stop();
    int seen = 0;
    fast_crawler().crawl(site.url("/docs/"), 50, stop.get_token(), [&](CrawledPage) {
        ++seen;
        return true;
    });
    EXPECT_EQ(seen, 0);
}

TEST(Crawler, FollowsARedirectedStartPage) {
    TestSite site;
    // "/moved" redirects to "/docs/": the crawl continues inside "/docs/".
    const auto titles = crawl_titles(fast_crawler(), site.url("/moved"), 2);
    EXPECT_EQ(titles, (std::vector<std::string>{"Docs home", "Page A"}));
}

TEST(Crawler, ExplainsWhyAStartPageFails) {
    TestSite site;
    const Crawler crawler = fast_crawler();
    auto error_of = [&](const std::string& url) {
        try {
            crawler.crawl(url, 5, std::stop_token{}, [](CrawledPage) { return true; });
        } catch (const std::runtime_error& e) {
            return std::string(e.what());
        }
        return std::string("no error");
    };

    EXPECT_EQ(error_of(site.url("/missing")), "The start page answered with HTTP 404.");
    EXPECT_EQ(error_of(site.url("/docs/private/secret")), "The site's robots.txt does not allow crawling this address.");
    EXPECT_EQ(error_of(site.url("/docs/image")), "The start page is not an HTML page.");
    EXPECT_TRUE(error_of("http://127.0.0.1:1/").starts_with("Could not load the start page"));
}
