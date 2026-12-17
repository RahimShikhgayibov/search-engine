#include "search/crawl/robots.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <optional>

namespace search::crawl {

namespace {

std::string_view trim(std::string_view s) {
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) s.remove_prefix(1);
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) s.remove_suffix(1);
    return s;
}

std::string lower(std::string_view s) {
    std::string out(s);
    std::ranges::transform(out, out.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return out;
}

/// One "User-agent ... rules" block of the file.
struct Group {
    std::vector<std::string> agents;  // lowercase
    std::vector<std::pair<std::string, bool>> rules;  // pattern, allow
    std::optional<double> delay_seconds;
};

std::vector<Group> parse_groups(std::string_view text) {
    std::vector<Group> groups;
    bool last_was_agent = false;

    std::size_t start = 0;
    while (start < text.size()) {
        std::size_t end = text.find('\n', start);
        if (end == std::string_view::npos) end = text.size();
        std::string_view line = text.substr(start, end - start);
        start = end + 1;

        if (const auto hash = line.find('#'); hash != std::string_view::npos) line = line.substr(0, hash);
        const auto colon = line.find(':');
        if (colon == std::string_view::npos) continue;
        const std::string key = lower(trim(line.substr(0, colon)));
        const std::string_view value = trim(line.substr(colon + 1));

        if (key == "user-agent") {
            // Consecutive User-agent lines share one group.
            if (!last_was_agent || groups.empty()) groups.emplace_back();
            groups.back().agents.push_back(lower(value));
            last_was_agent = true;
            continue;
        }
        last_was_agent = false;
        if (groups.empty()) continue;  // rules before any User-agent: ignored

        if (key == "disallow") {
            if (!value.empty()) groups.back().rules.emplace_back(std::string(value), false);
        } else if (key == "allow") {
            if (!value.empty()) groups.back().rules.emplace_back(std::string(value), true);
        } else if (key == "crawl-delay") {
            try {
                groups.back().delay_seconds = std::stod(std::string(value));
            } catch (...) {
                // not a number: ignore the line
            }
        }
    }
    return groups;
}

}  // namespace

bool robots_pattern_matches(std::string_view pattern, std::string_view path) {
    // "$" at the end: the path must end exactly there.
    bool anchored = false;
    if (!pattern.empty() && pattern.back() == '$') {
        anchored = true;
        pattern.remove_suffix(1);
    }

    // Glob matching with "*" (any characters, including none), done with
    // two indexes and backtracking to the last "*".
    std::size_t p = 0;
    std::size_t s = 0;
    std::size_t star = std::string_view::npos;
    std::size_t star_s = 0;
    while (s < path.size()) {
        if (p < pattern.size() && pattern[p] == '*') {
            star = p++;
            star_s = s;
        } else if (p < pattern.size() && pattern[p] == path[s]) {
            ++p;
            ++s;
        } else if (p == pattern.size() && !anchored) {
            return true;  // the whole pattern matched a prefix of the path
        } else if (star != std::string_view::npos) {
            p = star + 1;  // let "*" swallow one more character
            s = ++star_s;
        } else {
            return false;
        }
    }
    while (p < pattern.size() && pattern[p] == '*') ++p;
    return p == pattern.size();
}

RobotsRules RobotsRules::parse(std::string_view robots_txt, std::string_view user_agent) {
    const std::vector<Group> groups = parse_groups(robots_txt);
    const std::string agent = lower(user_agent);

    // Our own group if the site wrote one, otherwise the "*" group.
    const Group* chosen = nullptr;
    for (const Group& group : groups) {
        for (const std::string& name : group.agents) {
            if (name != "*" && !name.empty() && agent.find(name) != std::string::npos) chosen = &group;
        }
    }
    if (!chosen) {
        for (const Group& group : groups) {
            if (std::ranges::find(group.agents, "*") != group.agents.end()) chosen = &group;
        }
    }

    RobotsRules rules;
    if (chosen) {
        for (const auto& [pattern, allow] : chosen->rules) rules.rules_.push_back({pattern, allow});
        if (chosen->delay_seconds && *chosen->delay_seconds > 0) {
            rules.crawl_delay_ = std::chrono::milliseconds(static_cast<long long>(std::lround(*chosen->delay_seconds * 1000)));
        }
    }
    return rules;
}

bool RobotsRules::allows(std::string_view path) const {
    const Rule* best = nullptr;
    for (const Rule& rule : rules_) {
        if (!robots_pattern_matches(rule.pattern, path)) continue;
        if (!best || rule.pattern.size() > best->pattern.size() ||
            (rule.pattern.size() == best->pattern.size() && rule.allow)) {
            best = &rule;
        }
    }
    return !best || best->allow;
}

}  // namespace search::crawl
