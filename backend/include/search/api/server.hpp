#pragma once

#include <cstddef>
#include <filesystem>
#include <string>

#include <httplib.h>

#include "search/engine/engine.hpp"

namespace search::api {

struct ServerOptions {
    /// Which website may call the API from a browser (CORS). "*" = any.
    /// During development the frontend runs on another port
    /// (http://localhost:5173), so the browser asks for this permission.
    std::string cors_origin = "*";

    /// Optional: the built frontend (web/dist). When set, the same server
    /// also serves the app, so the whole product runs as one program.
    std::filesystem::path web_dir;

    /// Largest request body accepted (all files of one upload together).
    std::size_t max_upload_bytes = std::size_t{512} * 1024 * 1024;
};

/// Registers every endpoint of docs/api-contract.md on `server`.
///
/// This layer only translates: HTTP request -> engine call -> JSON answer.
/// It holds no state and makes no decisions; errors thrown by the engine
/// (EngineError) carry the HTTP status to answer with.
void configure(httplib::Server& server, engine::Engine& engine, const ServerOptions& options);

}  // namespace search::api
