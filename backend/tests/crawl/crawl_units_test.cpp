#include "search/crawl/html.hpp"
#include "search/crawl/robots.hpp"
#include "search/crawl/url.hpp"

#include <gtest/gtest.h>

using namespace search::crawl;

// ── URLs ─────────────────────────────────────────────────────────────────────

TEST(Url, ParsesHttpAddresses) {
    const auto parts = parse_url("https://Learn.Microsoft.com/en-us/dotnet/?x=1#top");
    ASSERT_TRUE(parts);
    EXPECT_EQ(parts->scheme, "https");
    EXPECT_EQ(parts->host, "learn.microsoft.com");
    EXPECT_EQ(parts->path, "/en-us/dotnet/");
    EXPECT_EQ(parse_url("https://a.org")->path, "/");
    EXPECT_EQ(parse_url("https://a.org")->origin(), "https://a.org");
    EXPECT_EQ(parse_url("http://127.0.0.1:8080/x")->origin(), "http://127.0.0.1:8080");
}

TEST(Url, RejectsWhatIsNotAWebPage) {
    EXPECT_FALSE(parse_url("mailto:me@example.org"));
    EXPECT_FALSE(parse_url("ftp://files.example.org/"));
    EXPECT_FALSE(parse_url("javascript:alert(1)"));
    EXPECT_FALSE(parse_url("not a url"));
}

TEST(Url, ResolvesLinksLikeABrowser) {
    const std::string base = "https://a.org/docs/intro.html";
    EXPECT_EQ(resolve_url(base, "setup.html"), "https://a.org/docs/setup.html");
    EXPECT_EQ(resolve_url(base, "../blog/"), "https://a.org/blog/");
    EXPECT_EQ(resolve_url(base, "/about#team"), "https://a.org/about");
    EXPECT_EQ(resolve_url(base, "https://b.org/x"), "https://b.org/x");
    EXPECT_EQ(resolve_url(base, "?page=2"), "https://a.org/docs/intro.html?page=2");
    EXPECT_EQ(resolve_url(base, "my page.html"), "https://a.org/docs/my%20page.html");
    EXPECT_FALSE(resolve_url(base, "mailto:me@example.org"));
}

TEST(Url, DirectoryOfAPath) {
    EXPECT_EQ(directory_of("/docs/intro.html"), "/docs/");
    EXPECT_EQ(directory_of("/docs/"), "/docs/");
    EXPECT_EQ(directory_of("/"), "/");
    EXPECT_EQ(directory_of(""), "/");
}

// ── robots.txt ───────────────────────────────────────────────────────────────

TEST(Robots, NoFileMeansEverythingIsAllowed) {
    EXPECT_TRUE(RobotsRules().allows("/anything"));
    EXPECT_TRUE(RobotsRules::parse("", "Bot").allows("/anything"));
}

TEST(Robots, DisallowAndAllowLongestRuleWins) {
    const auto rules = RobotsRules::parse(
        "User-agent: *\n"
        "Disallow: /private/\n"
        "Allow: /private/public-page\n"
        "Disallow:\n",  // empty: allows everything, adds no rule
        "SearchEngineBot");

    EXPECT_TRUE(rules.allows("/docs/a"));
    EXPECT_FALSE(rules.allows("/private/secret"));
    EXPECT_TRUE(rules.allows("/private/public-page"));
}

TEST(Robots, WildcardsAndEndAnchors) {
    EXPECT_TRUE(robots_pattern_matches("/docs/*.pdf$", "/docs/a/b.pdf"));
    EXPECT_FALSE(robots_pattern_matches("/docs/*.pdf$", "/docs/a.pdf?x=1"));
    EXPECT_TRUE(robots_pattern_matches("/*?session=", "/page?session=42"));
    EXPECT_TRUE(robots_pattern_matches("/docs", "/docs/anything"));  // prefix
    EXPECT_FALSE(robots_pattern_matches("/docs$", "/docs/anything"));
}

TEST(Robots, UsesOurOwnGroupWhenThereIsOne) {
    const std::string file =
        "User-agent: *\nDisallow: /\n\n"
        "User-agent: SearchEngineBot\nDisallow: /tmp/\nCrawl-delay: 2\n";

    const auto ours = RobotsRules::parse(file, "SearchEngineBot/1.0");
    EXPECT_TRUE(ours.allows("/docs/"));
    EXPECT_FALSE(ours.allows("/tmp/x"));
    EXPECT_EQ(ours.crawl_delay(), std::chrono::milliseconds(2000));

    const auto others = RobotsRules::parse(file, "OtherBot");
    EXPECT_FALSE(others.allows("/docs/"));
}

TEST(Robots, IgnoresCommentsAndCase) {
    const auto rules = RobotsRules::parse("# comment\nUSER-AGENT: *   # all\nDISALLOW: /x  # no x\n", "Bot");
    EXPECT_FALSE(rules.allows("/x/y"));
    EXPECT_TRUE(rules.allows("/y"));
}

// ── HTML ─────────────────────────────────────────────────────────────────────

TEST(Html, KeepsVisibleTextTitleAndLinks) {
    const auto page = parse_html(R"(<!doctype html>
        <html><head><title> BM25 &amp; friends </title>
          <style>body { color: red }</style>
          <script>var hidden = "do not index";</script></head>
        <body>
          <nav><a href="/menu">Menu item</a></nav>
          <h1>Ranking</h1>
          <p>First   paragraph with <b>bold</b> text.</p>
          <ul><li>one</li><li>two</li></ul>
          <a href="next.html">Next page</a>
        </body></html>)");

    EXPECT_EQ(page.title, "BM25 & friends");
    EXPECT_EQ(page.text, "Ranking\nFirst paragraph with bold text.\none\ntwo\nNext page");
    EXPECT_EQ(page.links, (std::vector<std::string>{"/menu", "next.html"}));  // menu link kept, menu text not
    EXPECT_FALSE(page.noindex);
    EXPECT_FALSE(page.nofollow);
}

TEST(Html, TitleFallsBackToTheFirstHeading) {
    EXPECT_EQ(parse_html("<h1>Main heading</h1><h1>Second</h1>").title, "Main heading");
}

TEST(Html, ReadsRobotsMetaTags) {
    const auto none = parse_html(R"(<head><meta name="ROBOTS" content="noindex, nofollow"></head>)");
    EXPECT_TRUE(none.noindex);
    EXPECT_TRUE(none.nofollow);
    const auto only_follow = parse_html(R"(<head><meta name="robots" content="nofollow"></head><p>x</p>)");
    EXPECT_FALSE(only_follow.noindex);
    EXPECT_TRUE(only_follow.nofollow);
}

TEST(Html, CopesWithBrokenHtml) {
    const auto page = parse_html("<p>unclosed <b>tags <i>everywhere<p>next");
    EXPECT_EQ(page.text, "unclosed tags everywhere\nnext");
}

TEST(Html, KeepsAzerbaijaniText) {
    EXPECT_EQ(parse_html("<p>Bakı şəhəri</p>").text, "Bakı şəhəri");
}
