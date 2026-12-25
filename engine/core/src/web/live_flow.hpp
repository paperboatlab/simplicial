#pragma once

#include "page_server.hpp"

namespace paperboat::core::web {

// Both the ordinary Save and live batches take this lock through the rename.
extern std::mutex file_writer;
bool editing_live(const fs::path& file);
ix::HttpResponsePtr live_flow(const Ask& a);
ix::HttpResponsePtr hub_presence(const Ask& a);
ix::HttpResponsePtr revoke_live(const std::string& body);
/** `file` as hubs::inside gave it for `root`. `as_new`: only where no file is, whichever server or app puts one there
 *  meanwhile (412 then, as `unchanged`). */
ix::HttpResponsePtr write_file(const fs::path& root, const fs::path& file, const std::string& bytes,
                               const std::function<bool()>& unchanged = {}, bool as_new = false);

}  // namespace paperboat::core::web
