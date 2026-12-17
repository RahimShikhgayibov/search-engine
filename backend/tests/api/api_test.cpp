// End-to-end tests of the HTTP API: a real server on a free port, a real
// engine on a temporary folder, a fake crawler, and an HTTP client that
// talks to it the way the frontend does.

#include "search/api/server.hpp"

#include <gtest/gtest.h>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <random>
#include <thread>

#include <nlohmann/json.hpp>

#include "../support/pdf_fixture.hpp"

namespace fs = std::filesystem;
using json = nlohmann::json;
using namespace search;

namespace {

class ApiTest : public ::testing::Test {
protected:
    void SetUp() override {
        std::random_device rd;
        dir_ = fs::temp_directory_path() / ("search-api-test-" + std::to_string(rd()) + std::to_string(rd()));
        fs::create_directories(dir_ / "web");
        std::ofstream(dir_ / "web" / "index.html") << "<!doctype html><title>App</title>";

        engine::EngineOptions options;
        options.data_dir = dir_ / "data";
        options.crawl = [](const engine::CrawlRequest&, std::stop_token,
                           const std::function<bool(engine::CrawledPage)>& on_page) {
            on_page({.url = "https://site.example.org/", .title = "Site", .text = "Crawled page about tries."});
        };
        engine_ = std::make_unique<engine::Engine>(options);

        api::configure(server_, *engine_, {.cors_origin = "http://localhost:5173", .web_dir = dir_ / "web", .max_upload_bytes = 64 * 1024 * 1024});
        port_ = server_.bind_to_any_port("127.0.0.1");
        thread_ = std::thread([this] { server_.listen_after_bind(); });
        server_.wait_until_ready();
        client_ = std::make_unique<httplib::Client>("127.0.0.1", port_);
    }

    void TearDown() override {
        server_.stop();
        thread_.join();
        engine_.reset();
        std::error_code ignored;
        fs::remove_all(dir_, ignored);
    }

    json get_json(const std::string& path, int expected_status = 200) {
        auto res = client_->Get(path);
        EXPECT_TRUE(res) << path;
        if (!res) return {};
        EXPECT_EQ(res->status, expected_status) << path << " -> " << res->body;
        return json::parse(res->body);
    }

    /// Uploads files the way the frontend does (multipart/form-data).
    json upload(const std::string& kind, const httplib::MultipartFormDataItems& files, int expected = 202) {
        httplib::MultipartFormDataItems items = files;
        items.push_back({.name = "kind", .content = kind, .filename = "", .content_type = ""});
        items.push_back({.name = "name", .content = "Test source", .filename = "", .content_type = ""});
        auto res = client_->Post("/api/sources/upload", items);
        EXPECT_TRUE(res);
        if (!res) return {};
        EXPECT_EQ(res->status, expected) << res->body;
        engine_->wait_idle();
        return json::parse(res->body);
    }

    static httplib::MultipartFormData file(const std::string& name, const std::string& content) {
        return {.name = "files", .content = content, .filename = name, .content_type = "application/octet-stream"};
    }

    fs::path dir_;
    std::unique_ptr<engine::Engine> engine_;
    httplib::Server server_;
    int port_ = 0;
    std::thread thread_;
    std::unique_ptr<httplib::Client> client_;
};

}  // namespace

TEST_F(ApiTest, HealthCheck) {
    EXPECT_EQ(get_json("/api/health")["status"], "ok");
}

TEST_F(ApiTest, UploadThenSearchReturnsTheContractShape) {
    const json source = upload("files", {file("notes.txt", "Binary search halves the range."),
                                         file("Şəhər.md", "# Şəhər\n\nBakı gözəldir.")});
    EXPECT_EQ(source["status"], "indexing");
    EXPECT_EQ(source["kind"], "files");
    EXPECT_EQ(source["name"], "Test source");
    EXPECT_FALSE(source.contains("url"));  // only for websites

    const json response = get_json("/api/search?q=seher&explain=true");

    EXPECT_EQ(response["total"], 1);
    EXPECT_EQ(response["page"], 1);
    EXPECT_EQ(response["pageSize"], 10);
    EXPECT_TRUE(response["didYouMean"].is_null());
    EXPECT_TRUE(response["tookMs"].is_number_integer());
    const json& result = response["results"][0];
    EXPECT_EQ(result["title"], "Şəhər");
    EXPECT_EQ(result["source"]["name"], "Test source");
    EXPECT_EQ(result["location"]["type"], "markdown");
    EXPECT_EQ(result["location"]["path"], "Şəhər.md");
    EXPECT_FALSE(result["location"].contains("page"));
    // UTF-16 offsets: "Şəhər" is 5 units long, as JavaScript counts.
    EXPECT_EQ(result["highlights"][0], (json{{"field", "title"}, {"start", 0}, {"end", 5}}));
    EXPECT_EQ(result["explanation"][0]["label"], "BM25: 'seher'");
}

TEST_F(ApiTest, DidYouMeanAndSuggestions) {
    upload("files", {file("notes.txt", "Binary search halves the range.")});

    EXPECT_EQ(get_json("/api/search?q=binarry")["didYouMean"], "binary");
    EXPECT_EQ(get_json("/api/suggest?q=bin")["suggestions"], (json{"binary"}));
    EXPECT_EQ(get_json("/api/suggest?q=zzz")["suggestions"], json::array());
}

TEST_F(ApiTest, PdfsCanBeOpenedAtTheirPage) {
    upload("files", {file("lecture.pdf", search::testing::make_pdf({"Introduction to the course", "BM25 explained"}))});

    const json result = get_json("/api/search?q=bm25")["results"][0];
    EXPECT_EQ(result["location"]["page"], 2);

    const json document = get_json("/api/documents/" + result["id"].get<std::string>() + "?q=bm25");
    const std::string file_url = document["fileUrl"];
    EXPECT_EQ(file_url, "/api/documents/" + result["id"].get<std::string>() + "/file");

    const auto pdf = client_->Get(file_url);
    ASSERT_TRUE(pdf);
    EXPECT_EQ(pdf->status, 200);
    EXPECT_EQ(pdf->get_header_value("Content-Type"), "application/pdf");
    EXPECT_TRUE(pdf->body.starts_with("%PDF"));
    EXPECT_EQ(pdf->get_header_value("Content-Disposition"), "inline; filename=\"lecture.pdf\"; filename*=UTF-8''lecture.pdf");
}

TEST_F(ApiTest, ObsidianVaults) {
    const json vault = upload("obsidian", {file("Study/SQL/Lateral.md", "A LATERAL join."),
                                           file("Study/.obsidian/app.md", "settings")});
    EXPECT_EQ(vault["vaultName"], "Study");

    const json result = get_json("/api/search?q=lateral")["results"][0];
    EXPECT_EQ(result["source"]["vaultName"], "Study");
    EXPECT_EQ(result["location"]["path"], "SQL/Lateral.md");
}

TEST_F(ApiTest, ReadySourcesCarryTheirWarning) {
    upload("files", {file("notes.txt", "alpha"), file("scan.pdf", search::testing::make_pdf({""}))});
    upload("files", {file("b.txt", "beta")});

    const json sources = get_json("/api/sources")["sources"];  // newest first

    ASSERT_EQ(sources.size(), 2u);
    EXPECT_FALSE(sources[0].contains("warning"));  // nothing to report: no field
    EXPECT_EQ(sources[1]["status"], "ready");
    EXPECT_TRUE(sources[1]["warning"].get<std::string>().starts_with("1 PDF has (almost) no text")) << sources[1];
}

TEST_F(ApiTest, SourcesListReindexAndDelete) {
    const json added = upload("files", {file("a.txt", "alpha")});
    const std::string id = added["id"];

    const json list = get_json("/api/sources");
    ASSERT_EQ(list["sources"].size(), 1u);
    EXPECT_EQ(list["sources"][0]["status"], "ready");
    EXPECT_EQ(list["sources"][0]["documentCount"], 1);

    const auto reindexed = client_->Post("/api/sources/" + id + "/reindex");
    ASSERT_TRUE(reindexed);
    EXPECT_EQ(reindexed->status, 202);
    engine_->wait_idle();

    const auto deleted = client_->Delete("/api/sources/" + id);
    ASSERT_TRUE(deleted);
    EXPECT_EQ(deleted->status, 204);
    EXPECT_EQ(get_json("/api/sources")["sources"].size(), 0u);
    EXPECT_EQ(get_json("/api/search?q=alpha")["total"], 0);
}

TEST_F(ApiTest, LiveFolders) {
    // What the frontend asks first: may it offer live folders?
    const json config = get_json("/api/config")["localFolders"];
    EXPECT_EQ(config["enabled"], true);
    EXPECT_EQ(config["watchMode"], "auto");
    EXPECT_EQ(config["pollIntervalMs"], 3000);

    const fs::path vault = dir_ / "Study";
    fs::create_directories(vault / "SQL");
    std::ofstream(vault / "SQL" / "Lateral.md") << "A LATERAL join runs per row.";
    const json body = {{"kind", "obsidian"}, {"path", vault.string()}, {"name", ""}};
    const auto res = client_->Post("/api/sources/folder", body.dump(), "application/json");
    ASSERT_TRUE(res);
    EXPECT_EQ(res->status, 202) << res->body;
    const json source = json::parse(res->body);
    EXPECT_EQ(source["kind"], "obsidian");
    EXPECT_EQ(source["vaultName"], "Study");
    EXPECT_EQ(source["folder"], fs::canonical(vault).string());
    EXPECT_TRUE(source["watching"] == "inotify" || source["watching"] == "poll") << source;
    engine_->wait_idle();

    const json listed = get_json("/api/sources")["sources"][0];
    EXPECT_EQ(listed["status"], "ready");
    EXPECT_TRUE(listed.contains("syncedAt"));
    EXPECT_EQ(get_json("/api/search?q=lateral")["results"][0]["location"]["path"], "SQL/Lateral.md");

    // Errors come back with their status and a readable message.
    const auto again = client_->Post("/api/sources/folder", body.dump(), "application/json");
    ASSERT_TRUE(again);
    EXPECT_EQ(again->status, 409);
    const auto missing = client_->Post("/api/sources/folder", R"({"kind":"obsidian"})", "application/json");
    ASSERT_TRUE(missing);
    EXPECT_EQ(missing->status, 400);
    EXPECT_EQ(json::parse(missing->body)["error"], "path is required.");
    const auto website = client_->Post("/api/sources/folder", R"({"kind":"website","path":"/tmp"})", "application/json");
    ASSERT_TRUE(website);
    EXPECT_EQ(website->status, 400);
}

TEST_F(ApiTest, UploadedSourcesHaveNoFolderFields) {
    const json source = upload("files", {file("notes.txt", "alpha")});
    EXPECT_FALSE(source.contains("folder"));
    EXPECT_FALSE(source.contains("watching"));
}

TEST_F(ApiTest, Websites) {
    const auto res = client_->Post("/api/sources/website",
                                   R"({"name":"","url":"https://site.example.org/","maxPages":5})", "application/json");
    ASSERT_TRUE(res);
    EXPECT_EQ(res->status, 202);
    const json source = json::parse(res->body);
    EXPECT_EQ(source["url"], "https://site.example.org/");
    EXPECT_EQ(source["maxPages"], 5);
    engine_->wait_idle();

    const json result = get_json("/api/search?q=tries")["results"][0];
    EXPECT_EQ(result["location"], (json{{"type", "web"}, {"url", "https://site.example.org/"}}));
}

TEST_F(ApiTest, ErrorsHaveTheContractShape) {
    EXPECT_EQ(get_json("/api/search", 400)["error"], "q is required.");
    EXPECT_EQ(get_json("/api/search?q=x&pageSize=51", 400)["error"], "pageSize must be a whole number between 1 and 50.");
    EXPECT_EQ(get_json("/api/search?q=x&page=abc", 400)["error"], "page must be a whole number between 1 and 1000000.");
    EXPECT_EQ(get_json("/api/documents/d999", 404)["error"], "Document not found");
    EXPECT_EQ(get_json("/api/nothing-here", 404)["error"], "Not found");

    auto bad_json = client_->Post("/api/sources/website", "{not json", "application/json");
    ASSERT_TRUE(bad_json);
    EXPECT_EQ(bad_json->status, 400);
    EXPECT_EQ(json::parse(bad_json->body)["error"], "The request body is not valid JSON.");

    auto bad_url = client_->Post("/api/sources/website", R"({"url":"ftp://x.org"})", "application/json");
    ASSERT_TRUE(bad_url);
    EXPECT_EQ(bad_url->status, 400);

    const json nothing = upload("files", {file("photo.png", "x")}, 400);
    EXPECT_EQ(nothing["error"], "No supported files (PDF, TXT, MD).");

    auto missing = client_->Delete("/api/sources/s999");
    ASSERT_TRUE(missing);
    EXPECT_EQ(missing->status, 404);
}

TEST_F(ApiTest, BrowsersOnTheDevServerMayCallTheApi) {
    auto preflight = client_->Options("/api/sources/upload");
    ASSERT_TRUE(preflight);
    EXPECT_EQ(preflight->status, 204);
    EXPECT_EQ(preflight->get_header_value("Access-Control-Allow-Origin"), "http://localhost:5173");
    EXPECT_NE(preflight->get_header_value("Access-Control-Allow-Methods").find("DELETE"), std::string::npos);

    auto search = client_->Get("/api/search?q=x");
    ASSERT_TRUE(search);
    EXPECT_EQ(search->get_header_value("Access-Control-Allow-Origin"), "http://localhost:5173");
}

TEST_F(ApiTest, ServesTheAppForItsOwnPages) {
    // With web_dir set, the server also serves the frontend; the app's
    // routes (/sources, /documents/d1) get index.html for React Router.
    for (const char* path : {"/", "/sources", "/documents/d1"}) {
        auto res = client_->Get(path);
        ASSERT_TRUE(res) << path;
        EXPECT_EQ(res->status, 200) << path;
        EXPECT_NE(res->body.find("<title>App</title>"), std::string::npos) << path;
    }
}
