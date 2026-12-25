// What a guest of a shared hub may do through the page server (Paperboat's gateway in front of it): change nothing in the
// folders hub.toml names as the hub's own packages, in any way TOML writes them (Malachite refuses the same folders), on
// every route that writes, see the flows saved on the built-in Scratchpad listed without a warning, and save a run's
// results where they may save a flow.

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <future>
#include <iterator>
#include <mutex>
#include <random>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <nlohmann/json.hpp>

#include "paperboat/core/process.hpp"
#include "paperboat/files/files.hpp"

#ifdef PAPERBOAT_TEST_CLI

namespace core = paperboat::core;
namespace fs = std::filesystem;
using json = nlohmann::json;

namespace {

constexpr const char* kFlow = R"({"paperboat":1,"station":{"name":"scratchpad"},"flow":{"nodes":[],"edges":[]}})";
// a hub.toml that names no package
const std::string kHead = "schema = 3\nid = \"lab\"\nname = \"Lab\"\n";

struct Reply {
  int status = 0;
  std::string body;
  std::string msg;  // the refusal's message id
};

constexpr const char* kGuest =
    "X-Paperboat-Gateway: guest-token\r\nX-Paperboat-Hub-Id: lab\r\nX-Paperboat-Hub-Name: Lab\r\n"
    "X-Paperboat-Session-Id: s1\r\nX-Paperboat-Person-Id: p1\r\nX-Paperboat-Person-Name: Ada\r\n";

// One request to the page server on 127.0.0.1:`port` as the gateway sends a guest's, from the page; the host's own page
// has none of `who`.
Reply ask(int port, const std::string& method, const std::string& target, const std::string& body = "",
          const std::string& who = kGuest) {
  const int fd = ::socket(AF_INET, SOCK_STREAM, 0);
  sockaddr_in addr{};
  addr.sin_family = AF_INET;
  addr.sin_port = htons(static_cast<uint16_t>(port));
  addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  std::string out;
  if (::connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof addr) == 0) {
    const std::string req = method + " " + target + " HTTP/1.1\r\nHost: 127.0.0.1:" + std::to_string(port) + "\r\n" +
                            who +
                            "X-Paperboat-Page: 1\r\nContent-Type: application/json\r\n"
                            "Content-Length: " +
                            std::to_string(body.size()) + "\r\nConnection: close\r\n\r\n" + body;
    (void)::send(fd, req.data(), req.size(), 0);
    char buf[4096];
    for (ssize_t n; (n = ::recv(fd, buf, sizeof buf, 0)) > 0;) out.append(buf, static_cast<std::size_t>(n));
  }
  ::close(fd);
  Reply reply;
  if (out.starts_with("HTTP/1.1 ")) reply.status = std::atoi(out.c_str() + 9);
  if (const auto at = out.find("\r\n\r\n"); at != std::string::npos) reply.body = out.substr(at + 4);
  const std::string header = "X-Paperboat-Msg: ";
  if (const auto at = out.find(header); at != std::string::npos)
    reply.msg = out.substr(at + header.size(), out.find('\r', at) - at - header.size());
  return reply;
}

bool connects(int port) {
  const int fd = ::socket(AF_INET, SOCK_STREAM, 0);
  sockaddr_in addr{};
  addr.sin_family = AF_INET;
  addr.sin_port = htons(static_cast<uint16_t>(port));
  addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  const bool ok = ::connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof addr) == 0;
  ::close(fd);
  return ok;
}

// The stand-in's `package make` and `package pack`: what they write and answer, as the CLI does, paths of this computer
// included. A package named "broken" fails in words that name one.
constexpr const char* kPackageCli = R"SH(  "package make "*)
    name=$3; shift 3; files=; hub=; dry=
    while [ $# -gt 0 ]; do
      case $1 in
        --hub) hub=$2; shift 2 ;;
        --license) shift 2 ;;
        --dry-run) dry=1; shift ;;
        --json) shift ;;
        *) files="$files $1"; shift ;;
      esac
    done
    [ "$name" = broken ] && { echo '{"error":"/secret/broken is not writable"}'; exit 1; }
    dir="$hub/packages/$name"
    if [ -n "$dry" ]; then
      rows=; all=; sep=
      for f in $files; do
        rows="$rows$sep{\"file\":\"$f\",\"kind\":\"subsystem-library\",\"label\":\"Subsystems\"}"
        all="$all$sep\"$f\""; sep=,
      done
      echo "{\"name\":\"$name\",\"folder\":\"$dir\",\"files\":[$rows],\"addons\":[{\"kind\":\"subsystem-library\",\"files\":[$all]}],\"installed\":{\"source\":\"/secret/mine\"}}"
    else
      mkdir -p "$dir/subsystem-library" && cp $files "$dir/subsystem-library/"
      printf '[package]\nname = "%s"\nversion = "0.1.0"\n' "$name" > "$dir/paperboat-package.toml"
      echo "{\"name\":\"$name\",\"version\":\"0.1.0\",\"folder\":\"$dir\"}"
    fi ;;
  "package pack "*) name=${3##*/}; : > "$5/$name-0.1.0.pbpkg" && echo "{\"file\":\"$5/$name-0.1.0.pbpkg\"}" ;;
)SH";

// A page server on a hub of its own with a guest's token, and the guests' requests to it. hub.toml is read at every
// request, so a test rewrites it between them.
struct SharedHub {
  fs::path root, hub;
  int port = 0;
  int pid = 0;
  int windows = 0;
  std::string who = kGuest;

  // `own_runs` false: as a Paperboat that names no folder for the share's runs starts the page server. `run_code`: as
  // `paperboat share --run-code` does. `guests` false: the host's own page server on that hub, and the host's requests.
  explicit SharedHub(bool own_runs = true, bool run_code = false, bool guests = true) {
    root = fs::temp_directory_path() / ("pb_shared_guest_" + std::to_string(::getpid()));
    fs::remove_all(root);
    fs::create_directories(root / "web" / "dist");
    fs::create_directories(root / "engine" / "toolkit");
    std::ofstream(root / "commands.toml") << "";
    std::ofstream(root / "web" / "dist" / "index.html") << "<!doctype html>";
    hub = fs::weakly_canonical(root / "hub");
    fs::create_directories(hub / ".paperboat");
    std::ofstream(hub / ".paperboat" / "hub.toml") << kHead;  // a hub has one
    fs::create_directories(root / "tmp");  // the page server's own temporary folder
    // the stand-in for `paperboat hub list --json`: this hub is the hub the guests were let into. And for two examples,
    // one that copies and one that fails in words that name a path of this computer.
    // Until lists(), it is 0.15.1, which has no list and says so in these words, on stdout, with 2.
    std::ofstream(root / "no-command.json") << R"({
  "error": "no command 'list' · paperboat help lists them",
  "msg": "paperboat.msg.no-command"
}
)";
    const fs::path cli = root / "paperboat";
    std::ofstream(cli)
        << "#!/bin/sh\ncase \"$*\" in\n  \"hub list --json\") echo '[{\"id\":\"lab\",\"name\":\"Lab\",\"path\":"
        << json(hub.string()).dump() << "}]' ;;\n"
        << "  \"example list\"*) echo '" << examples().dump() << "' ;;\n"
        << "  \"list --guest " << hub.string() << " --json\") cat '" << (root / "list.json").string()
        << "' 2>/dev/null || { cat '" << (root / "no-command.json").string() << "'; exit 2; } ;;\n"
        << "  \"example copy simplicial/cart --to \"*) mkdir \"$5/cart\" && echo \"{\\\"path\\\":\\\"$5/cart\\\"}\" ;;\n"
        << "  \"example copy thesis/pole --to \"*) mkdir \"$5/pole\" && echo \"{\\\"path\\\":\\\"$5/pole\\\"}\" ;;\n"
        << "  \"example copy simplicial/broken --to \"*) echo '{\"error\":\"/secret/broken is not readable\"}'; exit 1 ;;\n"
        << kPackageCli << "  *) exit 1 ;;\nesac\n";
    fs::permissions(cli, fs::perms::owner_all);
    port = 24000 + static_cast<int>(std::chrono::steady_clock::now().time_since_epoch().count() % 900);
    std::vector<std::pair<std::string, std::string>> env = {{"PAPERBOAT_ROOT", root.string()},
                                                            {"PAPERBOAT_NO_SCRATCHPAD", "1"},
                                                            {"PAPERBOAT_BIN", cli.string()},
                                                            {"TMPDIR", (root / "tmp").string()},
                                                            {"PAPERBOAT_HOME", (root / "home").string()}};
    if (guests)
      env.insert(env.end(), {{"PAPERBOAT_SHARE_HOME", own_runs ? (root / "share").string() : ""},
                             {"PAPERBOAT_SHARE_RUN_CODE", run_code ? "1" : ""},
                             {"PAPERBOAT_GATEWAY_TOKEN", "guest-token"}});
    else who.clear();
    pid = core::ProcessRunner::run_detached(
        {PAPERBOAT_TEST_CLI, "web", "start", "--port", std::to_string(port), "--folder", hub.string()}, root, env,
        root / "web.log");
    REQUIRE(pid > 0);
    for (int i = 0; i < 100 && !connects(port); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(100));
    REQUIRE(connects(port));
  }
  ~SharedHub() {
    core::ProcessRunner::kill_pid(pid);
    fs::remove_all(root);
  }

  // The host's examples: Paperboat's, the hub's own package's, one of the host's own, and two that aren't installed, of
  // Paperboat's index and of another
  json examples() const {
    // as 0.15.1 gives them: one that isn't installed has no path, and Paperboat's own are in no package
    const auto one = [](const std::string& id, const std::string& name, const std::string& path,
                        const std::string& source) {
      json row = {{"app", "simplicial"}, {"description", "A flow"}, {"id", id}, {"kind", ""}, {"name", name}};
      row["source"] = source;
      row["path"] = path.empty() ? json() : json(path);
      row["root"] = path.empty() ? json() : json("/secret");
      row["package"] = source == "examples" ? json() : json(id.substr(0, id.find('/')));
      row["version"] = source == "examples" ? json() : json("0.2.3");
      if (source == "index")
        row.update({{"cache", false}, {"index", "paperboatlab"}, {"install", "paperboat package install " + id}});
      return row;
    };
    return {one("simplicial/cart", "Cart", "/secret/examples/cart", "examples"),
            one("simplicial/broken", "Broken", "/secret/examples/broken", "examples"),
            one("rig/stand", "Stand", (hub / "packages" / "rig" / "stand").string(), "local"),
            one("thesis/pole", "Pole", "/secret/thesis/pole", "package"),
            one("optim/sweep", "Sweep", "", "index"),
            one("group/draft", "Draft", "", "index")};
  }
  // Paperboat says from now on which of them a guest may be told of
  void lists() const {
    json rows = json::array();
    for (const char* id : {"simplicial/cart", "simplicial/broken", "rig/stand", "optim/sweep"})
      rows.push_back({{"id", std::string("example:") + id}, {"kind", "example"}});
    std::ofstream(root / "list.json") << rows;
  }
  void toml(const std::string& text) const {
    fs::create_directories(hub / ".paperboat");
    fs::remove_all(hub / ".paperboat" / "hub.toml");
    std::ofstream(hub / ".paperboat" / "hub.toml") << text;
  }
  // a flow of the hub, as a person made it
  void flow(const std::string& rel, const std::string& text = kFlow) const {
    fs::create_directories((hub / rel).parent_path());
    std::ofstream(hub / rel) << text;
  }
  // a finished run's results, as the engine leaves them in a cache: the share's own, or the host's ("home"); `bytes`
  // more, to make saving them last
  void run(const std::string& name = "run-1.pbr", std::size_t bytes = 0, const char* cache = "share") const {
    const fs::path spool = root / cache / "cache" / "simplicial" / "runs" / name;
    fs::create_directories(spool);
    std::ofstream(spool / "manifest.toml") << "kind = \"results\"\n";
    if (!bytes) return;
    std::minstd_rand noise;
    std::string data(bytes, '\0');
    for (char& c : data) c = static_cast<char>(noise());
    std::ofstream(spool / "data.bin", std::ios::binary) << data;
  }
  // Save results… to `rel`, as the dialog asks for it
  Reply save(const std::string& rel, const std::string& extra = "", const std::string& run = "run-1.pbr") const {
    return ask(port, "POST", "/__paperboat/results/save?hub=lab&path=" + rel, R"({"run":")" + run + '"' + extra + "}");
  }
  const std::string at = "/__paperboat/hub/";
  Reply write(const std::string& rel) const { return ask(port, "POST", at + "file?hub=lab&path=" + rel, kFlow); }
  Reply read(const std::string& rel) const { return ask(port, "GET", at + "file?hub=lab&path=" + rel); }
  // a live-room route (join, steps, save…) on a flow, from a window of its own
  Reply live(const std::string& route, const std::string& rel) {
    return ask(port, "POST", at + "live?hub=lab&path=" + rel,
               json{{"route", route}, {"window", "w" + std::to_string(windows++)}}.dump());
  }
};

// Two names of `folder` that change places for as long as this lives.
struct ChangePlaces {
  std::atomic<bool> over = false;
  std::atomic<int> times = 0, asked = 0;
  std::mutex turn;
  std::thread thread;
  ChangePlaces(const fs::path& folder, const std::string& one, const std::string& other) {
    const auto at = paperboat::files::Beneath::under(folder, one);
    const auto with = paperboat::files::Beneath::under(folder, other);
    if (!at.exchange(with) || !at.exchange(with)) SKIP("this disk swaps no names");
    thread = std::thread([this, at, with] {
      while (!over) {
        while (asked > 0) std::this_thread::yield();
        const std::lock_guard mine(turn);
        times += at.exchange(with) && at.exchange(with) ? 2 : 0;  // at rest where it began
      }
    });
  }
  // The two names at rest where they began, for as long as the answer lives.
  std::unique_lock<std::mutex> still() {
    ++asked;
    std::unique_lock mine(turn);
    --asked;
    return mine;
  }
  ~ChangePlaces() {
    over = true;
    if (thread.joinable()) thread.join();
  }
};

// The ways TOML writes a package's folder (and the ones Malachite and the CLI do), each with the folders it names.
struct Form {
  const char* name;
  std::string toml;
  std::vector<std::string> folders;
};

std::vector<Form> forms() {
  return {
      {"an inline table, as Malachite writes it",
       "[packages]\nmytools = { path = \"customtools/mytools\" }\n",
       {"customtools/mytools"}},
      {"a [packages.x] table", "[packages.other]\npath = \"tools2/other\"\n", {"tools2/other"}},
      {"a dotted key in the table", "[packages]\nmytools.path = \"tools3/dotted\"\n", {"tools3/dotted"}},
      {"a dotted key from the top", "packages.mytools.path = \"tools4/top\"\n", {"tools4/top"}},
      {"quoted keys",
       "[packages]\n\"quoted name\" = { \"path\" = \"tools5/quoted\" }\n'single' = { 'path' = 'tools6/single' }\n"
       "[packages.\"dotted.name\"]\n\"path\" = \"tools7/name\"\n",
       {"tools5/quoted", "tools6/single", "tools7/name"}},
      {"single and double quotes",
       "[packages]\na = { path = 'tools8/literal' }\nb = { path = \"tools9/basic\" }\n",
       {"tools8/literal", "tools9/basic"}},
      {"a trailing comment, and a table with one",
       "[packages]\nmytools = { path = \"tools10/commented\" } # path = \"not/this\"\n[packages.other] # another\n"
       "path = \"tools11/also\" # done\n",
       {"tools10/commented", "tools11/also"}},
      {"a # inside the string", "[packages]\nx = { path = \"tools12/has#hash\" }\n", {"tools12/has#hash"}},
      {"a multi-line literal string", "[packages.ml]\npath = '''tools13/ml'''\n", {"tools13/ml"}},
      {"an array of tables", "[[packages.list]]\npath = \"tools14/list\"\n", {"tools14/list"}},
      {"./ and a trailing slash", "[packages]\nx = { path = \"./tools15//dot/\" }\n", {"tools15/dot"}},
      {"a key that only ends in path", "[packages]\nx = { install_path = \"tools16/ends\" }\n", {"tools16/ends"}},
      {"an array of paths", "[packages]\nx = { paths = [\"tools17/a\", \"tools18/b\"] }\n", {"tools17/a", "tools18/b"}},
      {"packages and a folder under a package", "[packages]\nx = { path = \"tools19/up\" }\n", {"tools19/up/deeper"}},
      {"a table under a path key",
       "[packages]\nx = { path = { dir = \"tools20/dir\" } }\n[packages.y.path]\ndir = \"tools21/sub\"\nlist = [\"tools22/in\"]\n",
       {"tools20/dir", "tools21/sub", "tools22/in"}},
  };
}

}  // namespace

TEST_CASE("a guest changes nothing in a folder hub.toml names as a package, in any form, on every route that writes") {
  SharedHub shared;
  for (const auto& form : forms()) {
    INFO(form.name);
    shared.toml(kHead + form.toml);
    for (const auto& folder : form.folders) {
      INFO(folder);
      shared.flow(folder + "/live.psf");
      shared.flow(folder + "/steps.psf");
      shared.flow(folder + "/other.psf");
      CHECK(shared.write(folder + "/write.psf").status == 403);
      CHECK_FALSE(fs::exists(shared.hub / folder / "write.psf"));
      CHECK(shared.live("join", folder + "/live.psf").status == 403);
      CHECK(shared.live("steps", folder + "/steps.psf").status == 403);
      CHECK(shared.live("save", folder + "/steps.psf").status == 403);
      CHECK(shared.live("leave", folder + "/steps.psf").status == 403);
      // what is only read there stays readable, as in Malachite
      CHECK(shared.read(folder + "/other.psf").status == 200);
    }
    // a folder it doesn't name is the guest's: written, joined, and a route that needs a room says so
    shared.flow("free/live.psf");
    shared.flow("free/steps.psf");
    CHECK(shared.write("free/write.psf").status == 200);
    CHECK(shared.live("join", "free/live.psf").status == 200);
    CHECK(shared.live("steps", "free/steps.psf").status == 412);
    CHECK(shared.live("save", "free/steps.psf").status == 412);
    fs::remove_all(shared.hub / "free");
    for (const auto& folder : form.folders) fs::remove_all(shared.hub / fs::path(folder).begin()->string());
  }
}

TEST_CASE("a declared package folder is protected however it is spelled, and whether or not it is there yet") {
  SharedHub shared;
  const std::string absolute = shared.hub.generic_string() + "/ghost/pkg/";
  const std::vector<std::string> spellings = {"ghost/pkg",   "ghost/pkg/",      "./ghost/pkg/", "ghost//pkg//",
                                              "ghost/pkg/.", "ghost/x/../pkg/", "ghost/./pkg",  "ghost/pkg//.//",
                                              "GHOST/Pkg/",  absolute};
  for (const bool there : {false, true}) {
    for (const auto& spelling : spellings) {
      INFO(spelling << (there ? " (the folder is there)" : " (the folder is not there)"));
      fs::remove_all(shared.hub / "ghost");
      if (there) {
        shared.flow("ghost/pkg/live.psf");
        shared.flow("ghost/pkg/steps.psf");
      }
      shared.toml(kHead + "[packages]\nghost = { path = \"" + spelling + "\" }\n");
      CHECK(shared.write("ghost/pkg/x.psf").status == 403);
      CHECK(shared.write("ghost/pkg/new/x.psf").status == 403);
      CHECK_FALSE(fs::exists(shared.hub / "ghost" / "pkg" / "x.psf"));
      CHECK_FALSE(fs::exists(shared.hub / "ghost" / "pkg" / "new"));
      CHECK(shared.live("join", "ghost/pkg/live.psf").status == 403);
      CHECK(shared.live("steps", "ghost/pkg/steps.psf").status == 403);
      // a neighbour whose name starts the same is the guest's
      CHECK(shared.write("ghost/pkg2/x.psf").status == 200);
      CHECK(shared.write("ghost/other/x.psf").status == 200);
    }
  }
  // and the request may be spelled as it likes too
  shared.toml(kHead + "[packages]\nghost = { path = \"ghost/pkg\" }\n");
  fs::remove_all(shared.hub / "ghost");
  for (const std::string spelling :
       {"ghost//pkg/x.psf", "ghost/./pkg/x.psf", "ghost/x/../pkg/x.psf", "GHOST/PKG/x.psf"}) {
    INFO(spelling);
    CHECK(shared.write(spelling).status == 403);
    CHECK_FALSE(fs::exists(shared.hub / "ghost" / "pkg"));
  }
}

TEST_CASE("a guest's writes into packages/ are refused whatever hub.toml says, and the index packages name no folder") {
  SharedHub shared;
  shared.flow("packages/mytools/live.psf");
  shared.flow("flows/live.psf");
  shared.flow("customtools/mytools/live.psf");
  // a hub.toml that names none
  CHECK(shared.write("packages/mytools/write.psf").status == 403);
  CHECK(shared.live("join", "packages/mytools/live.psf").status == 403);
  CHECK(shared.write("customtools/mytools/write.psf").status == 200);
  CHECK(shared.write("flows/write.psf").status == 200);
  // an index package ("^0.2") and the rest of the settings: no folder
  shared.toml(kHead + "[packages]\noptimization = \"^0.2\"\n[history]\nkeep = 5\n");
  CHECK(shared.write("customtools/mytools/again.psf").status == 200);
  CHECK(shared.live("join", "flows/live.psf").status == 200);
  CHECK(shared.write("packages/mytools/again.psf").status == 403);
}

TEST_CASE("while a hub.toml is gone or empty, what it named last stands for a guest") {
  SharedHub shared;
  shared.flow("flows/live.psf");
  shared.flow("customtools/mytools/live.psf");
  shared.toml(kHead + "[packages]\nx = { path = \"customtools/mytools\" }\n");
  CHECK(shared.write("customtools/mytools/named.psf").status == 403);
  const auto kept = [&] {
    CHECK(shared.write("customtools/mytools/after.psf").status == 403);
    CHECK(shared.live("join", "customtools/mytools/live.psf").status == 403);
    CHECK(shared.write("packages/mytools/after.psf").status == 403);
    CHECK(shared.write("flows/after.psf").status == 200);
  };
  for (const std::string& empty : {std::string(), std::string(" \r\n\n"), std::string("\xEF\xBB\xBF")}) {
    INFO(empty.size());
    shared.toml(empty);
    kept();
  }
  fs::remove_all(shared.hub / ".paperboat" / "hub.toml");
  kept();
  fs::remove_all(shared.hub / ".paperboat");
  kept();
  // and one with words in it counts again
  shared.toml(kHead);
  CHECK(shared.write("customtools/mytools/freed.psf").status == 200);
}

TEST_CASE("with no hub.toml ever read, a guest writes nothing in the hub") {
  SharedHub shared;
  shared.flow("flows/live.psf");
  fs::remove_all(shared.hub / ".paperboat" / "hub.toml");
  for (const std::string state : {"gone", "empty"}) {
    INFO(state);
    if (state == "empty") shared.toml("");
    CHECK(shared.write("flows/write.psf").status == 403);
    CHECK_FALSE(fs::exists(shared.hub / "flows" / "write.psf"));
    CHECK(shared.live("join", "flows/live.psf").status == 403);
    CHECK(shared.read("flows/live.psf").status == 200);  // reading is not writing
  }
  shared.toml(kHead);
  CHECK(shared.write("flows/write.psf").status == 200);
}

TEST_CASE("a guest writes nowhere when hub.toml can't be read or isn't TOML: any folder might be a package") {
  SharedHub shared;
  shared.flow("flows/live.psf");
  shared.flow("flows/other.psf");
  CHECK(shared.write("flows/before.psf").status == 200);
  // not TOML: an unclosed table and an inline table
  for (const std::string& broken :
       {std::string("[packages\nmytools = { path = \"customtools/mytools\" }\n"),
        std::string("[packages]\nmytools = { path = \"customtools/mytools\"\n"),
        std::string("[packages]\nmytools = { path = customtools/mytools }\n"),
        std::string("[packages]\nmytools = { path = \"a\" }\n[packages]\n"),  // a table twice
        std::string("\xff\xfe[packages]\n", 13)}) {  // not UTF-8
    INFO(broken);
    shared.toml(kHead + broken);
    CHECK(shared.write("flows/after.psf").status == 403);
    CHECK_FALSE(fs::exists(shared.hub / "flows" / "after.psf"));
    CHECK(shared.live("join", "flows/live.psf").status == 403);
    CHECK(shared.read("flows/other.psf").status == 200);  // reading is not writing
  }
  // not a file it can read: a folder where the file should be
  fs::remove_all(shared.hub / ".paperboat" / "hub.toml");
  fs::create_directories(shared.hub / ".paperboat" / "hub.toml");
  CHECK(shared.write("flows/after.psf").status == 403);
  CHECK(shared.live("join", "flows/live.psf").status == 403);
  // a link that leads nowhere is a hub.toml that is there and can't be read, not one that isn't
  fs::remove_all(shared.hub / ".paperboat" / "hub.toml");
  fs::create_symlink(shared.root / "nowhere.toml", shared.hub / ".paperboat" / "hub.toml");
  CHECK(shared.write("flows/after.psf").status == 403);
  CHECK_FALSE(fs::exists(shared.hub / "flows" / "after.psf"));
  CHECK(shared.live("join", "flows/live.psf").status == 403);
  CHECK(shared.read("flows/other.psf").status == 200);
  // one that leads to a file is read as the file is
  std::ofstream(shared.root / "linked.toml") << kHead << "[packages]\nx = { path = \"customtools/mytools\" }\n";
  fs::remove_all(shared.hub / ".paperboat" / "hub.toml");
  fs::create_symlink(shared.root / "linked.toml", shared.hub / ".paperboat" / "hub.toml");
  CHECK(shared.write("flows/after.psf").status == 200);
  CHECK(shared.write("customtools/mytools/after.psf").status == 403);
  // and readable again: the guests are let back in
  shared.toml(kHead);
  CHECK(shared.write("flows/again.psf").status == 200);
}

TEST_CASE("only .paperboat/hub.toml is the hub's: what .malachite/hub.toml declares protects nothing") {
  SharedHub shared;
  fs::create_directories(shared.hub / ".malachite");
  const std::string declared =
      kHead + "[packages]\nmytools = { path = \"customtools/mytools\" }\n[packages.other]\npath = \"tools2/other\"\n";
  std::ofstream(shared.hub / ".malachite" / "hub.toml") << declared;
  shared.flow("customtools/mytools/live.psf");
  shared.flow("tools2/other/live.psf");
  CHECK(shared.write("customtools/mytools/write.psf").status == 200);
  CHECK(shared.write("tools2/other/write.psf").status == 200);
  CHECK(shared.live("join", "customtools/mytools/live.psf").status == 200);
  // packages/ and a dot folder (the old one too) are not a guest's
  CHECK(shared.write("packages/mytools/write.psf").status == 403);
  CHECK(shared.write(".malachite/hub.toml").status == 403);
  CHECK(shared.read(".malachite/hub.toml").status == 403);
  // and the same declarations in the folder #653 names are a hub's: refused
  shared.toml(declared);
  CHECK(shared.write("customtools/mytools/again.psf").status == 403);
  CHECK(shared.write("tools2/other/again.psf").status == 403);
}

TEST_CASE("a path that is the hub itself names all of it; one that leaves it, or says nothing, names nothing in it") {
  SharedHub shared;
  shared.flow("flows/live.psf");
  for (const std::string whole : {".", "./", "flows/.."}) {
    INFO(whole);
    shared.toml(kHead + "[packages]\nx = { path = \"" + whole + "\" }\n");
    CHECK(shared.write("flows/write.psf").status == 403);
    CHECK(shared.live("join", "flows/live.psf").status == 403);
  }
  for (const std::string nothing : {"../outside", "/somewhere/else", ""}) {
    INFO(nothing);
    shared.toml(kHead + "[packages]\nx = { path = \"" + nothing + "\" }\n");
    CHECK(shared.write("flows/write.psf").status == 200);
  }
}

TEST_CASE("a guest changes nothing in a package folder that is a link, nor through one") {
  SharedHub shared;
  shared.flow("real/live.psf");
  fs::create_directory_symlink(shared.hub / "real", shared.hub / "linked");
  // hub.toml names the link: the folder it leads to is the package's
  shared.toml(kHead + "[packages]\nx = { path = \"linked\" }\n");
  CHECK(shared.write("real/write.psf").status == 403);
  CHECK(shared.write("linked/write.psf").status == 403);
  CHECK(shared.live("join", "real/live.psf").status == 403);
  // hub.toml names the folder: the link into it is no way in
  shared.toml(kHead + "[packages]\nx = { path = \"real\" }\n");
  CHECK(shared.write("linked/write.psf").status == 403);
  CHECK(shared.live("join", "linked/live.psf").status == 403);
  CHECK_FALSE(fs::exists(shared.hub / "real" / "write.psf"));
  // a named link counts where it leads now, with the hub.toml that named it gone
  shared.toml(kHead + "[packages]\nx = { path = \"linked\" }\n");
  CHECK(shared.write("real/named.psf").status == 403);
  fs::remove_all(shared.hub / ".paperboat" / "hub.toml");
  shared.flow("moved/live.psf");
  fs::remove(shared.hub / "linked");
  fs::create_directory_symlink(shared.hub / "moved", shared.hub / "linked");
  CHECK(shared.write("moved/write.psf").status == 403);
  CHECK(shared.write("real/write.psf").status == 200);
}

TEST_CASE(
    "the shared listing knows the built-in Scratchpad: its flows carry no warning, a missing station still does") {
  SharedHub shared;
  const auto header = [](const std::string& station) {
    return std::string(R"({"paperboat":1,"station":)") + station + R"(,"flow":{"nodes":[],"edges":[]}})";
  };
  shared.flow("flows/sketch.psf", header(R"({"name":"scratchpad"})"));
  shared.flow("flows/versioned.psf", header(R"({"name":"scratchpad","version":"0.3.0"})"));
  shared.flow("flows/nameless.psf", header(R"({"name":""})"));  // a pre-fix shared session's: the Scratchpad's too
  shared.flow("flows/lost.psf", header(R"({"name":"pendulum","version":"0.2.0"})"));
  const auto listing = ask(shared.port, "GET", "/__paperboat/hub/files?hub=lab");
  REQUIRE(listing.status == 200);
  const json rows = json::parse(listing.body);
  const auto row = [&](const std::string& path) {
    const auto at = std::ranges::find_if(rows, [&](const json& r) { return r.value("path", "") == path; });
    REQUIRE(at != rows.end());
    return *at;
  };
  for (const char* path : {"flows/sketch.psf", "flows/versioned.psf", "flows/nameless.psf"}) {
    INFO(path);
    CHECK_FALSE(row(path).contains("warn"));
    CHECK(row(path).contains("station"));
    CHECK(row(path).contains("mtime"));
  }
  CHECK(row("flows/sketch.psf")["station"]["name"] == "scratchpad");
  CHECK(row("flows/lost.psf").value("warn", "") == "pendulum 0.2.0 not found");
}

std::string read_all(const fs::path& file) {
  std::ifstream in(file, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), {}};
}

// every file, folder and link under `root` with what each holds, the server's log aside
std::vector<std::string> everything_in(const fs::path& root) {
  std::vector<std::string> out;
  for (const auto& e : fs::recursive_directory_iterator(root)) {
    if (e.path().filename() == "web.log") continue;
    out.push_back(e.path().string() + (fs::is_regular_file(e.symlink_status()) ? " " + read_all(e.path()) : ""));
  }
  std::ranges::sort(out);
  return out;
}

TEST_CASE("a guest saves a run's results into the hub, and is asked before a file is replaced") {
  SharedHub shared;
  shared.run();
  const fs::path file = shared.hub / "runs" / "tracking.pbr";
  CHECK(shared.save("runs%2Ftracking.pbr").status == 200);
  CHECK(read_all(file).starts_with("PK"));
  // everybody's Files lists it
  CHECK(ask(shared.port, "GET", "/__paperboat/hub/files?hub=lab").body.find("runs/tracking.pbr") != std::string::npos);

  std::ofstream(file, std::ios::trunc) << "an earlier run";
  const Reply again = shared.save("runs%2Ftracking.pbr");
  CHECK(again.status == 409);
  CHECK(again.msg == "simplicial.msg.results-exists");
  CHECK(read_all(file) == "an earlier run");
  CHECK(shared.save("runs%2Ftracking.pbr", R"(,"replace":true)").status == 200);
  CHECK(read_all(file).starts_with("PK"));

  std::ofstream(file, std::ios::trunc) << "an earlier run";
  fs::permissions(file, fs::perms::owner_write, fs::perm_options::remove);
  const Reply kept = shared.save("runs%2Ftracking.pbr", R"(,"replace":true)");
  CHECK(kept.status == 403);
  CHECK(kept.msg == "simplicial.msg.file-read-only");
  CHECK(read_all(file) == "an earlier run");
  // no temporary file is left beside it
  CHECK(std::distance(fs::directory_iterator(shared.hub / "runs"), fs::directory_iterator{}) == 1);
}

TEST_CASE("a guest saves results only where they may save a flow, and is refused in the same words") {
  SharedHub shared;
  shared.run();
  const fs::path outside = shared.root / "outside";
  fs::create_directories(outside);
  std::ofstream(outside / "there.pbr") << "not the hub's";
  shared.toml(kHead + "[packages]\ntools = { path = \"tools\" }\n");
  shared.flow("packages/mytools/keep.psf");
  shared.flow("tools/keep.psf");
  fs::create_directories(shared.hub / ".hidden");
  fs::create_directory_symlink(outside, shared.hub / "out");
  fs::create_directory_symlink(shared.hub / "tools", shared.hub / "shortcut");
  fs::create_symlink(outside / "there.pbr", shared.hub / "there.pbr");
  const auto before = everything_in(shared.root);

  const auto refused = [&](const std::string& rel) {
    INFO(rel);
    const Reply saved = shared.save(rel + ".pbr", R"(,"replace":true)");
    CHECK(saved.status == 403);
    CHECK(saved.msg == "simplicial.msg.not-this-folder");
    CHECK(saved.msg == shared.write(rel + ".psf").msg);
  };
  // outside the hub, under a hidden folder, into a package's folder, through a link
  for (const char* rel :
       {"..%2Fx", "runs%2F..%2F..%2Fx", "%2Ftmp%2Fx", ".paperboat%2Fx", ".PAPERBOAT%2Fx", ".hidden%2Fx", "packages%2Fx",
        "packages%2Fmytools%2Fx", "Packages%2Fmytools%2Fx", "tools%2Fx", "out%2Fx", "shortcut%2Fx"})
    refused(rel);
  // a link that is the file itself
  CHECK(shared.save("there.pbr", R"(,"replace":true)").msg == "simplicial.msg.not-this-folder");
  // another hub, and a folder of the computer's
  const std::string body = R"({"run":"run-1.pbr"})";
  CHECK(ask(shared.port, "POST", "/__paperboat/results/save?hub=other&path=x.pbr", body).msg ==
        "simplicial.msg.not-this-folder");
  CHECK(ask(shared.port, "POST", "/__paperboat/results/save?folder=" + outside.string() + "&path=x.pbr", body).msg ==
        "simplicial.msg.not-this-folder");
  CHECK(everything_in(shared.root) == before);
  // a hub.toml that isn't TOML: any folder might be a package
  shared.toml("[[[");
  refused("runs%2Fx");
  CHECK_FALSE(fs::exists(shared.hub / "runs"));
  // a link to nothing is a file that is there: asked about, then itself replaced, never written through
  shared.toml(kHead);
  fs::create_symlink(outside / "new.pbr", shared.hub / "new.pbr");
  CHECK(shared.save("new.pbr").msg == "simplicial.msg.results-exists");
  CHECK(shared.save("new.pbr", R"(,"replace":true)").status == 200);
  CHECK(fs::is_regular_file(fs::symlink_status(shared.hub / "new.pbr")));
  CHECK_FALSE(fs::exists(outside / "new.pbr"));
}

TEST_CASE("what a shared hub reads and saves is beneath the hub") {
  SharedHub shared;
  shared.run();
  const fs::path outside = shared.root / "outside";
  const std::string other = json{{"paperboat", 1},
                                 {"station", {{"name", "elsewhere"}}},
                                 {"flow", {{"nodes", json::array()}, {"edges", json::array()}}}}
                                .dump();
  shared.flow("rigs/arm.psf");
  fs::create_directories(outside);
  std::ofstream(outside / "arm.psf") << other;
  std::ofstream(outside / "saved.psf") << other;
  std::ofstream(outside / "saved.pbr") << "elsewhere";
  fs::create_directory_symlink(outside, shared.hub / "away");
  const auto before = everything_in(outside);

  const std::string q = "?hub=lab&path=rigs%2F";
  {
    ChangePlaces places(shared.hub, "rigs", "away");
    const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(20);
    for (int i = 0; i < 400 && std::chrono::steady_clock::now() < until; ++i) {
      // now and then the folder is still, and each of these is answered
      const auto still = i % 20 == 0 ? places.still() : std::unique_lock<std::mutex>();
      for (const Reply& got :
           {ask(shared.port, "GET", shared.at + "file" + q + "arm.psf"),
            ask(shared.port, "GET", shared.at + "preview" + q + "arm.psf"), shared.live("join", "rigs%2Farm.psf")}) {
        REQUIRE(got.body.find("elsewhere") == std::string::npos);
        if (still) CHECK(got.status == 200);
      }
      const int written = shared.write("rigs%2Fsaved.psf").status;
      if (still) CHECK(written == 200);
      if (i % 4 == 0) {
        const int saved = shared.save("rigs%2Fsaved.pbr", R"(,"replace":true)").status;
        if (still) CHECK(saved == 200);
      }
    }
    CHECK(places.times > 100);
  }
  CHECK(everything_in(outside) == before);
  CHECK(read_all(shared.hub / "rigs" / "arm.psf") == kFlow);
}

TEST_CASE("of guests saving one name at once, one writes their own run there and the others are asked") {
  SharedHub shared;
  const fs::path file = shared.hub / "runs" / "tracking.pbr";
  std::vector<std::string> runs;
  std::vector<std::uintmax_t> size;  // of each run saved alone, to tell whose the file is
  for (std::size_t i = 0; i < 4; ++i) {
    const std::string name = "run-" + std::to_string(i) + ".pbr";
    shared.run(name, (std::size_t{8} << 20) + (i << 16));  // long enough to write that the saves meet
    runs.push_back(name);
    CHECK(shared.save("alone.pbr", R"(,"replace":true)", name).status == 200);
    size.push_back(fs::file_size(shared.hub / "alone.pbr"));
  }
  std::vector<int> status(runs.size());
  std::vector<std::thread> people;
  for (std::size_t i = 0; i < runs.size(); ++i)
    people.emplace_back([&, i] { status[i] = shared.save("runs%2Ftracking.pbr", "", runs[i]).status; });
  for (auto& person : people) person.join();
  CHECK(std::ranges::count(status, 200) == 1);
  CHECK(std::ranges::count(status, 409) == 3);
  const auto saved = static_cast<std::size_t>(std::ranges::find(status, 200) - status.begin());
  REQUIRE(saved < status.size());
  CHECK(fs::file_size(file) == size[saved]);
}

TEST_CASE("a guest who names a run of the host's own Simplicial is answered as for a run that is gone") {
  SharedHub shared;
  shared.run("hosts.pbr", 0, "home");
  const Reply hosts = shared.save("x.pbr", "", "hosts.pbr"), gone = shared.save("x.pbr", "", "gone.pbr");
  CHECK(hosts.status == 404);
  CHECK(hosts.msg == "simplicial.msg.results-gone");
  CHECK(hosts.status == gone.status);
  CHECK(hosts.msg == gone.msg);
  CHECK(hosts.body == gone.body);
  CHECK_FALSE(fs::exists(shared.hub / "x.pbr"));
}

TEST_CASE("with no folder of its own for runs, a share saves none: not the host's either") {
  SharedHub shared(false);
  shared.run("hosts.pbr", 0, "home");
  const Reply reply = shared.save("x.pbr", "", "hosts.pbr");
  CHECK(reply.status == 403);
  CHECK(reply.msg == "simplicial.msg.not-shared");
  CHECK_FALSE(fs::exists(shared.hub / "x.pbr"));
}

TEST_CASE("what a shared hub doesn't have is said in a guest's words, not the words for this computer") {
  SharedHub shared;
  for (const char* target :
       {"/__paperboat/hubs", "/__paperboat/settings", "/__paperboat/hub/sessions?hub=lab", "/__paperboat/status"}) {
    INFO(target);
    const Reply reply = ask(shared.port, "GET", target);
    CHECK(reply.status == 403);
    CHECK(reply.msg == "simplicial.msg.not-shared");
    CHECK(reply.body.find("localhost") == std::string::npos);
  }
  const Reply chosen = ask(shared.port, "POST", "/__paperboat/workspace", R"({"hub":"lab"})");
  CHECK(chosen.status == 403);
  CHECK(chosen.msg == "simplicial.msg.not-shared");
}

TEST_CASE("a guest lists examples with no path of this computer's, and copies one into a new folder of the hub") {
  SharedHub shared;
  const Reply list = ask(shared.port, "GET", "/__paperboat/examples");
  REQUIRE(list.status == 200);
  CHECK(list.body.find("simplicial/cart") != std::string::npos);
  CHECK(list.body.find("secret") == std::string::npos);

  const std::string copy = "/__paperboat/example/copy?id=";
  const Reply made = ask(shared.port, "POST", copy + "simplicial/cart");
  CHECK(made.status == 200);
  CHECK(json::parse(made.body, nullptr, false) == json{{"path", "cart"}});
  CHECK(fs::is_directory(shared.hub / "cart"));

  const Reply again = ask(shared.port, "POST", copy + "simplicial/cart");
  CHECK(again.status == 409);
  CHECK(again.msg == "simplicial.msg.in-hub-already");
  const Reply failed = ask(shared.port, "POST", copy + "simplicial/broken");
  CHECK(failed.status == 502);
  CHECK(failed.msg == "simplicial.msg.copy-failed");
  CHECK(failed.body.find("secret") == std::string::npos);

  // never a place the guest names, and no window on this computer
  CHECK(ask(shared.port, "POST", copy + "simplicial/cart&to=/tmp").status == 403);
  const Reply opened = ask(shared.port, "POST", "/__paperboat/example/open?id=simplicial/cart");
  CHECK(opened.status == 403);
  CHECK(opened.msg == "simplicial.msg.not-shared");
}

TEST_CASE("a guest's examples are Paperboat's and the hub's own") {
  SharedHub shared;
  const bool lists = GENERATE(false, true);  // whether Paperboat says where each is from
  CAPTURE(lists);
  if (lists) shared.lists();
  const Reply list = ask(shared.port, "GET", "/__paperboat/examples");
  REQUIRE(list.status == 200);
  std::vector<std::string> ids;
  for (const auto& e : json::parse(list.body)) ids.push_back(e.value("id", ""));
  std::vector<std::string> told = {"simplicial/cart", "simplicial/broken", "rig/stand"};
  if (lists) told.push_back("optim/sweep");
  CHECK(ids == told);

  // Copy says of another the same as of one there isn't
  const std::string copy = "/__paperboat/example/copy?id=";
  const Reply other = ask(shared.port, "POST", copy + "thesis/pole"), none = ask(shared.port, "POST", copy + "no/such");
  CHECK(other.status == 502);
  CHECK(other.body == none.body);
  CHECK_FALSE(fs::exists(shared.hub / "pole"));
}

TEST_CASE("a live step changes what a subsystem holds, its place and its values, and never breaks how they nest") {
  SharedHub shared;
  const auto block = [](const std::string& id) { return json{{"id", id}, {"type", "gain"}, {"pos", {0, 0}}}; };
  const auto group = [](const std::string& id, const json& nodes, const json& more = json::object()) {
    json out = {{"id", id}, {"kind", "subsystem"}, {"nodes", nodes}};
    out.update(more);
    return out;
  };
  const json flow = {{"nodes", {block("a"), block("b"), block("c")}},
                     {"edges", json::array()},
                     {"groups", json::array({group("ctl", {"a", "b"}, {{"values", {{"k", 1}}}})})}};
  std::ofstream(shared.hub / "motor.psf")
      << json{{"paperboat", 1}, {"station", {{"name", "scratchpad"}}}, {"flow", flow}}.dump();
  const auto post = [&](json body) {
    body["window"] = "w";
    return ask(shared.port, "POST", shared.at + "live?hub=lab&path=motor.psf", body.dump());
  };
  const json joined = json::parse(post({{"route", "join"}}).body);
  json now = json::parse(joined["text"].get<std::string>());
  int version = 0;
  const auto step = [&](const json& groups) {
    json next = now;
    next["flow"]["groups"] = groups;
    const Reply r = post({{"route", "steps"},
                          {"session", joined["session"]},
                          {"epoch", 1},
                          {"version", version},
                          {"batch", "b" + std::to_string(version)},
                          {"steps", {{{"before", now}, {"after", next}}}}});
    if (r.status == 200) {
      now = next;
      ++version;
    }
    return r.status;
  };
  // json::array, as a list of one in braces is taken for the one itself
  const auto groups = [](std::initializer_list<json> of) { return json::array_t(of); };
  // moved, a value of it changed, a block out of it, one put in, and another subsystem in it
  CHECK(step(groups({group("ctl", {"a", "b"}, {{"pos", {40, 20}}, {"values", {{"k", 5}}}})})) == 200);
  CHECK(step(groups({group("ctl", {"a"}), group("inner", {"b", "c"}, {{"parent", "ctl"}})})) == 200);
  CHECK(step(groups({group("ctl", {"a"}), group("part", json::array(), {{"source", {{"path", "part.pss"}}}})})) == 200);
  const json kept = now["flow"]["groups"];
  const std::vector<std::pair<const char*, json>> refused = {
      {"a block in two of them", groups({group("ctl", {"a"}), group("other", {"a"})})},
      {"a block that isn't there", groups({group("ctl", {"a", "gone"})})},
      {"in one that isn't there", groups({group("ctl", {"a"}, {{"parent", "gone"}})})},
      {"in itself", groups({group("ctl", {"a"}, {{"parent", "ctl"}})})},
      {"in each other", groups({group("ctl", {"a"}, {{"parent", "in"}}), group("in", {"b"}, {{"parent", "ctl"}})})},
      {"with the id of a block", groups({group("a", {"b"})})},
      {"twice", groups({group("ctl", {"a"}), group("ctl", {"b"})})},
      {"of no kind", groups({group("ctl", {"a"}, {{"kind", "folder"}})})},
      {"at no place", groups({group("ctl", {"a"}, {{"pos", {"left", 2}}})})},
      {"with values that aren't by name", groups({group("ctl", {"a"}, {{"values", {1, 2}}})})},
      {"of a file with no path", groups({group("ctl", json::array(), {{"source", {{"name", "part"}}}})})},
      {"not a list", json{{"ctl", 1}}},
  };
  for (const auto& [what, list] : refused) {
    INFO(what);
    CHECK(step(list) == 422);
  }
  std::ifstream in(shared.hub / "motor.psf");
  CHECK(json::parse(in)["flow"]["groups"] == kept);
}

TEST_CASE("a guest copies no example over a folder hub.toml names as a package") {
  SharedHub shared;
  shared.toml(kHead + "[packages]\ncart = { path = \"cart\" }\n");
  const Reply reply = ask(shared.port, "POST", "/__paperboat/example/copy?id=simplicial/cart");
  CHECK(reply.status == 403);
  CHECK_FALSE(fs::exists(shared.hub / "cart"));
}

TEST_CASE("a guest's recent files are this hub's, by their paths in it, and not a guest's to clear") {
  SharedHub shared;
  shared.flow("flows/a.psf");
  shared.flow(".hidden/b.psf");
  std::ofstream(shared.root / "outside.psf") << kFlow;
  json recent = json::array();
  const auto add = [&](const char* kind, const fs::path& path) {
    recent.push_back({{"kind", kind}, {"path", path.string()}, {"app", "simplicial"}, {"at", 1}});
  };
  add("file", shared.hub / "flows" / "a.psf");
  add("file", shared.hub / ".hidden" / "b.psf");
  add("file", shared.hub / "gone.psf");
  add("file", shared.root / "outside.psf");
  add("folder", shared.hub / "flows");
  const fs::path kept = shared.root / "home" / "recent.json";
  fs::create_directories(kept.parent_path());
  std::ofstream(kept) << json{{"version", 1}, {"recent", recent}}.dump();

  const Reply got = ask(shared.port, "GET", "/__paperboat/recent");
  REQUIRE(got.status == 200);
  const json rows = json::parse(got.body, nullptr, false)["recent"];
  REQUIRE(rows.size() == 1);
  CHECK(rows[0]["path"] == "flows/a.psf");
  CHECK(rows[0]["hub"] == "lab");
  CHECK(got.body.find(shared.root.string()) == std::string::npos);

  CHECK(ask(shared.port, "POST", "/__paperboat/recent", R"({"clear":true})").status == 403);
  CHECK(json::parse(std::ifstream(kept), nullptr, false)["recent"].size() == recent.size());
}

TEST_CASE("a guest without permission to run code makes and packs packages of .pss files only") {
  SharedHub shared;
  shared.flow("subs/tank.pss");
  shared.flow("subs/model.runtime.toml");
  const auto post = [&](const std::string& route, const json& body) {
    return ask(shared.port, "POST", "/__paperboat/package/" + route, body.dump());
  };
  const json both = {"subs/tank.pss", "subs/model.runtime.toml"};

  // the dry run lists the other file, greyed with why, and names no path of this computer's
  const Reply dry = post("make", {{"name", "tools"}, {"files", both}, {"dry", true}});
  REQUIRE(dry.status == 200);
  CHECK(dry.body.find(shared.root.string()) == std::string::npos);
  CHECK(dry.body.find("secret") == std::string::npos);
  const json rows = json::parse(dry.body, nullptr, false)["files"];
  REQUIRE(rows.size() == 2);
  CHECK(rows[0]["file"] == "Lab/subs/tank.pss");
  CHECK(rows[1]["file"] == "Lab/subs/model.runtime.toml");
  CHECK(rows[1]["kind"].is_null());
  CHECK(rows[1]["why"] == "needs host permission");

  const Reply refused = post("make", {{"name", "tools"}, {"files", both}});
  CHECK(refused.status == 403);
  CHECK(refused.msg == "simplicial.msg.make-needs-permission");
  CHECK_FALSE(fs::exists(shared.hub / "packages"));

  const Reply made = post("make", {{"name", "tools"}, {"files", {"subs/tank.pss"}}});
  REQUIRE(made.status == 200);
  CHECK(json::parse(made.body, nullptr, false)["folder"] == "packages/tools");
  CHECK(made.body.find(shared.root.string()) == std::string::npos);
  CHECK(fs::is_regular_file(shared.hub / "packages" / "tools" / "subsystem-library" / "tank.pss"));

  // never over a folder that is there
  const Reply again = post("make", {{"name", "tools"}, {"files", {"subs/tank.pss"}}});
  CHECK(again.status == 409);
  CHECK(again.msg == "simplicial.msg.in-hub-already");

  // a file the host put there since: the folder is looked at, not what the page says of it
  std::ofstream(shared.hub / "packages" / "tools" / "tool.jl") << "run()";
  const Reply held = post("pack", {{"folder", "packages/tools"}, {"to", "."}});
  CHECK(held.status == 403);
  CHECK(held.msg == "simplicial.msg.pack-needs-permission");
  fs::remove(shared.hub / "packages" / "tools" / "tool.jl");

  // no new folder to pack aside in: refused, and nothing in the hub
  if (::geteuid() != 0) {  // root writes anywhere
    fs::permissions(shared.root / "tmp", fs::perms::owner_read | fs::perms::owner_exec);
    const Reply nowhere = post("pack", {{"folder", "packages/tools"}, {"to", "."}});
    fs::permissions(shared.root / "tmp", fs::perms::owner_all);
    CHECK(nowhere.status == 500);
    CHECK(nowhere.msg == "simplicial.msg.package-failed");
    CHECK_FALSE(fs::exists(shared.hub / "tools-0.1.0.pbpkg"));
  }

  const Reply packed = post("pack", {{"folder", "packages/tools"}, {"to", "."}});
  REQUIRE(packed.status == 200);
  CHECK(json::parse(packed.body, nullptr, false) ==
        json{{"file", "tools-0.1.0.pbpkg"}, {"line", "packed tools 0.1.0 → tools-0.1.0.pbpkg"}});
  CHECK(fs::is_regular_file(shared.hub / "tools-0.1.0.pbpkg"));
  CHECK(fs::is_empty(shared.root / "tmp"));  // the folder packed in is gone

  // never over a file that is there: the next free name, and the answer names it
  std::ofstream(shared.hub / "tools-0.1.0.pbpkg") << "kept";
  const Reply next = post("pack", {{"folder", "packages/tools"}, {"to", "."}});
  REQUIRE(next.status == 200);
  CHECK(json::parse(next.body, nullptr, false)["file"] == "tools-0.1.0-2.pbpkg");
  CHECK(fs::is_regular_file(shared.hub / "tools-0.1.0-2.pbpkg"));
  std::string kept;
  std::getline(std::ifstream(shared.hub / "tools-0.1.0.pbpkg"), kept);
  CHECK(kept == "kept");

  // only what was made here, to the hub's top, and never an install
  CHECK(post("pack", {{"folder", "subs"}, {"to", "."}}).msg == "simplicial.msg.not-made-here");
  CHECK(post("pack", {{"folder", "packages/tools"}, {"to", "/tmp"}}).status == 403);
  CHECK(post("make", {{"name", "other"}, {"files", {"subs/tank.pss"}}, {"to", "/tmp"}}).status == 403);
  CHECK(ask(shared.port, "POST", "/__paperboat/package/install?from=packages/tools").status == 403);
}

TEST_CASE("a guest with permission to run code packages any file, and a failure names no path") {
  SharedHub shared(true, true);
  shared.flow("subs/model.runtime.toml");
  const auto make = [&](const std::string& name) {
    return ask(shared.port, "POST", "/__paperboat/package/make",
               json{{"name", name}, {"files", {"subs/model.runtime.toml"}}}.dump());
  };
  CHECK(make("models").status == 200);
  const Reply broken = make("broken");
  CHECK(broken.status == 502);
  CHECK(broken.msg == "simplicial.msg.package-failed");
  CHECK(broken.body.find("secret") == std::string::npos);
}

TEST_CASE("a guest makes no package over what hub.toml names, or from a file a guest can't read") {
  SharedHub shared;
  shared.flow("subs/tank.pss");
  shared.flow(".hidden/own.pss");
  std::ofstream(shared.root / "outside.pss") << "{}";
  const auto make = [&](const std::string& name, const std::string& file) {
    return ask(shared.port, "POST", "/__paperboat/package/make", json{{"name", name}, {"files", {file}}}.dump());
  };
  shared.toml(kHead + "[packages]\nmine = { path = \"elsewhere\" }\nother = { path = \"packages/deep/in\" }\n");
  CHECK(make("mine", "subs/tank.pss").status == 409);
  CHECK(make("deep", "subs/tank.pss").status == 403);
  CHECK(make("fine", ".hidden/own.pss").status == 400);
  CHECK(make("fine", "../outside.pss").status == 400);
  CHECK_FALSE(fs::exists(shared.hub / "packages"));
}

// A flow of these blocks
json blocks(const std::vector<std::string>& ids) {
  json doc = json::parse(kFlow);
  for (const auto& id : ids) doc["flow"]["nodes"].push_back({{"id", id}, {"type", "constant"}});
  return doc;
}

json with_block(json doc, const std::string& id) {
  doc["flow"]["nodes"].push_back({{"id", id}, {"type", "constant"}});
  return doc;
}

std::vector<std::string> blocks_in(const json& doc) {
  std::vector<std::string> ids;
  for (const auto& node : doc["flow"]["nodes"]) ids.push_back(node["id"]);
  std::ranges::sort(ids);
  return ids;
}

std::vector<std::string> names_in(const fs::path& folder) {
  std::vector<std::string> names;
  for (const auto& e : fs::directory_iterator(folder)) names.push_back(e.path().filename().string());
  std::ranges::sort(names);
  return names;
}

// Whether a save that was asked for waits, its bytes beside the file already, for the one who holds it.
bool waits(const std::future<Reply>& save, const fs::path& folder) {
  using namespace std::chrono_literals;
  for (int i = 0; i < 2000; ++i) {
    if (save.wait_for(5ms) == std::future_status::ready) return false;
    const auto names = names_in(folder);
    if (std::ranges::any_of(names, [](const std::string& name) { return name.starts_with(".saving-"); }))
      return save.wait_for(200ms) != std::future_status::ready;
  }
  return false;
}

// One window's part in the live session of a flow, as the page has it.
struct Window {
  const SharedHub& shared;
  std::string rel, name, session;
  int version = 0;
  json doc;  // what a step changes: the flow, the board and the variables

  Reply send(json request) const {
    request["window"] = name;
    if (!session.empty()) request["session"] = session;
    return ask(shared.port, "POST", shared.at + "live?hub=lab&path=" + rel, request.dump());
  }
  Window(const SharedHub& hub, std::string flow, std::string window)
      : shared(hub), rel(std::move(flow)), name(std::move(window)) {
    const Reply joined = send({{"route", "join"}});
    REQUIRE(joined.status == 200);
    const json room = json::parse(joined.body);
    session = room["session"];
    version = room["version"];
    doc = json::parse(room["text"].get<std::string>());
  }
  Reply add(const std::string& block) const {
    return send({{"route", "steps"},
                 {"epoch", 1},
                 {"version", version},
                 {"batch", name + "-" + block},
                 {"steps", {{{"before", doc}, {"after", with_block(doc, block)}}}}});
  }
  // The steps of others that an answer has
  void follow(const Reply& reply) {
    const json news = json::parse(reply.body);
    for (const auto& entry : news.at("steps")) {
      CHECK(entry["step"]["before"] == doc);
      doc = entry["step"]["after"];
    }
    version = news["version"];
  }
};

TEST_CASE("a save changes nothing in a flow that another program wrote while it was on its way") {
  const bool guest = GENERATE(true, false);
  INFO((guest ? "a guest" : "the host"));
  const SharedHub shared(true, false, guest);
  const fs::path folder = shared.hub / "flows";
  const auto flow = paperboat::files::Beneath::under(shared.hub, "flows/cart.psf");
  const std::string file = shared.at + "file?hub=lab&path=flows/cart.psf";
  const std::string mine = blocks({"a", "mine"}).dump(2), theirs = blocks({"a", "theirs"}).dump(2);
  struct Save {
    std::string what, target, body;
    bool is_new = false;
  };
  const Save asked =
      GENERATE_COPY(Save{"over the flow its window opened", file + "&compare=1",
                         json{{"before", blocks({"a"})}, {"text", mine}}.dump()},
                    Save{"over the flow as it is", file, mine}, Save{"as a new flow", file + "&create=1", mine, true});
  INFO(asked.what);
  fs::create_directories(folder);
  if (!asked.is_new) shared.flow("flows/cart.psf", blocks({"a"}).dump(2));

  std::future<Reply> save;
  {
    const paperboat::files::Hold held(flow);
    save =
        std::async(std::launch::async, [&] { return ask(shared.port, "POST", asked.target, asked.body, shared.who); });
    REQUIRE(waits(save, folder));
    flow.put(theirs);
  }
  const Reply reply = save.get();
  CHECK(reply.status == 409);
  CHECK(reply.msg == (asked.is_new ? "simplicial.msg.flow-exists" : "simplicial.msg.bad-request"));
  CHECK(read_all(folder / "cart.psf") == theirs);
  CHECK(names_in(folder) == std::vector<std::string>{"cart.psf"});
}

TEST_CASE("what another program writes into a live flow is one more step of it, and the window's own follows") {
  SharedHub shared;
  const fs::path folder = shared.hub / "flows";
  const auto flow = paperboat::files::Beneath::under(shared.hub, "flows/cart.psf");
  shared.flow("flows/cart.psf", blocks({"a"}).dump(2));
  Window window(shared, "flows/cart.psf", "one");

  std::future<Reply> step;
  {
    const paperboat::files::Hold held(flow);
    step = std::async(std::launch::async, [&] { return window.add("mine"); });
    REQUIRE(waits(step, folder));
    flow.put(blocks({"a", "theirs"}).dump(2));
  }
  const Reply overtaken = step.get();
  REQUIRE(overtaken.status == 409);
  CHECK(blocks_in(json::parse(read_all(folder / "cart.psf"))) == std::vector<std::string>{"a", "theirs"});
  window.follow(overtaken);
  CHECK(window.version == 1);
  CHECK(json::parse(overtaken.body)["steps"][0]["by"] == "");  // no window's
  CHECK(window.add("mine").status == 200);
  const json disk = json::parse(read_all(folder / "cart.psf"));
  CHECK(blocks_in(disk) == std::vector<std::string>{"a", "mine", "theirs"});
  CHECK(disk["station"] == blocks({})["station"]);
  CHECK(names_in(folder) == std::vector<std::string>{"cart.psf"});

  // written between two steps, it is one just the same
  flow.put(with_block(disk, "later").dump());
  const Reply here = window.send({{"route", "here"}});
  REQUIRE(here.status == 200);
  CHECK(json::parse(here.body)["version"] == 3);

  // what each window has as it opened the flow is not theirs to change: the session ends, and each opens the flow again
  json other = json::parse(read_all(folder / "cart.psf"));
  other["station"]["name"] = "pendulum";
  flow.put(other.dump());
  CHECK(window.send({{"route", "here"}}).status == 412);
  CHECK(json::parse(read_all(folder / "cart.psf")) == other);
}

TEST_CASE("a window's save, a live window's steps and another program write one flow, and each block is in it") {
  SharedHub shared;
  constexpr int kEach = 15;
  const fs::path file = shared.hub / "flows" / "cart.psf";
  const auto flow = paperboat::files::Beneath::under(shared.hub, "flows/cart.psf");
  shared.flow("flows/cart.psf", blocks({"a"}).dump(2));
  Window window(shared, "flows/cart.psf", "one");
  std::vector<std::string> all{"a"};
  for (int i = 0; i < kEach; ++i)
    for (const char* who : {"live", "program", "other"}) all.push_back(who + std::to_string(i));
  std::ranges::sort(all);

  const auto program = [&](const std::string& who) {
    for (int i = 0; i < kEach; ++i) {
      const paperboat::files::Hold held(flow);
      if (!flow.put(with_block(json::parse(flow.whole()), who + std::to_string(i)).dump(2), {.hold = true})) --i;
    }
  };
  auto one = std::async(std::launch::async, program, "program");
  auto other = std::async(std::launch::async, program, "other");
  int refused = 0;
  for (int i = 0; i < kEach; ++i) {
    Reply step = window.add("live" + std::to_string(i));
    for (; step.status == 409 && refused < 1000; ++refused) {
      window.follow(step);
      step = window.add("live" + std::to_string(i));
    }
    REQUIRE(step.status == 200);
    window.doc = with_block(window.doc, "live" + std::to_string(i));
    ++window.version;
  }
  one.get();
  other.get();
  CHECK(blocks_in(json::parse(read_all(file))) == all);
}

TEST_CASE("the file beside a flow that is held is in no list, and is no flow to open or to edit live") {
  const bool guest = GENERATE(true, false);
  INFO((guest ? "a guest" : "the host"));
  const SharedHub shared(true, false, guest);
  shared.flow("flows/cart.psf");
  const paperboat::files::Hold held(paperboat::files::Beneath::under(shared.hub, "flows/cart.psf"));
  const std::string mark = ".cart.psf.writing";
  REQUIRE(names_in(shared.hub / "flows") == std::vector<std::string>{mark, "cart.psf"});
  const Reply list = ask(shared.port, "GET", shared.at + "files?hub=lab", "", shared.who);
  REQUIRE(list.status == 200);
  CHECK(list.body.find("cart.psf") != std::string::npos);
  CHECK(list.body.find("writing") == std::string::npos);
  const std::string there = "?hub=lab&path=flows/" + mark;
  const std::string join = R"({"route":"join","window":"w"})";
  CHECK(ask(shared.port, "GET", shared.at + "file" + there, "", shared.who).status == (guest ? 403 : 400));
  CHECK(ask(shared.port, "POST", shared.at + "live" + there, join, shared.who).status == 403);
  if (guest) CHECK(ask(shared.port, "GET", shared.at + "preview" + there).status == 403);
}

#endif
