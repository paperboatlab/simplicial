#pragma once

// A flow file's subsystems, for a run without a window (--run): a station runs blocks with values, so what the page
// does before it runs a flow is done here (web/src/flow/pssLinks.ts resolveLinks, web/src/flow/pss.ts resolveMasks).

#include <filesystem>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

namespace paperboat::core {

// The flow file `psf` with the inside of each linked subsystem (.pss) read in, its ids under the group's (`ctl/pid`),
// and every group's parameters filled in. `file` is where it lies: a link is beside it, inside the same hub or folder.
// A value for a parameter its .pss no longer has is added to `left_out`. Throws std::invalid_argument for a .pss that
// isn't there or can't be read.
nlohmann::json with_subsystems(nlohmann::json psf, const std::filesystem::path& file,
                               std::vector<std::string>& left_out);

}  // namespace paperboat::core
