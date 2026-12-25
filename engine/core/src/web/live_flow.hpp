#pragma once

#include "page_server.hpp"

namespace paperboat::core::web {

// Both the ordinary Save and live batches take this lock through the rename.
extern std::mutex file_writer;
bool editing_live(const fs::path& file);
ix::HttpResponsePtr live_flow(const Ask& a);
ix::HttpResponsePtr hub_presence(const Ask& a);
// Files moved `path` to the trash as the entry `id`, or `id` came back from it, from `from` to `to`: the windows that have
// it open, or a file in it, are told (hub_presence). With file_writer held.
void went_to_trash(const fs::path& root, const std::string& path, const std::string& id);
void came_back(const fs::path& root, const std::string& id, const std::string& from, const std::string& to);
ix::HttpResponsePtr revoke_live(const std::string& body);
/** `file` as hubs::inside gave it for `root`. `as_new`: only where no file is, whichever server or app puts one there
 *  meanwhile (412 then, as `unchanged`). */
ix::HttpResponsePtr write_file(const fs::path& root, const fs::path& file, const std::string& bytes,
                               const std::function<bool()>& unchanged = {}, bool as_new = false);

}  // namespace paperboat::core::web
