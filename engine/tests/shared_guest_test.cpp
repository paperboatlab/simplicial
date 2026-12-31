// What a guest of a shared hub may do through the page server (Paperboat's gateway in front of it): change nothing in the
// folders hub.toml names as the hub's own packages, in any way TOML writes them (Malachite refuses the same folders), nor
// in a hub inside the hub, on every route that writes, see the flows saved on the built-in Scratchpad listed without a warning, use Files' Delete and
// the hub's Trash as the host does, but for those packages, read and write results files by Paperboat's service
// (/__paperboat/pbr/), in the folder that is open and no other, and save a run's results there where they may save a flow.

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <future>
#include <iterator>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include <condition_variable>

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <ixwebsocket/IXWebSocket.h>
#include <nlohmann/json.hpp>

#include "paperboat/core/process.hpp"
#include "paperboat/files/files.hpp"
#include "paperboat/pbr/results.hpp"
#include "test_port.hpp"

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
  std::string head;  // the status line and headers
};

// Who asks: the headers Paperboat's gateway adds for that guest; "" for the host's own page, which has none.
std::string headers_of(const std::string& person) {
  if (person.empty()) return "";
  const std::string id = person == "Ada" ? "1" : "2";
  return "X-Paperboat-Gateway: guest-token\r\nX-Paperboat-Hub-Id: lab\r\nX-Paperboat-Hub-Name: Lab\r\n"
         "X-Paperboat-Session-Id: s" +
         id + "\r\nX-Paperboat-Person-Id: p" + id + "\r\nX-Paperboat-Person-Name: " + person + "\r\n";
}
const std::string kGuest = headers_of("Ada");
// From Paperboat 0.18.0 on the share says what each person may do too.
std::string may(const std::string& person, const std::string& right) {
  return headers_of(person) + "X-Paperboat-Person-May: " + right + "\r\n";
}

// The body that came in chunks; "cut short" when its end never came.
std::string of_chunks(const std::string& sent) {
  std::string body;
  for (std::size_t at = 0;;) {
    const auto line = sent.find("\r\n", at);
    if (line == std::string::npos) return "cut short";
    const std::size_t n = std::stoul(sent.substr(at, line - at), nullptr, 16);
    if (n == 0) return body;
    if (sent.size() < line + 2 + n + 2) return "cut short";
    body += sent.substr(line + 2, n);
    at = line + 2 + n + 2;
  }
}

// One request to the page server on 127.0.0.1:`port`, from the page of `who`.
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
  if (const auto at = out.find("\r\n\r\n"); at != std::string::npos) {
    reply.head = out.substr(0, at + 2);
    reply.body = out.substr(at + 4);
    if (out.find("Transfer-Encoding: chunked") < at) reply.body = of_chunks(reply.body);
  }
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

// A results file of `rows` samples.
void results_at(const fs::path& file, int rows = 3, paperboat::pbr::Form form = paperboat::pbr::Form::zip) {
  namespace pbr = paperboat::pbr;
  fs::create_directories(file.parent_path());
  pbr::ResultsWriter w(file);
  auto& table = w.open_table("main", {"t", "x"});
  for (int i = 0; i < rows; ++i) table.append({i * 0.5, i / 3.0});
  w.close(form);
}

// The stand-in's `package make` and `package pack`: what they write and answer, as the CLI does, paths of this computer
// included. A package named "broken" fails in words that name one. What it was told of needs is in <root>/told.
constexpr const char* kPackageCli = R"SH(  "package make "*)
    name=$3; shift 3; files=; hub=; dry=; more=
    while [ $# -gt 0 ]; do
      case $1 in
        --hub) hub=$2; shift 2 ;;
        --license) shift 2 ;;
        --needs) printf %s "$2" > "${hub%/*}/told"; shift 2
          more=',"unpackaged":[{"kind":"toolkit","name":"lab-blocks","why":"in no package"}],"dependencies":{"mine":"^1.0.0"}' ;;
        --guest) printf ' %s' "$2" >> "${hub%/*}/told"; shift 2 ;;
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
      echo "{\"name\":\"$name\",\"folder\":\"$dir\",\"files\":[$rows],\"addons\":[{\"kind\":\"subsystem-library\",\"files\":[$all]}],\"installed\":{\"source\":\"/secret/mine\"}$more}"
    else
      mkdir -p "$dir/subsystem-library" && cp $files "$dir/subsystem-library/"
      printf '[package]\nname = "%s"\nversion = "0.1.0"\n' "$name" > "$dir/paperboat-package.toml"
      echo "{\"name\":\"$name\",\"version\":\"0.1.0\",\"folder\":\"$dir\"$more}"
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
  // The host's own Simplicial on the same hub, once host() started it: another server, as a share is one of its own.
  int host_port = 0;
  int host_pid = 0;
  int service_pid = 0;  // Paperboat's results service, once service() started it
  std::string who = kGuest;

  // `own_runs` false: as a Paperboat that names no folder for the share's runs starts the page server. `run_code`: as
  // `paperboat share --run-code` does. `guests` false: the host's own page server on that hub, and the host's requests.
  // `listed` false: the hub is in no list of Paperboat's, as one just copied onto this computer.
  explicit SharedHub(bool own_runs = true, bool run_code = false, bool guests = true, bool listed = true) {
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
    fs::create_directories(root / "run");  // and Paperboat's sockets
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
        << "#!/bin/sh\ncase \"$*\" in\n  \"hub list --json\") echo '"
        << (listed ? json::array({{{"id", "lab"}, {"name", "Lab"}, {"path", hub.string()}}}) : json::array()).dump()
        << "' ;;\n"
        << "  \"example list\"*) echo '" << examples().dump() << "' ;;\n"
        << "  \"list --guest " << hub.string() << " --json\") cat '" << (root / "list.json").string()
        << "' 2>/dev/null || { cat '" << (root / "no-command.json").string() << "'; exit 2; } ;;\n"
        << "  \"example copy simplicial/cart --to \"*) mkdir \"$5/cart\" && echo \"{\\\"path\\\":\\\"$5/cart\\\"}\" ;;\n"
        << "  \"example copy thesis/pole --to \"*) mkdir \"$5/pole\" && echo \"{\\\"path\\\":\\\"$5/pole\\\"}\" ;;\n"
        << "  \"example copy simplicial/broken --to \"*) echo '{\"error\":\"/secret/broken is not readable\"}'; exit 1 ;;\n"
        << kPackageCli << "  *) exit 1 ;;\nesac\n";
    fs::permissions(cli, fs::perms::owner_all);
    port = test_port();
    std::vector<std::pair<std::string, std::string>> env = {{"PAPERBOAT_ROOT", root.string()},
                                                            {"PAPERBOAT_NO_SCRATCHPAD", "1"},
                                                            {"PAPERBOAT_BIN", cli.string()},
                                                            {"PAPERBOATD", "/nonexistent"},
                                                            {"PAPERBOAT_RUNTIME_DIR", (root / "run").string()},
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
  void host() {
    host_port = test_port();
    host_pid = core::ProcessRunner::run_detached(
        {PAPERBOAT_TEST_CLI, "web", "start", "--port", std::to_string(host_port), "--folder", hub.string()}, root,
        {{"PAPERBOAT_ROOT", root.string()},
         {"PAPERBOAT_NO_SCRATCHPAD", "1"},
         {"PAPERBOAT_BIN", (root / "paperboat").string()},
         {"PAPERBOATD", "/nonexistent"},
         {"PAPERBOAT_RUNTIME_DIR", (root / "run").string()},
         {"TMPDIR", (root / "tmp").string()},
         {"PAPERBOAT_HOME", (root / "home").string()}},
        root / "host.log");
    REQUIRE(host_pid > 0);
    for (int i = 0; i < 100 && !connects(host_port); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(100));
    REQUIRE(connects(host_port));
  }
  // Paperboat's results service, on the socket paperboatd has it on: $PBR_SERVICE (scripts/build_pbr_service.sh).
  void service() {
    const char* bin = std::getenv("PBR_SERVICE");
    if (!bin || !*bin) SKIP("no results service: set PBR_SERVICE (scripts/build_pbr_service.sh)");
    const fs::path socket = root / "run" / "pbr.sock";
    service_pid = core::ProcessRunner::run_detached({bin, "--socket", socket.string()}, root,
                                                    {{"PAPERBOAT_HOME", (root / "home").string()}}, root / "pbr.log");
    REQUIRE(service_pid > 0);
    for (int i = 0; i < 100 && !fs::exists(socket); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(100));
    REQUIRE(fs::exists(socket));
  }
  ~SharedHub() {
    core::ProcessRunner::kill_pid(pid);
    if (host_pid > 0) core::ProcessRunner::kill_pid(host_pid);
    if (service_pid > 0) core::ProcessRunner::kill_pid(service_pid);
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
    json rows = {one("simplicial/cart", "Cart", "/secret/examples/cart", "examples"),
                 one("simplicial/broken", "Broken", "/secret/examples/broken", "examples"),
                 one("rig/stand", "Stand", (hub / "packages" / "rig" / "stand").string(), "local"),
                 one("thesis/pole", "Pole", "/secret/thesis/pole", "package"),
                 one("optim/sweep", "Sweep", "", "index"),
                 one("group/draft", "Draft", "", "index")};
    rows[3]["root"] = (fs::weakly_canonical(root) / "around" / "examples").string();  // which a test can fill
    return rows;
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
  // a finished run's results, as the engine keeps them: the share's own, or the host's ("simplicial")
  void run(const std::string& name = "run-1.pbr", int rows = 3, const char* spool = "simplicial-share") const {
    results_at(root / "home" / "cache" / "pbr" / "spool" / spool / name, rows, paperboat::pbr::Form::folder);
  }
  // Save results… to `path`, as the dialog asks for it
  Reply save(const std::string& path, bool replace = false, const std::string& run = "run-1.pbr",
             const std::string& spool = "simplicial-share", const std::string& person = "Ada") const {
    const json body = {{"app", "simplicial"},
                       {"source", {{"spool", spool}, {"run", run}}},
                       {"to", {{"path", path}, {"over", replace}}},
                       {"saved", "user"}};
    return ask(person.empty() ? host_port : port, "POST", "/__paperboat/pbr/subset", body.dump(),
               headers_of(person) + "Paperboat-Pbr: 0\r\n");
  }
  const std::string at = "/__paperboat/hub/";
  Reply write(const std::string& rel) const { return ask(port, "POST", at + "file?hub=lab&path=" + rel, kFlow); }
  Reply read(const std::string& rel) const { return ask(port, "GET", at + "file?hub=lab&path=" + rel); }
  // a hub of its own in the folder `rel` of the hub
  void inner(const std::string& rel) const {
    fs::create_directories(hub / rel / ".paperboat");
    std::ofstream(hub / rel / ".paperboat" / "hub.toml") << "schema = 3\nid = \"inner\"\nname = \"Inner\"\n";
  }
  // a live-room route (join, steps, save…) on a flow, from a window of its own
  Reply live(const std::string& route, const std::string& rel) {
    return ask(port, "POST", at + "live?hub=lab&path=" + rel,
               json{{"route", route}, {"window", "w" + std::to_string(windows++)}}.dump());
  }
};

// A folder that the server can't look into (a container's own, say) for as long as this lives.
struct Closed {
  fs::path dir;
  explicit Closed(fs::path at) : dir(std::move(at)) {
    fs::create_directories(dir / "deep");
    fs::permissions(dir, fs::perms::none);
  }
  ~Closed() { fs::permissions(dir, fs::perms::owner_all); }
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

TEST_CASE(
    "a path that is the hub itself, that leaves it, or that says nothing names no package; another beside it does") {
  SharedHub shared;
  shared.flow("flows/live.psf");
  fs::create_directory_symlink(shared.hub, shared.hub / "round");  // a link to the hub itself
  for (const std::string nothing : {".", "./", "flows/..", "round", "../outside", "/somewhere/else", ""}) {
    INFO(nothing);
    shared.toml(kHead + "[packages]\nx = { path = \"" + nothing + "\" }\ny = { path = \"tools\" }\n");
    CHECK(shared.write("flows/write.psf").status == 200);
    CHECK(shared.live("join", "flows/live.psf").status == 200);
    CHECK(shared.write("tools/write.psf").status == 403);
    CHECK(shared.write("packages/mine/write.psf").status == 403);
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

TEST_CASE("the hub's subsystems come in one answer: every .pss with what it holds, none a guest doesn't see (#243)") {
  SharedHub shared;
  shared.host();
  const std::string tank = R"({"paperboat":1,"kind":"subsystem","name":"tank"})";
  shared.flow("tank.pss", tank);
  shared.flow("lib/deep/valve.pss", R"({"paperboat":1,"kind":"subsystem","name":"valve"})");
  shared.flow("lib/broken.pss", "not json");
  shared.flow(".kept/hidden.pss", tank);
  shared.flow("flows/sketch.psf");
  const auto listed = [](int port, const std::string& who) {
    const Reply reply = ask(port, "GET", "/__paperboat/hub/subsystems?hub=lab", "", who);
    REQUIRE(reply.status == 200);
    std::map<std::string, std::string> names;  // by path
    for (const json& row : json::parse(reply.body))
      names[row.at("path").get<std::string>()] = row.at("pss").at("name").get<std::string>();
    return names;
  };
  const std::map<std::string, std::string> both = {{"lib/deep/valve.pss", "valve"}, {"tank.pss", "tank"}};
  CHECK(listed(shared.port, shared.who) == both);
  CHECK(listed(shared.host_port, "") == both);  // the host's own page
}

std::string read_all(const fs::path& file) {
  std::ifstream in(file, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), {}};
}

// every file, folder and link under `root` with what each holds, the servers' logs aside
std::vector<std::string> everything_in(const fs::path& root) {
  std::vector<std::string> out;
  for (const auto& e : fs::recursive_directory_iterator(root)) {
    if (e.path().filename() == "web.log" || e.path().filename() == "host.log") continue;
    out.push_back(e.path().string() + (fs::is_regular_file(e.symlink_status()) ? " " + read_all(e.path()) : ""));
  }
  std::ranges::sort(out);
  return out;
}

TEST_CASE("the host and a guest save a run's results into the hub, and are asked before a file is replaced") {
  SharedHub shared;
  shared.service();
  shared.host();
  shared.run();
  shared.run("run-1.pbr", 3, "simplicial");
  const std::string person = GENERATE("", "Ada");
  INFO(person);
  const auto save = [&](bool replace) {
    return shared.save("runs/tracking.pbr", replace, "run-1.pbr", person.empty() ? "simplicial" : "simplicial-share",
                       person);
  };
  const fs::path file = shared.hub / "runs" / "tracking.pbr";
  CHECK(save(false).status == 200);
  CHECK(read_all(file).starts_with("PK"));
  // everybody's Files lists it
  CHECK(ask(shared.port, "GET", "/__paperboat/hub/files?hub=lab").body.find("runs/tracking.pbr") != std::string::npos);

  std::ofstream(file, std::ios::trunc) << "an earlier run";
  const Reply again = save(false);
  CHECK(again.status == 409);
  CHECK(json::parse(again.body).at("error").at("code") == "exists");
  CHECK(read_all(file) == "an earlier run");
  CHECK(save(true).status == 200);
  CHECK(read_all(file).starts_with("PK"));

  std::ofstream(file, std::ios::trunc) << "an earlier run";
  fs::permissions(file, fs::perms::owner_write, fs::perm_options::remove);
  CHECK(save(true).status == 403);
  CHECK(read_all(file) == "an earlier run");
  // no temporary file is left beside it
  CHECK(std::distance(fs::directory_iterator(shared.hub / "runs"), fs::directory_iterator{}) == 1);
}

TEST_CASE("a guest saves results only where they may save a flow") {
  SharedHub shared;
  shared.service();
  shared.run();
  const fs::path outside = shared.root / "outside";
  fs::create_directories(outside);
  std::ofstream(outside / "there.pbr") << "not the hub's";
  shared.toml(kHead + "[packages]\ntools = { path = \"tools\" }\n");
  shared.flow("packages/mytools/keep.psf");
  shared.flow("tools/keep.psf");
  shared.inner("theirs/inner");
  fs::create_directories(shared.hub / ".hidden");
  fs::create_directory_symlink(outside, shared.hub / "out");
  fs::create_directory_symlink(shared.hub / "tools", shared.hub / "shortcut");
  fs::create_symlink(outside / "there.pbr", shared.hub / "there.pbr");
  fs::create_symlink(outside / "new.pbr", shared.hub / "new.pbr");  // to nothing
  const auto before = everything_in(shared.root);

  const auto refused = [&](const std::string& path) {
    INFO(path);
    const int saved = shared.save(path + ".pbr", true).status;
    CHECK((saved == 400 || saved == 403));  // no path of the hub's, or a place that isn't theirs
    std::string in_url;
    for (const char c : path) in_url += c == '/' ? "%2F" : std::string(1, c);
    CHECK(shared.write(in_url + ".psf").status == 403);
  };
  // outside the hub, under a hidden folder, into a package's folder or a hub inside the hub, through a link
  for (const char* path : {"../x", "runs/../../x", "/tmp/x", ".paperboat/x", ".PAPERBOAT/x", ".hidden/x", "packages/x",
                           "packages/mytools/x", "Packages/mytools/x", "tools/x", "theirs/inner/x",
                           "theirs/inner/runs/x", "out/x", "shortcut/x"})
    refused(path);
  // a link that is the file itself, whatever it leads to
  for (const char* link : {"there.pbr", "new.pbr"}) CHECK(shared.save(link, true).status == 400);
  // another hub
  CHECK(ask(shared.port, "POST", "/__paperboat/pbr/subset", "{}",
            "X-Paperboat-Gateway: guest-token\r\nX-Paperboat-Hub-Id: other\r\nPaperboat-Pbr: 0\r\n")
            .status == 403);
  CHECK(everything_in(shared.root) == before);
  // a hub.toml that isn't TOML: any folder might be a package
  shared.toml("[[[");
  refused("runs/x");
  CHECK_FALSE(fs::exists(shared.hub / "runs"));
}

TEST_CASE("what a shared hub reads and saves is beneath the hub") {
  SharedHub shared;
  shared.service();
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
        const int saved = shared.save("rigs/saved.pbr", true).status;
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
  shared.service();
  const fs::path file = shared.hub / "runs" / "tracking.pbr";
  std::vector<std::string> runs;
  std::vector<std::uintmax_t> size;  // of each run saved alone, to tell whose the file is
  for (int i = 0; i < 4; ++i) {
    const std::string name = "run-" + std::to_string(i) + ".pbr";
    shared.run(name, 20000 + i * 1000);  // long enough to write that the saves meet
    runs.push_back(name);
    CHECK(shared.save("alone.pbr", true, name).status == 200);
    size.push_back(fs::file_size(shared.hub / "alone.pbr"));
  }
  std::vector<int> status(runs.size());
  std::vector<std::thread> people;
  for (std::size_t i = 0; i < runs.size(); ++i)
    people.emplace_back([&, i] { status[i] = shared.save("runs/tracking.pbr", false, runs[i]).status; });
  for (auto& person : people) person.join();
  CHECK(std::ranges::count(status, 200) == 1);
  CHECK(std::ranges::count(status, 409) == 3);
  const auto saved = static_cast<std::size_t>(std::ranges::find(status, 200) - status.begin());
  REQUIRE(saved < status.size());
  CHECK(fs::file_size(file) == size[saved]);
}

TEST_CASE("a guest reads and saves a run of the share by its name, and none of the host's own Simplicial") {
  SharedHub shared;
  shared.service();
  shared.run();
  shared.run("hosts.pbr", 3, "simplicial");
  const auto get = [&](const std::string& route) {
    return ask(shared.port, "GET", "/__paperboat/pbr/" + route, "", kGuest + "Paperboat-Pbr: 0\r\n");
  };
  CHECK(get("results/signals?path=run-1.pbr&root=spool:simplicial-share").status == 200);
  CHECK(shared.save("x.pbr").status == 200);
  fs::remove(shared.hub / "x.pbr");
  // the other runs are not listed, nor is one changed or removed
  CHECK(get("find?root=spool:simplicial-share").status == 403);
  CHECK(ask(shared.port, "DELETE", "/__paperboat/pbr/runs?path=run-1.pbr&root=spool:simplicial-share", "",
            kGuest + "Paperboat-Pbr: 0\r\n")
            .status == 403);

  // the host's: as one that is gone, and by its own name as if there were none
  for (const char* run : {"hosts.pbr", "gone.pbr"}) {
    INFO(run);
    const Reply saved = shared.save("x.pbr", false, run);
    CHECK(saved.status == 404);
    CHECK(json::parse(saved.body).at("error").at("message") == std::string("no file ") + run);
    CHECK(get(std::string("results/signals?root=spool:simplicial-share&path=") + run).status == 404);
  }
  const Reply hosts = shared.save("x.pbr", false, "hosts.pbr", "simplicial"),
              gone = shared.save("x.pbr", false, "gone.pbr", "simplicial");
  CHECK(hosts.status == 403);
  CHECK(hosts.body == gone.body);
  CHECK(get("results/signals?root=spool:simplicial&path=hosts.pbr").status == 404);  // looked for in the hub
  CHECK_FALSE(fs::exists(shared.hub / "x.pbr"));
}

TEST_CASE("with no folder of its own for runs, a share saves none: not the host's either") {
  SharedHub shared(false);
  shared.service();
  shared.run("hosts.pbr", 3, "simplicial");
  CHECK(shared.save("x.pbr", false, "hosts.pbr", "simplicial").status == 403);
  CHECK(ask(shared.port, "GET", "/__paperboat/pbr/results/signals?path=hosts.pbr&root=spool:simplicial", "", kGuest)
            .status == 404);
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

TEST_CASE("a shared hub that Paperboat doesn't list yet shows its files") {
  SharedHub shared(true, false, true, /*listed=*/false);
  shared.flow("flows/sketch.psf");
  const Reply workspace = ask(shared.port, "GET", "/__paperboat/workspace");
  REQUIRE(workspace.status == 200);
  CHECK(json::parse(workspace.body).at("workspace").at("hub") == "lab");
  const Reply files = ask(shared.port, "GET", "/__paperboat/hub/files?hub=lab");
  REQUIRE(files.status == 200);
  CHECK(files.body.find("flows/sketch.psf") != std::string::npos);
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
  CHECK(refused.body.find("The host hasn't let you run code in this hub") != std::string::npos);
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
  CHECK(held.body.find("The host hasn't let you run code in this hub") != std::string::npos);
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
  CHECK(ask(shared.port, "POST", "/__paperboat/app/reopen?action=update&app=simplicial&dry=1").status == 403);
}

TEST_CASE("a guest's package needs the toolkits its files name, and Paperboat is told that a guest makes it") {
  SharedHub shared;
  shared.flow("subs/tank.pss", R"({"toolkits":[{"name":"lab-blocks","version":"^0.1.0"}]})");
  const auto make = [&](const json& more) {
    json body = {{"name", "tools"}, {"files", {"subs/tank.pss"}}};
    body.update(more);
    return ask(shared.port, "POST", "/__paperboat/package/make", body.dump());
  };
  const auto told = [&] {
    std::string line;
    std::getline(std::ifstream(shared.root / "told"), line);
    fs::remove(shared.root / "told");
    return line;
  };
  const std::string asked = R"([{"kind":"toolkit","name":"lab-blocks","range":"^0.1.0"}] )" + shared.hub.string();

  const Reply dry = make({{"dry", true}});
  REQUIRE(dry.status == 200);
  CHECK(told() == asked);
  const json said = json::parse(dry.body, nullptr, false);
  CHECK(said["needs"] ==
        json::array(
            {{{"kind", "toolkit"}, {"name", "lab-blocks"}, {"range", "^0.1.0"}, {"files", {"Lab/subs/tank.pss"}}}}));
  CHECK(said["unpackaged"] == json::array({{{"kind", "toolkit"}, {"name", "lab-blocks"}, {"why", "in no package"}}}));
  CHECK(dry.body.find("mine") == std::string::npos);  // a package of the host's
  CHECK(dry.body.find(shared.root.string()) == std::string::npos);

  // the package made says it too: who installs it has to have that toolkit
  const Reply made = make(json::object());
  REQUIRE(made.status == 200);
  CHECK(told() == asked);
  CHECK(json::parse(made.body, nullptr, false).value("unpackaged", json()) == said["unpackaged"]);
  CHECK(made.body.find("mine") == std::string::npos);
  CHECK(made.body.find(shared.root.string()) == std::string::npos);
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

TEST_CASE("who may run code is said for each person, and PAPERBOAT_SHARE_RUN_CODE counts only when it isn't") {
  for (const bool run_code : {false, true}) {  // PAPERBOAT_SHARE_RUN_CODE, as the share started this server
    CAPTURE(run_code);
    SharedHub shared(true, run_code);
    shared.flow("subs/model.runtime.toml");
    const auto make = [&](const std::string& name, const std::string& who) {
      return ask(shared.port, "POST", "/__paperboat/package/make",
                 json{{"name", name}, {"files", {"subs/model.runtime.toml"}}}.dump(), who);
    };
    const auto pack = [&](const std::string& who) {
      return ask(shared.port, "POST", "/__paperboat/package/pack",
                 json{{"folder", "packages/adas"}, {"to", "."}}.dump(), who);
    };

    // one who may and one who may only edit, on the same hub
    CHECK(make("adas", may("Ada", "run")).status == 200);
    const Reply bos = make("bos", may("Bo", "edit"));
    CHECK(bos.status == 403);
    CHECK(bos.msg == "simplicial.msg.make-needs-permission");
    CHECK(pack(may("Bo", "edit")).msg == "simplicial.msg.pack-needs-permission");
    CHECK(pack(may("Ada", "run")).status == 200);
    // the host took Ada's right away while she was in: her next request says so
    CHECK(make("later", may("Ada", "edit")).status == 403);
    // a share that says none has the one word it started the server with
    CHECK(make("older", headers_of("Bo")).status == (run_code ? 200 : 403));

    // a browser that says it itself is not the share: it is answered nothing, and told that this server knows rights
    const std::string says = "X-Paperboat-Person-May: run\r\n";
    for (const std::string& browser : {says, "X-Paperboat-Gateway: a-guess\r\n" + says, std::string()}) {
      const Reply nobody = make("nobodys", browser);
      CHECK(nobody.status == 403);
      CHECK(nobody.msg == "simplicial.msg.not-here");
      CHECK(nobody.head.find("X-Paperboat-Rights: 1\r\n") != std::string::npos);
    }
    const Reply probe = ask(shared.port, "GET", "/", "", "");  // what the share asks as it starts the server
    CHECK(probe.status == 403);
    CHECK(probe.head.find("X-Paperboat-Rights: 1\r\n") != std::string::npos);
    CHECK_FALSE(fs::exists(shared.hub / "packages" / "nobodys"));
  }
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
  CHECK(reply.msg == (asked.is_new ? "simplicial.msg.flow-exists" : "simplicial.msg.flow-changed"));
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

TEST_CASE("a flow that others edit live is not saved over, and the window is told so in words of its own") {
  SharedHub shared;
  shared.flow("flows/cart.psf", blocks({"a"}).dump(2));
  Window window(shared, "flows/cart.psf", "one");
  const Reply reply = ask(shared.port, "POST", shared.at + "file?hub=lab&path=flows/cart.psf", blocks({"b"}).dump(2));
  CHECK(reply.status == 409);
  CHECK(reply.msg == "simplicial.msg.flow-live");
  CHECK(reply.body ==
        "This flow is being edited live. Save a copy, or open it again without saving and choose Edit live.\n");
  CHECK(blocks_in(json::parse(read_all(shared.hub / "flows" / "cart.psf"))) == std::vector<std::string>{"a"});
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

// ── Files' Delete and the Trash (simplicial#604) ──

namespace {

/** One person at the shared hub's trash, by the page's own requests: a guest, or "" the host (SharedHub::host). */
struct At {
  const SharedHub& shared;
  std::string person;
  std::string where = "?hub=lab";

  Reply send(const std::string& method, const std::string& route, const std::string& body = "") const {
    return ask(person.empty() ? shared.host_port : shared.port, method, route, body, headers_of(person));
  }
  Reply post(const std::string& step, const json& body) const {
    return send("POST", "/__paperboat/hub/trash" + step + where, body.dump());
  }
  Reply trash(const std::string& path) const { return post("", {{"path", path}}); }
  Reply restore(const std::string& id) const { return post("/restore", {{"id", id}}); }
  json list() const {
    const Reply r = send("GET", "/__paperboat/hub/trash" + where);
    INFO(r.body);
    REQUIRE(r.status == 200);
    return json::parse(r.body)["list"];
  }
  /** What the page is told of the flow it has open. */
  json away(const std::string& flow, const std::string& window) const {
    const Reply r = send("POST", "/__paperboat/hub/presence?hub=lab", json{{"window", window}, {"flow", flow}}.dump());
    REQUIRE(r.status == 200);
    const json told = json::parse(r.body);
    return told.contains("away") ? told["away"] : json();
  }
  /** One request of a live flow's window. */
  Reply live(const std::string& flow, const json& body) const {
    return send("POST", "/__paperboat/hub/live?hub=lab&path=" + flow, body.dump());
  }
};

std::string field(const Reply& r, const char* key) {
  INFO(r.body);
  REQUIRE(r.status == 200);
  return json::parse(r.body).at(key);
}

/** An entry another app, or a folder from elsewhere, may have left in `trash`. */
void entry(const fs::path& trash, const std::string& id, const std::string& path, const std::string& time) {
  fs::create_directories((trash / id / path).parent_path());
  std::ofstream(trash / id / path) << "kept";
  std::ofstream(trash / id / "trashed.json")
      << json{{"path", path}, {"kind", "file"}, {"time", time}, {"actor", "Julix"}};
}
constexpr const char* kLongAgo = "2000-01-01T00:00:00.000Z";

}  // namespace

TEST_CASE("what one person deletes in a shared hub is in the hub's Trash for everybody, and anybody puts it back") {
  SharedHub shared;
  shared.host();
  const At ada{shared, "Ada"}, ben{shared, "Ben"}, host{shared, ""};
  shared.flow("loops/pid.psf", "Ada's flow");
  shared.flow("loops/old/tank.psf", "Ben's flow");
  const std::string id = field(ada.trash("loops/pid.psf"), "id");
  CHECK_FALSE(fs::exists(shared.hub / "loops" / "pid.psf"));
  // the trash of the hub, not of the host's computer: nothing else is made
  CHECK(read_all(shared.hub / ".paperboat" / "trash" / id / "loops" / "pid.psf") == "Ada's flow");
  CHECK_FALSE(fs::exists(shared.hub / ".simplicial"));
  for (const At& one : {ada, ben, host}) {
    const json list = one.list();
    REQUIRE(list.size() == 1);
    CHECK(list[0]["path"] == "loops/pid.psf");
    CHECK(list[0]["actor"] == "Ada");
    CHECK(list[0]["kind"] == "file");
  }
  CHECK(field(ben.restore(id), "path") == "loops/pid.psf");
  CHECK(read_all(shared.hub / "loops" / "pid.psf") == "Ada's flow");
  CHECK(host.list().empty());
  // a second Undo: it is not there any more
  const Reply again = ada.restore(id);
  CHECK(again.status == 410);
  CHECK(again.msg == "simplicial.msg.not-in-trash");

  // a folder, with all that is in it; by the host
  const std::string folder = field(host.trash("loops"), "id");
  CHECK_FALSE(fs::exists(shared.hub / "loops"));
  CHECK(ben.list()[0]["actor"] == "Simplicial");
  CHECK(ben.list()[0]["kind"] == "folder");
  field(ada.restore(folder), "path");
  CHECK(read_all(shared.hub / "loops" / "old" / "tank.psf") == "Ben's flow");
  const Reply gone = ada.trash("loops/none.psf");
  CHECK(gone.status == 404);
  CHECK(gone.msg == "simplicial.msg.file-gone");
}

TEST_CASE("presence says another stamp of the hub's names once a file comes or goes, and not for a save") {
  const SharedHub shared;
  shared.flow("loops/pid.psf", "the first");
  const auto stamp = [&] {
    std::this_thread::sleep_for(std::chrono::milliseconds(700));  // a look at the hub holds for a while
    const Reply r = At{shared, "Ada"}.send("POST", "/__paperboat/hub/presence?hub=lab", json{{"window", "w"}}.dump());
    INFO(r.body);
    REQUIRE(r.status == 200);
    return json::parse(r.body).at("files").get<std::uint32_t>();
  };
  const auto first = stamp();
  std::ofstream(shared.hub / "loops" / "pid.psf") << "saved";
  std::ofstream(shared.hub / "loops" / "pid.psf.tmp") << "on its way";
  std::ofstream(shared.hub / "loops" / ".hidden") << "";
  CHECK(stamp() == first);
  std::ofstream(shared.hub / "loops" / "run.csv") << "0\n";
  CHECK(stamp() != first);
  fs::remove(shared.hub / "loops" / "run.csv");
  CHECK(stamp() == first);
  fs::create_directory(shared.hub / "results");
  CHECK(stamp() != first);
}

TEST_CASE("a file comes back beside a new one of its name, and neither is written over") {
  SharedHub shared;
  const At ada{shared, "Ada"}, ben{shared, "Ben"};
  shared.flow("pid.psf", "the first");
  const std::string id = field(ada.trash("pid.psf"), "id");
  shared.flow("pid.psf", "Ben's new one");
  CHECK(field(ada.restore(id), "path") == "pid (restored).psf");
  CHECK(read_all(shared.hub / "pid.psf") == "Ben's new one");
  CHECK(read_all(shared.hub / "pid (restored).psf") == "the first");
  CHECK(ben.list().empty());
}

TEST_CASE("Delete forever and Empty trash take what is in the hub's Trash and nothing else") {
  SharedHub shared;
  const At ada{shared, "Ada"}, ben{shared, "Ben"};
  for (const char* rel : {"a.psf", "b.psf", "c.psf", "kept.psf"}) shared.flow(rel);
  const std::string a = field(ada.trash("a.psf"), "id");
  field(ada.trash("b.psf"), "id");
  field(ben.trash("c.psf"), "id");
  // no entry named, or none of that name: never the whole trash
  for (const json& body : {json::object(), json{{"id", ""}}, json{{"id", ".."}}, json{{"id", nullptr}}})
    CHECK(ben.post("/delete", body).status == 410);
  CHECK(ada.list().size() == 3);
  CHECK(ben.post("/delete", {{"id", a}}).status == 200);
  CHECK(ada.list().size() == 2);
  CHECK(ada.restore(a).status == 410);
  CHECK(ada.post("/empty", json::object()).status == 200);
  CHECK(ben.list().empty());
  CHECK(fs::is_empty(shared.hub / ".paperboat" / "trash"));
  CHECK(fs::exists(shared.hub / "kept.psf"));
}

TEST_CASE("Delete stays in the hub, out of its hidden folders and node_modules, and never goes through a link") {
  SharedHub shared;
  shared.host();
  const At ada{shared, "Ada"}, host{shared, ""};
  const fs::path outside = shared.root / "outside";
  fs::create_directories(outside);
  std::ofstream(outside / "secret.psf") << "not the hub's";
  for (const char* rel : {".malachite/own.json", ".hidden/x.psf", ".git/config", "node_modules/m/index.js",
                          "rig/node_modules/m/index.js", "real/keep.psf"})
    shared.flow(rel);
  fs::create_directories(shared.hub / ".paperboat" / "history");
  fs::create_directory_symlink(outside, shared.hub / "out");
  fs::create_symlink(outside / "secret.psf", shared.hub / "secret.psf");
  fs::create_directory_symlink(shared.hub / "real", shared.hub / "shortcut");
  const auto before = everything_in(shared.root);
  for (const At& one : {ada, host})
    for (const std::string& path : std::vector<std::string>{"",
                                                            ".",
                                                            "..",
                                                            "/",
                                                            "../outside/secret.psf",
                                                            "real/../../outside/secret.psf",
                                                            (outside / "secret.psf").string(),
                                                            (shared.hub / "real" / "keep.psf").string(),
                                                            ".paperboat",
                                                            ".paperboat/hub.toml",
                                                            ".paperboat/history",
                                                            ".paperboat/trash",
                                                            ".malachite",
                                                            ".malachite/own.json",
                                                            ".hidden/x.psf",
                                                            ".git/config",
                                                            "node_modules",
                                                            "node_modules/m/index.js",
                                                            "rig/node_modules",
                                                            "real\\keep.psf",
                                                            "out/secret.psf",
                                                            "secret.psf",
                                                            "out",
                                                            "shortcut/keep.psf"}) {
      INFO(one.person << ": " << path);
      const Reply r = one.trash(path);
      CHECK(r.status == 403);
      CHECK(r.msg == "simplicial.msg.file-refused");
    }
  CHECK(everything_in(shared.root) == before);

  // a link of the hub's own goes as the link: what it leads to stays
  fs::create_symlink(shared.hub / "real" / "keep.psf", shared.hub / "alias.psf");
  const std::string id = field(ada.trash("alias.psf"), "id");
  CHECK(fs::exists(shared.hub / "real" / "keep.psf"));
  CHECK(field(ada.restore(id), "path") == "alias.psf");
  CHECK(fs::is_symlink(fs::symlink_status(shared.hub / "alias.psf")));
}

TEST_CASE("a guest deletes no package of the hub's own, nor a folder that holds one; the host may") {
  SharedHub shared;
  shared.host();
  const At ada{shared, "Ada"}, host{shared, ""};
  shared.toml(kHead + "[packages]\ntools = { path = \"lab/tools\" }\n");
  for (const char* rel : {"packages/mytools/keep.psf", "lab/tools/keep.psf", "lab/notes.psf", "labels/x.psf"})
    shared.flow(rel);
  fs::create_directories(shared.root / "outside");
  const auto before = everything_in(shared.root);
  for (const char* path : {"packages", "Packages", "packages/mytools", "packages/mytools/keep.psf", "lab", "LAB",
                           "lab/tools", "lab/tools/keep.psf"}) {
    INFO(path);
    const Reply r = ada.trash(path);
    CHECK(r.status == 403);
    CHECK(r.msg == "simplicial.msg.file-refused");
  }
  CHECK(everything_in(shared.root) == before);
  // beside it they may
  field(ada.trash("lab/notes.psf"), "id");
  field(ada.trash("labels"), "id");
  // what the host trashes there, a guest doesn't put back into place
  const std::string id = field(host.trash("lab/tools"), "id");
  CHECK(ada.restore(id).status == 403);
  CHECK_FALSE(fs::exists(shared.hub / "lab" / "tools"));
  CHECK(field(host.restore(id), "path") == "lab/tools");
  // a hub.toml that can't be read: any folder might be one
  shared.toml("[[[");
  shared.flow("free.psf");
  CHECK(ada.trash("free.psf").status == 403);
  CHECK(host.trash("free.psf").status == 200);
}

TEST_CASE("a guest changes nothing in a hub inside the hub, on every route that writes; what is there is read") {
  SharedHub shared;
  shared.host();
  const At ada{shared, "Ada"}, host{shared, ""};
  for (const char* rel : {"lab/Inner/live.psf", "lab/Inner/runs/deep.psf", "lab/beside.psf", "cart/own.psf"})
    shared.flow(rel);
  shared.inner("lab/Inner");
  shared.inner("cart");
  fs::create_directory_symlink(shared.hub / "lab" / "Inner", shared.hub / "shortcut");
  const Closed closed(shared.hub / "closed");
  for (const std::string in : {"lab/Inner/", "lab/Inner/runs/", "lab/./Inner/", "lab/x/../Inner/", "shortcut/"}) {
    INFO(in);
    CHECK(shared.write(in + "write.psf").status == 403);
    CHECK(shared.live("join", in + "live.psf").status == 403);
    CHECK(shared.live("steps", in + "live.psf").status == 403);
  }
  CHECK(shared.read("lab/Inner/live.psf").status == 200);
  // an example is copied into no hub, and a package made in none
  CHECK(ask(shared.port, "POST", "/__paperboat/example/copy?id=simplicial/cart").status == 403);
  CHECK_FALSE(fs::exists(shared.hub / "cart" / "cart"));
  // nor is one taken away, by itself or with the folder it is in, or put back
  for (const char* path : {"lab/Inner", "lab/Inner/live.psf", "lab/Inner/runs", "lab"}) {
    INFO(path);
    const Reply r = ada.trash(path);
    CHECK(r.status == 403);
    CHECK(r.msg == "simplicial.msg.file-refused");
  }
  const std::string id = field(host.trash("lab/Inner"), "id");
  CHECK(ada.restore(id).status == 403);
  CHECK_FALSE(fs::exists(shared.hub / "lab" / "Inner"));
  CHECK(field(host.restore(id), "path") == "lab/Inner");
  // beside it all is theirs, whatever else in the hub can't be looked into
  CHECK(shared.write("lab/write.psf").status == 200);
  CHECK(shared.live("join", "lab/beside.psf").status == 200);
  shared.flow("free/kept.psf");
  field(ada.trash("lab/beside.psf"), "id");
  field(ada.trash("free"), "id");
  CHECK(host.trash("lab").status == 200);  // the host may

  shared.flow("subs/tank.pss");
  const std::string made = json{{"name", "mine"}, {"files", {"subs/tank.pss"}}}.dump();
  shared.inner("packages");
  CHECK(ask(shared.port, "POST", "/__paperboat/package/make", made).status == 403);
  fs::remove_all(shared.hub / "packages");
  CHECK(ask(shared.port, "POST", "/__paperboat/package/make", made).status == 200);
}

TEST_CASE("a guest's drop adds where they may write, and nowhere else, and never over what is there") {
  SharedHub shared;
  for (const char* rel :
       {"free/there.psf", "customtools/mytools/live.psf", "packages/mytools/live.psf", "lab/Inner/live.psf"})
    shared.flow(rel);
  shared.inner("lab/Inner");
  shared.toml(kHead + "[packages]\nx = { path = \"customtools/mytools\" }\n");
  const fs::path outside = shared.root / "outside";
  fs::create_directories(outside);
  fs::create_directory_symlink(outside, shared.hub / "out");
  // a file in one part, or a folder
  const auto add = [&](const std::string& rel, const std::string& more = "id=0123456789abcdef&at=0&size=2") {
    return ask(shared.port, "POST", shared.at + "add?hub=lab&path=" + rel + "&" + more, "hi");
  };
  const auto before = everything_in(shared.root);
  for (const std::string rel : {"customtools/mytools/x.txt", "customtools/mytools/new/x.txt", "packages/mytools/x.txt",
                                "lab/Inner/x.txt", ".paperboat/x.txt", ".git/hooks/x", "out/x.txt", "../x.txt"}) {
    INFO(rel);
    for (const int status : {add(rel).status, add(rel, "dir=1").status}) CHECK((status == 400 || status == 403));
  }
  CHECK(add("free/there.psf").status == 412);
  CHECK(add("free", "dir=1").status == 412);
  // a dot file of theirs is refused by its name
  const Reply dot = add("free/.gitignore");
  CHECK(dot.status == 403);
  CHECK(dot.msg == "simplicial.msg.drop-name");
  CHECK(everything_in(shared.root) == before);
  // beside them it is theirs
  CHECK(add("free/new.txt").status == 200);
  CHECK(add("free/parts", "dir=1").status == 200);
  CHECK(fs::is_regular_file(shared.hub / "free" / "new.txt"));
  CHECK(fs::is_directory(shared.hub / "free" / "parts"));
}

TEST_CASE("a drop never reaches what Git or Paperboat or Simplicial keep through a link") {
  SharedHub shared;
  shared.host();
  const At ada{shared, "Ada"}, host{shared, ""};
  const std::string id = "0123456789abcdef", half = ".pb-drop-" + id + ".part";
  for (const std::string kept : {".git", ".paperboat", ".simplicial"}) {
    const std::string via = "to-" + kept.substr(1);
    const fs::path inside = shared.hub / kept / "in";
    fs::create_directories(inside);
    std::ofstream(inside / "theirs") << "kept";
    fs::create_directory_symlink(fs::path(kept) / "in", shared.hub / via);
    for (const At& one : {ada, host}) {
      INFO(one.person << ": " << kept);
      const auto add = [&](const std::string& rel, const std::string& more, const std::string& bytes = "") {
        return one.send("POST", "/__paperboat/hub/add?hub=lab&path=" + rel + "&" + more, bytes).status;
      };
      const std::string first = "id=" + id + "&at=0&size=6", last = "id=" + id + "&at=3&size=6";
      CHECK(add(via + "/more", "dir=1") == 403);
      CHECK(add(via + "/a", first, "abc") == 403);
      // nor at the last part, where the folder the first one went into has become such a link
      fs::create_directories(shared.hub / "box");
      CHECK(add("box/a", first, "abc") == 200);
      fs::rename(shared.hub / "box" / half, inside / half);
      fs::remove(shared.hub / "box");
      fs::create_directory_symlink(fs::path(kept) / "in", shared.hub / "box");
      CHECK(add("box/a", last, "def") == 403);
      CHECK_FALSE(fs::exists(inside / "a"));
      CHECK(read_all(inside / half) == "abc");
      fs::remove(inside / half);
      fs::remove(shared.hub / "box");
      // and the drop's Undo, which is the trash, takes nothing from there
      CHECK(one.trash(via + "/theirs").status == 403);
      CHECK(read_all(inside / "theirs") == "kept");
      CHECK_FALSE(fs::exists(inside / "more"));
    }
  }
  // a symlink already holding the dropped name is treated as taken (412) wherever it leads, never written through
  const fs::path outside = shared.root / "outside";
  fs::create_directories(outside);
  std::ofstream(outside / "target.txt") << "out";
  std::ofstream(shared.hub / "inside.txt") << "in";
  std::ofstream(shared.hub / ".git" / "target.txt") << "git";
  fs::create_symlink(outside / "target.txt", shared.hub / "link-out.txt");
  fs::create_symlink(shared.hub / "missing.txt", shared.hub / "link-dangling.txt");
  fs::create_symlink(shared.hub / "inside.txt", shared.hub / "link-in.txt");
  fs::create_symlink(shared.hub / ".git" / "target.txt", shared.hub / "link-git.txt");
  for (const std::string link : {"link-out.txt", "link-dangling.txt", "link-in.txt", "link-git.txt"}) {
    INFO(link);
    CHECK(host.send("POST", "/__paperboat/hub/add?hub=lab&path=" + link + "&dir=1").status == 412);
    CHECK(host.send("POST", "/__paperboat/hub/add?hub=lab&path=" + link + "&id=" + id + "&at=0&size=3", "new").status ==
          412);
  }
  CHECK(read_all(outside / "target.txt") == "out");
  CHECK_FALSE(fs::exists(shared.hub / "missing.txt"));
  CHECK(read_all(shared.hub / "inside.txt") == "in");
  CHECK(read_all(shared.hub / ".git" / "target.txt") == "git");
}

TEST_CASE("Restore writes only where Files shows files, whatever an entry of the trash says") {
  SharedHub shared;
  shared.host();
  const At ada{shared, "Ada"}, host{shared, ""};
  const fs::path trash = shared.hub / ".paperboat" / "trash", outside = shared.root / "outside";
  fs::create_directories(outside);
  fs::create_directory_symlink(outside, shared.hub / "out");
  fs::create_directories(shared.hub / "real");
  fs::create_directory_symlink(shared.hub / "real", shared.hub / "shortcut");
  const std::vector<std::string> bad = {
      ".paperboat/hub.toml", ".paperboat/people.json", ".malachite/x.json", ".git/config",
      "node_modules/x.js",   "../outside/x.psf",       "out/x.psf",         ".paperboat/views/../people.json",
      "shortcut/x.psf"};
  for (std::size_t i = 0; i < bad.size(); ++i) entry(trash, "bad-" + std::to_string(i), "x", kLongAgo);
  for (std::size_t i = 0; i < bad.size(); ++i)
    std::ofstream(trash / ("bad-" + std::to_string(i)) / "trashed.json")
        << json{{"path", bad[i]}, {"stored", "x"}, {"kind", "file"}, {"time", kLongAgo}, {"actor", "Julix"}};
  entry(trash, "fine", "fine.psf", kLongAgo);
  const auto before = everything_in(shared.root);
  for (const At& one : {ada, host}) {
    for (std::size_t i = 0; i < bad.size(); ++i) {
      INFO(one.person << ": " << bad[i]);
      CHECK(one.restore("bad-" + std::to_string(i)).status == 403);
      // nor to such a place by name
      CHECK(one.post("/restore", {{"id", "fine"}, {"to", bad[i]}}).status == 403);
    }
  }
  CHECK(ada.post("/restore", {{"id", "fine"}, {"to", "packages/fine.psf"}}).status == 403);
  CHECK(everything_in(shared.root) == before);
  // a view Malachite trashed goes back among the hub's views, and only there
  entry(trash, "view", ".paperboat/views/runs.toml", kLongAgo);
  CHECK(ada.post("/restore", {{"id", "view"}, {"to", ".paperboat/views/other.toml"}}).status == 403);
  CHECK(field(ada.restore("view"), "path") == ".paperboat/views/runs.toml");
  CHECK(field(ada.post("/restore", {{"id", "fine"}, {"to", "new/place.psf"}}), "path") == "new/place.psf");
}

TEST_CASE("the trash is only that of the folder or hub that is open, for its page alone, and an example has none") {
  SharedHub shared;
  shared.host();
  const At ada{shared, "Ada"}, host{shared, ""};
  const fs::path plain = fs::weakly_canonical(shared.root) / "plain",
                 other = fs::weakly_canonical(shared.root) / "other";
  for (const fs::path& dir : {plain, other}) {
    fs::create_directories(dir / "sub");
    std::ofstream(dir / "x.psf") << kFlow;
    std::ofstream(dir / "sub" / "y.psf") << kFlow;
  }
  shared.flow("x.psf");
  const At in_plain{shared, "", "?folder=" + plain.string()}, in_other{shared, "", "?folder=" + other.string()};
  // the hub is open: no folder is, nor for a guest, who names no folder at all
  CHECK(in_plain.trash("x.psf").status == 403);
  CHECK(host.send("GET", "/__paperboat/hub/trash?folder=" + plain.string()).status == 403);
  CHECK(At{shared, "Ada", "?folder=" + shared.hub.string()}.trash("x.psf").status == 403);
  CHECK(At{shared, "Ada", "?hub=other"}.trash("x.psf").status == 403);
  // not by a GET, nor from another page
  CHECK(ask(shared.port, "GET", "/__paperboat/hub/trash/empty?hub=lab").status == 405);
  CHECK(ask(shared.port, "POST", "/__paperboat/hub/trash/more?hub=lab", "{}").status == 404);
  CHECK(ask(shared.port, "POST", "/__paperboat/hub/trash?hub=lab", "[]").status == 400);
  CHECK(fs::exists(shared.hub / "x.psf"));

  const auto open = [&](const fs::path& folder) {
    REQUIRE(host.send("POST", "/__paperboat/workspace", json{{"folder", folder.string()}}.dump()).status == 200);
  };
  open(plain);
  CHECK(in_other.trash("x.psf").status == 403);
  CHECK(At{shared, "", "?folder=" + (plain / "sub").string()}.trash("y.psf").status == 403);
  CHECK(host.trash("x.psf").status == 403);  // the hub is closed now
  const std::string id = field(in_plain.trash("x.psf"), "id");
  CHECK(fs::exists(plain / ".simplicial" / "trash" / id / "x.psf"));
  CHECK_FALSE(fs::exists(plain / ".paperboat"));
  CHECK(in_plain.trash(".simplicial").status == 403);
  CHECK(field(in_plain.restore(id), "path") == "x.psf");
  CHECK(fs::exists(other / "x.psf"));

  // an example is read-only
  const fs::path around = fs::weakly_canonical(shared.root) / "around", cart = around / "examples" / "group" / "cart";
  fs::create_directories(cart);
  std::ofstream(cart / "cart.psf") << kFlow;
  open(cart);
  const At in_example{shared, "", "?folder=" + cart.string()};
  const Reply refused = in_example.trash("cart.psf");
  CHECK(refused.status == 403);
  CHECK(refused.msg == "simplicial.msg.example-read-only");
  CHECK(in_example.list().empty());
  open(around);  // nor from a folder around it
  CHECK(At{shared, "", "?folder=" + around.string()}.trash("examples/group/cart/cart.psf").status == 403);
  CHECK(fs::exists(cart / "cart.psf"));
}

TEST_CASE("what the trash has kept longer than it keeps things goes as the folder or hub opens") {
  SharedHub shared;
  shared.host();
  const At host{shared, ""};
  const fs::path plain = fs::weakly_canonical(shared.root) / "plain";
  const auto open = [&](const json& what) {
    const Reply r = host.send("POST", "/__paperboat/workspace", what.dump());
    INFO(r.body);
    REQUIRE(r.status == 200);
  };
  const auto keep = [&](const std::string& where) {
    const Reply r = host.send("GET", "/__paperboat/hub/trash" + where);
    REQUIRE(r.status == 200);
    return json::parse(r.body)["keep"];
  };
  fs::create_directories(plain);
  entry(plain / ".simplicial" / "trash", "old", "old.psf", kLongAgo);
  open({{"folder", plain.string()}});
  CHECK_FALSE(fs::exists(plain / ".simplicial" / "trash" / "old"));
  CHECK(keep("?folder=" + plain.string()) == 30ll * 24 * 3600 * 1000);
  // a hub that says nothing keeps everything; one that says 90 days doesn't
  const fs::path trash = shared.hub / ".paperboat" / "trash";
  entry(trash, "old", "old.psf", kLongAgo);
  open({{"hub", "lab"}});
  CHECK(fs::exists(trash / "old"));
  CHECK(keep("?hub=lab").is_null());
  shared.toml(kHead + "keep = \"90d\"\n");
  entry(trash, "new", "new.psf", "2999-01-01T00:00:00.000Z");
  open({{"hub", "lab"}});
  CHECK_FALSE(fs::exists(trash / "old"));
  CHECK(fs::exists(trash / "new"));
  CHECK(keep("?hub=lab") == 90ll * 24 * 3600 * 1000);
}

TEST_CASE(
    "a flow that somebody else has open stays theirs under the trash, writes nothing, and goes on when it is back") {
  SharedHub shared;
  shared.host();
  const At ada{shared, "Ada"}, ben{shared, "Ben"}, host{shared, ""};
  shared.flow("loops/pid.psf");
  const fs::path file = shared.hub / "loops" / "pid.psf";
  const std::string flow = "loops/pid.psf";
  const json joined = json::parse(ada.live(flow, {{"route", "join"}, {"window", "a"}}).body);
  const json was = json::parse(joined["text"].get<std::string>());
  json now = was;
  now["flow"]["nodes"] = json::array({{{"id", "gain-1"}, {"type", "gain"}}});
  const auto send = [&](const At& one) {
    return one.live(flow, {{"route", "steps"},
                           {"window", "a"},
                           {"session", joined["session"]},
                           {"epoch", 1},
                           {"version", 0},
                           {"batch", "b1"},
                           {"steps", {{{"before", was}, {"after", now}}}}});
  };
  CHECK(ada.away(flow, "a").is_null());
  CHECK(host.away(flow, "h").is_null());

  const std::string id = field(ben.trash("loops"), "id");  // its folder, with it
  CHECK(send(ada).status == 410);
  CHECK(ada.live(flow, {{"route", "here"}, {"window", "a"}, {"session", joined["session"]}}).status == 410);
  CHECK_FALSE(fs::exists(file));
  // each window that has it open is told, the host's too, which edits it alone
  CHECK(ada.away(flow, "a") == json{{"trash", id}});
  CHECK(host.away(flow, "h") == json{{"trash", id}});
  CHECK(ben.away("other.psf", "b").is_null());

  field(ada.restore(id), "path");
  CHECK(ada.away(flow, "a").is_null());
  CHECK(host.away(flow, "h").is_null());
  CHECK(send(ada).status == 200);  // what they had drawn meanwhile
  CHECK(json::parse(read_all(file))["flow"]["nodes"].size() == 1);

  // another flow under its name is another flow: nothing of the first is written into it
  const std::string again = field(ben.trash(flow), "id");
  CHECK(ada.away(flow, "a") == json{{"trash", again}});
  CHECK(shared.write("loops%2Fpid.psf").status == 200);
  CHECK(ada.live(flow, {{"route", "here"}, {"window", "a"}, {"session", joined["session"]}}).status == 412);
  CHECK(read_all(file) == kFlow);

  // nor when another server took the first away and another program made the second
  const json after = json::parse(ada.live(flow, {{"route", "join"}, {"window", "a"}}).body);
  const json here = {{"route", "here"}, {"window", "a"}, {"session", after["session"]}};
  field(host.trash(flow), "id");
  CHECK(ada.live(flow, here).status == 410);
  shared.flow(flow, with_block(json::parse(kFlow), "other").dump());
  CHECK(ada.live(flow, here).status == 412);
}

TEST_CASE("a window finds its flow in the trash whoever put it there, and under the name it came back with") {
  SharedHub shared;
  const At ada{shared, "Ada"}, ben{shared, "Ben"};
  const fs::path trash = shared.hub / ".paperboat" / "trash";
  shared.flow("pid.psf", "the first");
  CHECK(ada.away("pid.psf", "a").is_null());
  // an older entry of that name isn't it, one that Malachite makes now is
  entry(trash, "2000-older", "pid.psf", kLongAgo);
  entry(trash, "2001-malachite", "pid.psf", kLongAgo);
  fs::rename(shared.hub / "pid.psf", trash / "2001-malachite" / "pid.psf");
  CHECK(ada.away("pid.psf", "a") == json{{"trash", "2001-malachite"}});
  // it comes back beside a newcomer
  shared.flow("other.psf");
  CHECK(field(ben.post("/restore", {{"id", "2001-malachite"}, {"to", "other.psf"}}), "path") == "other (restored).psf");
  CHECK(ada.away("pid.psf", "a") == json{{"moved", "other (restored).psf"}});

  // changed and trashed before it was seen again: the entry made since is the one, not an older one of its name
  shared.flow("valve.psf", "the valve");
  entry(trash, "2002-older", "valve.psf", kLongAgo);
  CHECK(ada.away("valve.psf", "a").is_null());
  shared.flow("valve.psf", "the valve, changed");
  entry(trash, "2003-julix", "valve.psf", "2999-01-01T00:00:00.000Z");
  fs::rename(shared.hub / "valve.psf", trash / "2003-julix" / "valve.psf");
  CHECK(ada.away("valve.psf", "a") == json{{"trash", "2003-julix"}});

  // deleted by another program: nothing has it, and an older one of its name is never offered for it
  shared.flow("tank.psf", "the tank");
  entry(trash, "2002-tank", "tank.psf", kLongAgo);
  CHECK(ada.away("tank.psf", "a").is_null());
  fs::remove(shared.hub / "tank.psf");
  json said;
  for (int i = 0; i < 5 && said.is_null(); ++i) said = ada.away("tank.psf", "a");
  CHECK(said == json{{"lost", true}});
}

namespace {

// A page's requests to the results service: the host's page's, or that of a guest.
struct Results {
  const SharedHub& shared;
  std::string person;
  Reply ask(const std::string& method, const std::string& route, const json& body = nullptr,
            const std::string& hub = "lab") const {
    std::string who = headers_of(person) + "Paperboat-Pbr: 0\r\n";
    if (const auto at = who.find("Hub-Id: lab"); at != std::string::npos) who.replace(at + 8, 3, hub);
    return ::ask(person.empty() ? shared.host_port : shared.port, method, "/__paperboat/pbr/" + route,
                 body.is_null() ? "" : body.dump(), who);
  }
  int title(const std::string& path) const {
    return ask("PATCH", "file?path=" + path, {{"app", "simplicial"}, {"title", person + " was here"}}).status;
  }
  // a file begun, and ended with nothing in it
  int write(const std::string& path) const {
    const Reply made = ask("POST", "write",
                           {{"kind", "results"}, {"path", path}, {"manifest", {{"origin", {{"app", "simplicial"}}}}}});
    if (made.status != 200) return made.status;
    return ask("POST", "write/" + json::parse(made.body).at("id").get<std::string>() + "/finish", json::object())
        .status;
  }
};

}  // namespace

TEST_CASE("without Paperboat's results service the page is told why, and what isn't its own is refused before that") {
  SharedHub shared;
  shared.host();
  const Results host{shared, ""}, ada{shared, "Ada"};
  const Reply none = host.ask("GET", "head?path=a.pbr");
  CHECK(none.status == 502);
  CHECK(json::parse(none.body).at("error").at("message").get<std::string>().find("paperboatd") != std::string::npos);
  CHECK(host.ask("GET", "roots").status == 403);  // which folders the service has is not the page's to ask
  CHECK(host.ask("GET", "").status == 404);
  CHECK(ada.ask("GET", "head?path=a.pbr", nullptr, "other").status == 403);  // a hub this server doesn't have open
  CHECK(ask(shared.host_port, "GET", "/__paperboat/pbr/head?path=a.pbr", "", "Origin: http://example.com\r\n").status ==
        403);
}

TEST_CASE("the page reads and writes results files by Paperboat's service, in the folder that is open alone") {
  SharedHub shared;
  shared.service();
  shared.host();
  const Results host{shared, ""};
  const fs::path plain = fs::weakly_canonical(shared.root) / "plain",
                 around = fs::weakly_canonical(shared.root) / "around";
  results_at(shared.hub / "runs" / "a.pbr", 100000);
  results_at(plain / "b.pbr");
  results_at(around / "examples" / "group" / "cart" / "c.pbr");
  results_at(around / "d.pbr");

  CHECK(json::parse(host.ask("GET", "head?path=runs/a.pbr").body).at("kind") == "results");
  // more than one piece of the answer, whole
  const std::string rows = host.ask("GET", "results/rows?path=runs/a.pbr&table=main&as=csv").body;
  CHECK(std::ranges::count(rows, '\n') == 100001);
  CHECK(rows.ends_with("49999.5,33333\n"));
  CHECK(host.title("runs/a.pbr") == 200);
  CHECK(host.write("runs/new.pbr") == 200);
  CHECK(fs::exists(shared.hub / "runs" / "new.pbr"));
  // no other folder's, however it is asked for
  CHECK(host.ask("GET", "head?path=b.pbr").status == 404);
  CHECK(host.ask("GET", "head?root=" + plain.string() + "&path=b.pbr").status == 404);
  CHECK(host.ask("GET", "head?path=../plain/b.pbr").status == 400);
  // and a write is the page's own, with its header
  CHECK(ask(shared.host_port, "PATCH", "/__paperboat/pbr/file?path=runs/a.pbr", R"({"app":"x","title":"y"})", "")
            .status == 403);

  const auto open = [&](const fs::path& folder) {
    REQUIRE(
        ask(shared.host_port, "POST", "/__paperboat/workspace", json{{"folder", folder.string()}}.dump(), "").status ==
        200);
  };
  open(plain);
  CHECK(host.ask("GET", "head?path=b.pbr").status == 200);
  CHECK(host.title("b.pbr") == 200);
  CHECK(host.ask("GET", "head?path=runs/a.pbr").status == 404);
  // an example is read, never written, nor from a folder around it
  open(around / "examples" / "group" / "cart");
  CHECK(host.ask("GET", "head?path=c.pbr").status == 200);
  CHECK(host.title("c.pbr") == 403);
  CHECK(host.write("new.pbr") == 403);
  open(around);
  CHECK(host.title("d.pbr") == 200);
  CHECK(host.title("examples/group/cart/c.pbr") == 403);
}

TEST_CASE("a guest reads the hub's results files and writes them where they may write a flow, under their own name") {
  SharedHub shared;
  shared.service();
  shared.host();
  const Results ada{shared, "Ada"}, host{shared, ""};
  results_at(shared.hub / "runs" / "a.pbr");
  results_at(shared.hub / "packages" / "rig" / "p.pbr");
  CHECK(ada.ask("GET", "head?path=runs/a.pbr").status == 200);
  CHECK(ada.title("runs/a.pbr") == 200);
  const json marks = json::parse(ada.ask("GET", "manifest?path=runs/a.pbr").body).at("edit");
  CHECK(marks.at(0).at("by").get<std::string>().starts_with("Ada@"));
  CHECK(ada.write("runs/ada.pbr") == 200);

  CHECK(ada.ask("GET", "head?path=packages/rig/p.pbr").status == 200);
  CHECK(ada.title("packages/rig/p.pbr") == 403);
  CHECK(ada.write("packages/rig/new.pbr") == 403);
  CHECK(host.title("packages/rig/p.pbr") == 200);  // the host may
  for (const auto& form : forms()) {
    INFO(form.name);
    shared.toml(kHead + form.toml);
    for (const auto& folder : form.folders) {
      INFO(folder);
      results_at(shared.hub / folder / "a.pbr");
      const std::string in_url = folder == "tools12/has#hash" ? "tools12/has%23hash" : folder;
      CHECK(ada.ask("GET", "head?path=" + in_url + "/a.pbr").status == 200);
      CHECK(ada.title(in_url + "/a.pbr") == 403);
      CHECK(ada.write(folder + "/new.pbr") == 403);
    }
    CHECK(ada.title("runs/a.pbr") == 200);
  }
  // any folder might be a package's: read, and written nowhere
  shared.toml("[packages\n");
  CHECK(ada.ask("GET", "head?path=runs/a.pbr").status == 200);
  CHECK(ada.title("runs/a.pbr") == 403);
  CHECK(ada.write("runs/more.pbr") == 403);
  shared.toml(kHead + "[packages]\nall = { path = \".\" }\n");  // the hub itself is none
  CHECK(ada.title("runs/a.pbr") == 200);
  // nothing hidden, and none of the host's kept runs
  results_at(shared.hub / ".paperboat" / "h.pbr");
  CHECK(ada.ask("GET", "head?path=.paperboat/h.pbr").status == 400);
  CHECK(ada.ask("GET", "find?root=spool:simplicial").body == ada.ask("GET", "find").body);
}

TEST_CASE(
    "a guest writes no results file in a hub inside the hub, and a folder that can't be read closes only itself") {
  SharedHub shared;
  shared.service();
  shared.host();
  const Results ada{shared, "Ada"}, host{shared, ""};
  for (const char* file : {"runs/a.pbr", "lab/Inner/i.pbr", "lab/Inner/runs/j.pbr"}) results_at(shared.hub / file);
  shared.inner("lab/Inner");
  const Closed closed(shared.hub / "closed");
  for (const std::string in : {"lab/Inner/", "lab/Inner/runs/"}) {
    INFO(in);
    const std::string file = in + (in.ends_with("runs/") ? "j.pbr" : "i.pbr");
    CHECK(ada.ask("GET", "head?path=" + file).status == 200);
    CHECK(ada.title(file) == 403);
    CHECK(ada.write(in + "new.pbr") == 403);
    CHECK(host.title(file) == 200);  // the host may
  }
  CHECK(ada.title("runs/a.pbr") == 200);
  CHECK(ada.write("runs/ada.pbr") == 200);
  CHECK(ada.write("lab/beside.pbr") == 200);
  CHECK(ada.write("closed/new.pbr") >= 400);
}

// A page's socket at `target` of the server on `port`: what it heard and how it was closed.
struct Socket {
  std::mutex mutex;
  std::condition_variable changed;
  std::string heard;
  int closed = 0;  // its close code
  ix::WebSocket ws;

  Socket(int port, const std::string& target, const ix::WebSocketHttpHeaders& headers = {}) {
    ws.setUrl("ws://127.0.0.1:" + std::to_string(port) + target);
    ws.setExtraHeaders(headers);
    ws.disableAutomaticReconnection();
    ws.setOnMessageCallback([this](const ix::WebSocketMessagePtr& m) {
      std::lock_guard lock(mutex);
      if (m->type == ix::WebSocketMessageType::Message) heard += m->str;
      if (m->type == ix::WebSocketMessageType::Close) closed = m->closeInfo.code;
      if (m->type == ix::WebSocketMessageType::Error) closed = -1;
      changed.notify_all();
    });
    ws.start();
  }
  ~Socket() { ws.stop(); }
  bool hears(const std::string& text) {
    std::unique_lock lock(mutex);
    return changed.wait_for(lock, std::chrono::seconds(10), [&] { return heard.find(text) != std::string::npos; });
  }
  int close_code() {
    std::unique_lock lock(mutex);
    changed.wait_for(lock, std::chrono::seconds(10), [&] { return closed != 0; });
    return closed;
  }
};

TEST_CASE("the results service's events come to a page over a socket, never a request that is held") {
  SharedHub shared;
  shared.service();
  shared.host();
  results_at(shared.hub / "runs" / "a.pbr");
  const std::string events = "/__paperboat/pbr/events?dir=runs";
  const ix::WebSocketHttpHeaders ada = {{"X-Paperboat-Gateway", "guest-token"},
                                        {"X-Paperboat-Hub-Id", "lab"},
                                        {"X-Paperboat-Session-Id", "s1"},
                                        {"X-Paperboat-Person-Id", "p1"},
                                        {"X-Paperboat-Person-Name", "Ada"}};
  // a plain request would hold one of the few connections a browser has to the hub's address
  CHECK(ask(shared.port, "GET", events).status == 426);
  CHECK(ask(shared.host_port, "GET", events, "", "").status == 426);
  Socket guest(shared.port, events, ada), host(shared.host_port, events);
  REQUIRE(guest.hears(":\n\n"));
  REQUIRE(host.hears(":\n\n"));
  results_at(shared.hub / "runs" / "b.pbr");
  CHECK(guest.hears("b.pbr"));
  CHECK(host.hears("b.pbr"));
  // who may not ask by a request may not by a socket: another site's page, and a guest who isn't signed in
  CHECK(Socket(shared.host_port, events, {{"Origin", "http://elsewhere.example"}}).close_code() == 4403);
  CHECK(Socket(shared.port, events).close_code() == 4403);
}

TEST_CASE("the host's live settings come to a page over a socket, and a guest's page gets none") {
  SharedHub shared;
  shared.host();
  const std::string settings = "/__paperboat/settings/events";
  // a plain request would hold one of the few connections a browser has to the hub's address
  CHECK(ask(shared.host_port, "GET", settings, "", "").status == 426);
  Socket host(shared.host_port, settings);
  CHECK(host.hears("data: {"));
  CHECK(Socket(shared.host_port, settings, {{"Origin", "http://elsewhere.example"}}).close_code() == 4403);
  // a guest's settings are their browser's
  const ix::WebSocketHttpHeaders ada = {{"X-Paperboat-Gateway", "guest-token"},
                                        {"X-Paperboat-Hub-Id", "lab"},
                                        {"X-Paperboat-Session-Id", "s1"},
                                        {"X-Paperboat-Person-Id", "p1"},
                                        {"X-Paperboat-Person-Name", "Ada"}};
  CHECK(Socket(shared.port, settings, ada).close_code() == 4403);
}

TEST_CASE("a window stays with its sign-in, whoever the share calls that") {
  SharedHub shared;
  std::ofstream(shared.hub / "motor.psf") << kFlow;
  // The host's own window is one sign-in of the share's: "Host" until their link makes them a person of the hub
  const auto as = [](const std::string& session, const std::string& person, const std::string& name) {
    return "X-Paperboat-Gateway: guest-token\r\nX-Paperboat-Hub-Id: lab\r\nX-Paperboat-Hub-Name: Lab\r\n"
           "X-Paperboat-Session-Id: " +
           session + "\r\nX-Paperboat-Person-Id: " + person + "\r\nX-Paperboat-Person-Name: " + name + "\r\n";
  };
  const std::string before = as("door", "host", "Host"), after = as("door", "p7", "Ada"), other = as("s2", "p2", "Bo");
  const auto live = [&](const std::string& who, json body) {
    body["window"] = "w";
    return ask(shared.port, "POST", shared.at + "live?hub=lab&path=motor.psf", body.dump(), who);
  };
  const auto present = [&](const std::string& who) {
    return ask(shared.port, "POST", "/__paperboat/hub/presence?hub=lab",
               json{{"window", "w"}, {"flow", "motor.psf"}}.dump(), who);
  };
  const Reply joined = live(before, {{"route", "join"}});
  REQUIRE(joined.status == 200);
  const json here = {{"route", "here"}, {"session", json::parse(joined.body)["session"]}};
  CHECK(live(other, here).status == 403);
  CHECK(live(after, here).status == 200);
  const Reply told = present(after);
  REQUIRE(told.status == 200);
  const json people = json::parse(told.body)["participants"];
  REQUIRE(people.size() == 1);
  CHECK(people[0]["name"] == "Ada");
  CHECK(present(other).status == 403);
  // no sign-in id is no sign-in: a guest without the header has nothing of somebody else's window
  const std::string unnamed =
      "X-Paperboat-Gateway: guest-token\r\nX-Paperboat-Hub-Id: lab\r\nX-Paperboat-Person-Id: p9\r\n";
  CHECK(present(unnamed).status == 403);
}

#endif
