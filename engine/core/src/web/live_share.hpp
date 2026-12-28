// The host's window while a `paperboat share` of the open hub runs (paperboat::shares): the share has the live copy of
// its flows, so the page's live requests and presence go there, as the hub's author. The rest stays with this server.

#pragma once

#include <optional>

#include <paperboat/shares/shares.hpp>

#include "page_server.hpp"

namespace paperboat::core::web {

// The running share of the folder `root` that has the live copy of its flows: looked for anew when `now`, else every two
// seconds.
std::optional<paperboat::shares::Share> share_of(const fs::path& root, bool now);
// The page's request answered by the share; 503 when it has gone.
ix::HttpResponsePtr pass_to_share(const paperboat::shares::Share& share, const ix::HttpRequestPtr& request);

}  // namespace paperboat::core::web
