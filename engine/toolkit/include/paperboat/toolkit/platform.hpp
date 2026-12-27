#pragma once

// The few operating-system facts the engine and the CLI ask for, the same on Linux and Windows.

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace paperboat::platform {

int current_pid();
bool is_tty(int fd);                   // 0 stdin, 1 stdout, 2 stderr
std::filesystem::path exe_path();      // the running executable, or empty
std::filesystem::path home_dir();      // $HOME or %USERPROFILE%, or empty
std::uint64_t free_memory_mb();        // the memory a program can still take, in MiB; 0 when the system does not say
// A new folder under the temporary one, <prefix><random>, that only this user opens: never one that was there, so never
// one somebody else made or linked. Empty when none can be made. The caller removes it.
std::filesystem::path new_temp_dir(const std::string& prefix);
// paperboat's runtime dir, paperboatd's (paperboat/docs/control.md): $PAPERBOAT_RUNTIME_DIR, else
// $XDG_RUNTIME_DIR/paperboat, else <tmp>/paperboat-<uid>; on Windows, <paperboat home>/run
std::filesystem::path runtime_dir();

// The cmake to run: the one recorded in `build_dir`'s CMakeCache.txt (or the nearest one above
// it), else the one that configured the build this program came from, else "cmake" from PATH.
// A build made by Visual Studio or a Developer prompt keeps its cmake off PATH afterwards, and
// the cache names the exact one that can read the build.
std::string cmake_command(const std::filesystem::path& build_dir);

// A program run as a tool (an interpreter, a compiler, CMake, git, paperboat) never comes from a hub or a station
// folder: not from one, nor through a search path or an environment variable that leads into one.

// From now on no tool comes from `folder`, or from the hub that holds it (the folder with .paperboat/hub.toml). The
// home folder, and one that holds it, is none of either: the person's own programs are there.
void keep_tools_out_of(const std::filesystem::path& folder);
// The same for the hub that holds `folder` alone, when one does: a working folder, say.
void keep_tools_out_of_hub_at(const std::filesystem::path& folder);
// Whether `path` is in a folder tools are kept out of, by its own name or by where its links lead.
bool kept_out(const std::filesystem::path& path);
// The folders of `list` (as PATH) a tool may come from: whole paths, none kept out.
std::string tool_folders(std::string_view list);
// The environment variable `name`, one naming a tool or where tools are; empty when it leads into a folder kept out.
std::string tool_env(const char* name);
// The program `name` as a tool is run: the first on the PATH's tool folders, or empty; a path is returned as it is.
std::filesystem::path find_tool(const std::string& name);
// What a program started from here must see instead of this process's environment (PATH and the like without the
// folders kept out, no variable that names a tool in one); an empty value: the variable is not set.
std::vector<std::pair<std::string, std::string>> tool_environment_changes();
#ifndef _WIN32
// This process's environment as a started program gets it, `own` over it: "NAME=value" entries.
std::vector<std::string> tool_environment(const std::vector<std::pair<std::string, std::string>>& own);
#endif

}  // namespace paperboat::platform
