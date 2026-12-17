// search-server: the program you run.
//
//   search-server [--host 127.0.0.1] [--port 5000] [--data ./data]
//                 [--web ../web/dist] [--cors *]
//                 [--watch-mode auto|inotify|poll] [--poll-interval 3]
//                 [--allow-folder PATH]...
//
// Each option can also come from an environment variable:
// SEARCH_HOST, SEARCH_PORT, SEARCH_DATA, SEARCH_WEB, SEARCH_CORS,
// SEARCH_WATCH_MODE, SEARCH_POLL_INTERVAL, SEARCH_ALLOW_FOLDERS (paths
// separated by ':').
//
// Live folders (sources read straight from a folder of this computer) are
// on when the server only listens on this computer (127.0.0.1, the
// default). Listening on other addresses turns them off, unless
// --allow-folder names the folders that may be read.

#include <chrono>
#include <csignal>
#include <cstdlib>
#include <iostream>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#include "search/api/server.hpp"
#include "search/crawl/crawler.hpp"
#include "search/engine/engine.hpp"

namespace {

httplib::Server* g_server = nullptr;

void on_signal(int) {
    // Ctrl+C / docker stop: stop accepting requests; main() then returns
    // and the engine shuts its background thread down cleanly.
    if (g_server) g_server->stop();
}

std::string option(int argc, char** argv, std::string_view flag, const char* env, std::string fallback) {
    for (int i = 1; i + 1 < argc; ++i) {
        if (argv[i] == flag) return argv[i + 1];
    }
    if (const char* value = std::getenv(env); value && *value) return value;
    return fallback;
}

/// Every value of a flag that may be given several times (--allow-folder A
/// --allow-folder B), or the ':'-separated environment variable.
std::vector<std::string> options(int argc, char** argv, std::string_view flag, const char* env) {
    std::vector<std::string> values;
    for (int i = 1; i + 1 < argc; ++i) {
        if (argv[i] == flag) values.emplace_back(argv[i + 1]);
    }
    if (values.empty()) {
        if (const char* value = std::getenv(env); value && *value) {
            std::stringstream list(value);
            for (std::string item; std::getline(list, item, ':');) {
                if (!item.empty()) values.push_back(item);
            }
        }
    }
    return values;
}

/// Only reachable from this computer?
bool is_loopback(std::string_view host) {
    return host == "localhost" || host == "::1" || host.starts_with("127.");
}

}  // namespace

int main(int argc, char** argv) {
    for (int i = 1; i < argc; ++i) {
        if (std::string_view(argv[i]) == "--help") {
            std::cout << "search-server [--host 127.0.0.1] [--port 5000] [--data ./data] [--web DIR] [--cors ORIGIN]\n"
                         "              [--watch-mode auto|inotify|poll] [--poll-interval SECONDS]\n"
                         "              [--allow-folder PATH]...\n";
            return 0;
        }
    }

    const std::string host = option(argc, argv, "--host", "SEARCH_HOST", "127.0.0.1");
    const int port = std::stoi(option(argc, argv, "--port", "SEARCH_PORT", "5000"));
    const std::string data = option(argc, argv, "--data", "SEARCH_DATA", "./data");
    const std::string web = option(argc, argv, "--web", "SEARCH_WEB", "");
    const std::string cors = option(argc, argv, "--cors", "SEARCH_CORS", "*");
    const std::string watch_mode = option(argc, argv, "--watch-mode", "SEARCH_WATCH_MODE", "auto");
    const double poll_seconds = std::stod(option(argc, argv, "--poll-interval", "SEARCH_POLL_INTERVAL", "3"));
    const std::vector<std::string> allowed = options(argc, argv, "--allow-folder", "SEARCH_ALLOW_FOLDERS");

    const auto mode = search::watch::parse_watch_mode(watch_mode);
    if (!mode) {
        std::cerr << "--watch-mode must be auto, inotify or poll (got " << watch_mode << ")" << std::endl;
        return 2;
    }
    if (!(poll_seconds >= 0.1 && poll_seconds <= 3600)) {
        std::cerr << "--poll-interval must be between 0.1 and 3600 seconds" << std::endl;
        return 2;
    }

    // The real crawler, plugged into the engine.
    const search::crawl::Crawler crawler;
    search::engine::EngineOptions engine_options;
    engine_options.data_dir = data;
    engine_options.folders.enabled = is_loopback(host) || !allowed.empty();
    for (const std::string& path : allowed) engine_options.folders.allowed_roots.emplace_back(path);
    engine_options.folders.watcher.mode = *mode;
    engine_options.folders.watcher.poll_interval =
        std::chrono::milliseconds(static_cast<long>(poll_seconds * 1000));
    engine_options.crawl = [&crawler](const search::engine::CrawlRequest& request, std::stop_token stop,
                                      const std::function<bool(search::engine::CrawledPage)>& on_page) {
        crawler.crawl(request.start_url, request.max_pages, stop, [&](search::crawl::CrawledPage page) {
            return on_page({.url = std::move(page.url), .title = std::move(page.title), .text = std::move(page.text)});
        });
    };

    search::engine::Engine engine(engine_options);

    httplib::Server server;
    search::api::configure(server, engine, {.cors_origin = cors, .web_dir = web, .max_upload_bytes = std::size_t{512} * 1024 * 1024});
    server.set_logger([](const httplib::Request& req, const httplib::Response& res) {
        std::cout << req.method << ' ' << req.path << " -> " << res.status << std::endl;
    });

    g_server = &server;
    std::signal(SIGINT, on_signal);
    std::signal(SIGTERM, on_signal);

    std::cout << "Search engine listening on http://" << host << ':' << port << "  (data: " << data
              << (web.empty() ? "" : ", app: " + web) << ")" << std::endl;
    if (!engine_options.folders.enabled) {
        std::cout << "Live folders: off (reachable from other computers; use --allow-folder PATH)" << std::endl;
    } else {
        std::cout << "Live folders: on" << (allowed.empty() ? "" : " (allowed folders only)") << ", watch mode "
                  << watch_mode << ", polling every " << poll_seconds << " s where needed" << std::endl;
    }
    if (!server.listen(host, port)) {
        std::cerr << "Could not listen on " << host << ':' << port << " (port in use?)" << std::endl;
        return 1;
    }
    return 0;
}
