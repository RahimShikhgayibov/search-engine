// search-server: the program you run.
//
//   search-server [--host 127.0.0.1] [--port 5000] [--data ./data]
//                 [--web ../web/dist] [--cors *]
//
// Each option can also come from an environment variable:
// SEARCH_HOST, SEARCH_PORT, SEARCH_DATA, SEARCH_WEB, SEARCH_CORS.

#include <csignal>
#include <cstdlib>
#include <iostream>
#include <string>
#include <string_view>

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

}  // namespace

int main(int argc, char** argv) {
    for (int i = 1; i < argc; ++i) {
        if (std::string_view(argv[i]) == "--help") {
            std::cout << "search-server [--host 127.0.0.1] [--port 5000] [--data ./data] [--web DIR] [--cors ORIGIN]\n";
            return 0;
        }
    }

    const std::string host = option(argc, argv, "--host", "SEARCH_HOST", "127.0.0.1");
    const int port = std::stoi(option(argc, argv, "--port", "SEARCH_PORT", "5000"));
    const std::string data = option(argc, argv, "--data", "SEARCH_DATA", "./data");
    const std::string web = option(argc, argv, "--web", "SEARCH_WEB", "");
    const std::string cors = option(argc, argv, "--cors", "SEARCH_CORS", "*");

    // The real crawler, plugged into the engine.
    const search::crawl::Crawler crawler;
    search::engine::EngineOptions engine_options;
    engine_options.data_dir = data;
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
    if (!server.listen(host, port)) {
        std::cerr << "Could not listen on " << host << ':' << port << " (port in use?)" << std::endl;
        return 1;
    }
    return 0;
}
