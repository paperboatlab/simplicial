// The page server (serve_files): Simplicial's page and its routes under /__paperboat/, for this computer only. What
// its route files share: the folder or hub the page works in, the paperboat CLI, and each subject's routes.

#pragma once

#include <filesystem>
#include <mutex>
#include <string>

#include <nlohmann/json.hpp>

#include "http.hpp"

namespace paperboat::core::web {

using json = nlohmann::json;

// What the page works in, switched at runtime (one per page server; plans/2026-11-26_11-05_one_file_workflow.md).
extern std::mutex workspace_lock;
extern json current_workspace;  // {kind, root, name, hub?} or null: the Start page

std::string paperboat_cli();
fs::path hub_root(const std::string& cli, const std::string& id);
fs::path root_of(const std::string& cli, const std::string& uri);
fs::path canonical_or_normal(const fs::path& p);
fs::path opened_root();

// Each subject's routes: an answer, or (hub_route) nullptr when the path is none of the page server's own.
ix::HttpResponsePtr station_route(const std::string& path, const ix::HttpRequestPtr& request, const std::string& cli);
ix::HttpResponsePtr package_route(const std::string& path, const ix::HttpRequestPtr& request, const std::string& cli);
ix::HttpResponsePtr workspace_route(const std::string& path, const ix::HttpRequestPtr& request,
                                    const std::string& cli);
ix::HttpResponsePtr hub_route(const std::string& path, const ix::HttpRequestPtr& request, const std::string& remote);

}  // namespace paperboat::core::web
