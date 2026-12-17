#include "json.hpp"

namespace search::api {

json to_json(const engine::Source& source) {
    json j = {
        {"id", source.id},
        {"name", source.name},
        {"kind", engine::to_string(source.kind)},
        {"status", engine::to_string(source.status)},
        {"documentCount", source.document_count},
        {"createdAt", source.created_at},
    };
    if (source.status == engine::SourceStatus::failed && !source.error.empty()) j["error"] = source.error;
    if (source.status == engine::SourceStatus::ready && !source.warning.empty()) j["warning"] = source.warning;
    if (source.kind == engine::SourceKind::website) {
        j["url"] = source.url;
        j["maxPages"] = source.max_pages;
    }
    if (source.kind == engine::SourceKind::obsidian) j["vaultName"] = source.vault_name;
    if (!source.folder.empty()) {
        j["folder"] = source.folder;
        j["watching"] = source.watching;
        if (!source.synced_at.empty()) j["syncedAt"] = source.synced_at;
    }
    return j;
}

json to_json(const engine::SourceRef& source) {
    json j = {{"id", source.id}, {"name", source.name}, {"kind", engine::to_string(source.kind)}};
    if (!source.vault_name.empty()) j["vaultName"] = source.vault_name;
    return j;
}

json to_json(const engine::Location& location) {
    json j = {{"type", location.type}};
    if (!location.path.empty()) j["path"] = location.path;
    if (!location.url.empty()) j["url"] = location.url;
    if (location.page > 0) j["page"] = location.page;
    return j;
}

json to_json(const engine::SearchResponse& response) {
    json results = json::array();
    for (const engine::SearchResult& r : response.results) {
        json highlights = json::array();
        for (const auto& h : r.highlights) {
            highlights.push_back({{"field", h.field}, {"start", h.range.start}, {"end", h.range.end}});
        }
        json item = {
            {"id", r.id},
            {"title", r.title},
            {"snippet", r.snippet},
            {"score", r.score},
            {"highlights", highlights},
            {"source", to_json(r.source)},
            {"location", to_json(r.location)},
        };
        if (!r.explanation.empty()) {
            json factors = json::array();
            for (const auto& f : r.explanation) {
                factors.push_back({{"label", f.label}, {"value", f.value}, {"detail", f.detail}});
            }
            item["explanation"] = factors;
        }
        results.push_back(std::move(item));
    }
    return {
        {"results", results},
        {"total", response.total},
        {"page", response.page},
        {"pageSize", response.page_size},
        {"tookMs", response.took_ms},
        {"didYouMean", response.did_you_mean ? json(*response.did_you_mean) : json(nullptr)},
    };
}

json to_json(const engine::DocumentView& document) {
    json highlights = json::array();
    for (const auto& h : document.highlights) {
        highlights.push_back({{"start", h.start}, {"end", h.end}});
    }
    json j = {
        {"id", document.id},
        {"title", document.title},
        {"source", to_json(document.source)},
        {"location", to_json(document.location)},
        {"content", document.content},
        {"highlights", highlights},
    };
    if (document.has_file) j["fileUrl"] = "/api/documents/" + document.id + "/file";
    return j;
}

}  // namespace search::api
