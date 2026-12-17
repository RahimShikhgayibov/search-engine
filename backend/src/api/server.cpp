#include "search/api/server.hpp"

#include <cctype>
#include <charconv>
#include <fstream>
#include <optional>
#include <sstream>

#include "json.hpp"

namespace search::api {

namespace {

using httplib::Request;
using httplib::Response;

void send_json(Response& res, const json& body, int status = 200) {
    res.status = status;
    res.set_content(body.dump(), "application/json; charset=utf-8");
}

void send_error(Response& res, int status, const std::string& message) {
    send_json(res, {{"error", message}}, status);
}

/// A query-string parameter, or nullopt if it was not sent.
std::optional<std::string> param(const Request& req, const char* name) {
    if (!req.has_param(name)) return std::nullopt;
    return req.get_param_value(name);
}

/// A whole number from a parameter, within [min, max]. Throws EngineError 400
/// with a readable message otherwise ("pageSize must be between 1 and 50").
std::size_t number_param(const Request& req, const char* name, std::size_t fallback, std::size_t min, std::size_t max) {
    const auto text = param(req, name);
    if (!text) return fallback;
    std::size_t value = 0;
    const auto [end, error] = std::from_chars(text->data(), text->data() + text->size(), value);
    if (error != std::errc{} || end != text->data() + text->size() || value < min || value > max) {
        throw engine::EngineError(400, std::string(name) + " must be a whole number between " + std::to_string(min) +
                                           " and " + std::to_string(max) + ".");
    }
    return value;
}

std::string read_file(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) throw engine::EngineError(404, "File not found");
    std::ostringstream buffer;
    buffer << in.rdbuf();
    return buffer.str();
}

/// Content-Disposition with a file name that may contain any letters:
/// headers must be plain ASCII, so non-ASCII names go percent-encoded in
/// the standard filename* form (RFC 6266), with an ASCII fallback.
std::string content_disposition(const std::string& filename) {
    std::string ascii;
    std::string encoded;
    for (char raw : filename) {
        const auto c = static_cast<unsigned char>(raw);
        ascii += (c >= 0x20 && c < 0x7F && c != '"' && c != '\\') ? static_cast<char>(c) : '_';
        if (std::isalnum(c) || c == '.' || c == '-' || c == '_') {
            encoded += static_cast<char>(c);
        } else {
            static const char* hex = "0123456789ABCDEF";
            encoded += '%';
            encoded += hex[(c >> 4) & 0x0F];
            encoded += hex[c & 0x0F];
        }
    }
    return "inline; filename=\"" + ascii + "\"; filename*=UTF-8''" + encoded;
}

/// The value of a non-file field of a multipart form ("" if missing).
std::string form_field(const Request& req, const char* name) {
    return req.has_file(name) ? req.get_file_value(name).content : "";
}

}  // namespace

void configure(httplib::Server& server, engine::Engine& engine, const ServerOptions& options) {
    server.set_payload_max_length(options.max_upload_bytes);

    // CORS: these headers go on every answer, so a browser on another
    // origin (the Vite dev server) may read them.
    server.set_default_headers({
        {"Access-Control-Allow-Origin", options.cors_origin},
        {"Access-Control-Allow-Methods", "GET, POST, DELETE, OPTIONS"},
        {"Access-Control-Allow-Headers", "Content-Type"},
    });
    // The browser's "may I?" question before a POST/DELETE from another origin.
    server.Options(R"(/api/.*)", [](const Request&, Response& res) { res.status = 204; });

    // Every error ends up here as an exception: EngineError knows its HTTP
    // status; anything else is a bug and becomes 500 without details.
    server.set_exception_handler([](const Request&, Response& res, std::exception_ptr error) {
        try {
            std::rethrow_exception(error);
        } catch (const engine::EngineError& e) {
            send_error(res, e.status(), e.what());
        } catch (const nlohmann::json::exception&) {
            send_error(res, 400, "The request body is not valid JSON.");
        } catch (const std::exception&) {
            send_error(res, 500, "Internal server error");
        }
    });

    // ── Search ───────────────────────────────────────────────────────────────

    server.Get("/api/health", [](const Request&, Response& res) { send_json(res, {{"status", "ok"}}); });

    // What this server can do, so the frontend shows only what works.
    server.Get("/api/config", [&engine](const Request&, Response& res) {
        const engine::FolderOptions& folders = engine.folder_options();
        send_json(res, {{"localFolders",
                         {
                             {"enabled", folders.enabled},
                             {"watchMode", watch::to_string(folders.watcher.mode)},
                             {"pollIntervalMs", folders.watcher.poll_interval.count()},
                         }}});
    });

    server.Get("/api/search", [&engine](const Request& req, Response& res) {
        const auto q = param(req, "q");
        if (!q) throw engine::EngineError(400, "q is required.");
        engine::SearchRequest request;
        request.q = *q;
        request.page = number_param(req, "page", 1, 1, 1'000'000);
        request.page_size = number_param(req, "pageSize", 10, 1, 50);
        const auto explain = param(req, "explain");
        request.explain = explain && (*explain == "true" || *explain == "1");
        request.source = param(req, "source").value_or("");
        send_json(res, to_json(engine.search(request)));
    });

    server.Get("/api/suggest", [&engine](const Request& req, Response& res) {
        const auto q = param(req, "q");
        if (!q) throw engine::EngineError(400, "q is required.");
        const std::size_t limit = number_param(req, "limit", 5, 1, 10);
        send_json(res, {{"suggestions", engine.suggest(*q, limit)}});
    });

    // ── Sources ──────────────────────────────────────────────────────────────

    server.Get("/api/sources", [&engine](const Request&, Response& res) {
        json list = json::array();
        for (const engine::Source& source : engine.list_sources()) list.push_back(to_json(source));
        send_json(res, {{"sources", list}});
    });

    server.Post("/api/sources/upload", [&engine](const Request& req, Response& res) {
        if (!req.is_multipart_form_data()) throw engine::EngineError(400, "Send the files as multipart/form-data.");
        const auto kind = engine::parse_source_kind(form_field(req, "kind"));
        if (!kind || *kind == engine::SourceKind::website) {
            throw engine::EngineError(400, "kind must be \"files\" or \"obsidian\".");
        }
        std::vector<engine::UploadedFile> files;
        for (const httplib::MultipartFormData& part : req.get_file_values("files")) {
            files.push_back({.path = part.filename, .bytes = part.content});
        }
        const engine::Source source =
            engine.add_upload(form_field(req, "name"), *kind, form_field(req, "vaultName"), std::move(files));
        send_json(res, to_json(source), 202);
    });

    server.Post("/api/sources/folder", [&engine](const Request& req, Response& res) {
        const json body = json::parse(req.body);
        if (!body.is_object() || !body.contains("path") || !body["path"].is_string()) {
            throw engine::EngineError(400, "path is required.");
        }
        const auto kind = engine::parse_source_kind(body.value("kind", "obsidian"));
        if (!kind || *kind == engine::SourceKind::website) {
            throw engine::EngineError(400, "kind must be \"files\" or \"obsidian\".");
        }
        const engine::Source source =
            engine.add_folder(body.value("name", ""), *kind, body["path"].get<std::string>());
        send_json(res, to_json(source), 202);
    });

    server.Post("/api/sources/website", [&engine](const Request& req, Response& res) {
        const json body = json::parse(req.body);
        if (!body.is_object() || !body.contains("url") || !body["url"].is_string()) {
            throw engine::EngineError(400, "url is required.");
        }
        const int max_pages = body.value("maxPages", 100);
        const engine::Source source = engine.add_website(body.value("name", ""), body["url"].get<std::string>(), max_pages);
        send_json(res, to_json(source), 202);
    });

    server.Post("/api/sources/:id/reindex", [&engine](const Request& req, Response& res) {
        send_json(res, to_json(engine.reindex(req.path_params.at("id"))), 202);
    });

    server.Delete("/api/sources/:id", [&engine](const Request& req, Response& res) {
        engine.remove(req.path_params.at("id"));
        res.status = 204;
    });

    // ── Documents ────────────────────────────────────────────────────────────

    server.Get("/api/documents/:id", [&engine](const Request& req, Response& res) {
        send_json(res, to_json(engine.document(req.path_params.at("id"), param(req, "q").value_or(""))));
    });

    server.Get("/api/documents/:id/file", [&engine](const Request& req, Response& res) {
        const engine::StoredFile file = engine.document_file(req.path_params.at("id"));
        res.set_content(read_file(file.path), file.content_type);
        // "inline": the browser shows the PDF instead of downloading it.
        res.set_header("Content-Disposition", content_disposition(file.filename));
    });

    // ── The frontend (optional) and 404s ─────────────────────────────────────

    if (!options.web_dir.empty()) {
        server.set_mount_point("/", options.web_dir.string());
    }
    const std::filesystem::path index_html = options.web_dir.empty() ? "" : options.web_dir / "index.html";

    server.set_error_handler([index_html](const Request& req, Response& res) {
        if (res.status != 404 || !res.body.empty()) return;
        if (req.path.starts_with("/api/")) {
            send_error(res, 404, "Not found");
            return;
        }
        // The app's own pages (/sources, /documents/7) are drawn by the
        // frontend: answer them with index.html and let React Router route.
        if (!index_html.empty() && req.method == "GET" && std::filesystem::exists(index_html)) {
            res.status = 200;
            res.set_content(read_file(index_html.string()), "text/html; charset=utf-8");
        }
    });
}

}  // namespace search::api
