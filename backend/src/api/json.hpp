#pragma once

// Engine structs -> JSON, with the exact field names of
// docs/api-contract.md (camelCase, optional fields left out when empty).

#include <nlohmann/json.hpp>

#include "search/engine/types.hpp"

namespace search::api {

using json = nlohmann::json;

[[nodiscard]] json to_json(const engine::Source& source);
[[nodiscard]] json to_json(const engine::SourceRef& source);
[[nodiscard]] json to_json(const engine::Location& location);
[[nodiscard]] json to_json(const engine::SearchResponse& response);
[[nodiscard]] json to_json(const engine::DocumentView& document);

}  // namespace search::api
