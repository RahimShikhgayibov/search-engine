#pragma once

#include <chrono>
#include <string>
#include <string_view>
#include <vector>

namespace search::crawl {

/// The rules of a site's /robots.txt for our crawler: which paths it may
/// visit, and how long to wait between requests.
///
///   User-agent: *
///   Disallow: /private/
///   Allow: /private/public-page
///   Crawl-delay: 2
///
/// Being a polite crawler is part of the job: site owners use this file to
/// say what they don't want crawled, and to protect their servers.
class RobotsRules {
public:
    /// No robots.txt (or an unreadable one): everything is allowed.
    RobotsRules() = default;

    /// Parses robots.txt. Uses the group for `user_agent` if there is one
    /// (case-insensitive substring match, e.g. "SearchEngineBot"),
    /// otherwise the "*" group.
    static RobotsRules parse(std::string_view robots_txt, std::string_view user_agent);

    /// Whether `path` (e.g. "/docs/a?x=1") may be crawled.
    ///
    /// Like Google: the longest matching rule wins; if an Allow and a
    /// Disallow are equally long, Allow wins. "*" matches any characters,
    /// a final "$" means "the path ends here". "Disallow:" with nothing
    /// after it allows everything.
    [[nodiscard]] bool allows(std::string_view path) const;

    /// The site's requested pause between requests (0 if none).
    [[nodiscard]] std::chrono::milliseconds crawl_delay() const { return crawl_delay_; }

private:
    struct Rule {
        std::string pattern;
        bool allow = false;
    };
    std::vector<Rule> rules_;
    std::chrono::milliseconds crawl_delay_{0};
};

/// Whether a robots.txt pattern matches the start of `path`.
[[nodiscard]] bool robots_pattern_matches(std::string_view pattern, std::string_view path);

}  // namespace search::crawl
