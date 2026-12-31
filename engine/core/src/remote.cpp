// Julia and Python stations out of process: the Remote adapters, the lease and the runtime's
// socket (remote.hpp). The client half of paperboat-control/0 and paperboat-runtime/0 is Articula's
// (articula/server/src/omc.cpp), not paperboat's RuntimeClient:
// ponytail: copied, not linked; link paperboat::runtime once this engine's CMake project stops being
// called `paperboat` too (its paperboat_warnings and PAPERBOAT_* options collide with the platform's).

#include "paperboat/core/remote.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <mutex>
#include <optional>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include <toml++/toml.hpp>

#include "paperboat/core/examples.hpp"
#include "paperboat/core/server.hpp"
#include "paperboat/core/station_manager.hpp"
#include "paperboat/toolkit/descriptor.hpp"
#include "paperboat/toolkit/model.hpp"
#include "paperboat/toolkit/platform.hpp"
#include "paperboat/toolkit/plugin.hpp"
#include "paperboat/toolkit/station.hpp"
#include "paperboat/toolkit/variables.hpp"

#ifndef _WIN32
#include <fcntl.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace paperboat::core {
namespace {

namespace fs = std::filesystem;
namespace tk = toolkit;
using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;

// --- definitions ---------------------------------------------------------------------------

// A definition keeps the order its file gave (a Python dict's params): nlohmann::json would sort the keys.
using Def = nlohmann::ordered_json;

std::string where(const std::string& name, const std::string& field) { return name + ": " + field; }

// A port: "u", or {id, type?, unit?, dimension?, components?, broadcast?, matrix?, pin?}.
tk::PortDef port_from_json(const std::string& at, const Def& item) {
  tk::PortDef port;
  if (item.is_string()) {
    port.id = item.get<std::string>();
    return port;
  }
  if (!item.is_object() || !item.contains("id")) throw std::invalid_argument(at + ": a port is a name or {id, ...}");
  port.id = item.value("id", "");
  port.type = item.value("type", "signal");
  port.unit = item.value("unit", "");
  if (item.contains("dimension") && item["dimension"].is_number())
    port.dimension = item["dimension"].get<std::size_t>();
  if (item.contains("components"))
    for (const auto& c : item["components"])
      port.components.push_back(c.is_string() ? tk::VectorComponent{c.get<std::string>(), ""}
                                              : tk::VectorComponent{c.value("id", ""), c.value("unit", "")});
  port.broadcast = item.value("broadcast", false);
  port.matrix = item.value("matrix", false);
  port.pin = item.value("pin", "");
  return port;
}

std::vector<tk::PortDef> ports_from_json(const std::string& at, const Def& list) {
  std::vector<tk::PortDef> out;
  if (list.is_null()) return out;
  if (!list.is_array()) throw std::invalid_argument(at + ": a list of ports");
  for (const auto& item : list) out.push_back(port_from_json(at, item));
  return out;
}

// A param from its default alone (a number, true/false, text) or from {default, type?, options?, unit?}.
tk::ParamDef param_from(const std::string& at, std::string id, const Def& spec) {
  tk::ParamDef param;
  param.id = std::move(id);
  const Def& value = spec.is_object() ? spec.value("default", Def()) : spec;
  if (value.is_boolean()) {
    param.type = "boolean";
    param.default_value = value.get<bool>() ? 1.0 : 0.0;
  } else if (value.is_number()) {
    param.default_value = value.get<double>();
  } else if (value.is_string()) {
    param.type = "text";
    param.default_text = value.get<std::string>();
  } else if (!value.is_null()) {
    throw std::invalid_argument(at + " " + param.id + ": a default is a number, true/false or text");
  }
  if (spec.is_object()) {
    param.type = spec.value("type", param.type);
    param.unit = spec.value("unit", "");
    if (spec.contains("options")) param.options = spec["options"].get<std::vector<std::string>>();
    if (!param.is_number() && param.default_text.empty() && param.type == "enum" && !param.options.empty())
      param.default_text = param.options.front();
  }
  return param;
}

// Params: {id: default, ...} (Python keeps its order), [[id, default], ...] or [{id, default, ...}, ...].
std::vector<tk::ParamDef> params_from_json(const std::string& at, const Def& list) {
  std::vector<tk::ParamDef> out;
  if (list.is_null()) return out;
  if (list.is_object()) {
    for (const auto& [id, spec] : list.items()) out.push_back(param_from(at, id, spec));
    return out;
  }
  if (!list.is_array())
    throw std::invalid_argument(at + ": {id: default}, or a list of [id, default] or {id, default}");
  for (const auto& item : list) {
    if (item.is_array() && item.size() == 2 && item[0].is_string())
      out.push_back(param_from(at, item[0].get<std::string>(), item[1]));
    else if (item.is_object() && item.contains("id"))
      out.push_back(param_from(at, item["id"].get<std::string>(), item));
    else throw std::invalid_argument(at + ": a param is [id, default] or {id, default}");
  }
  return out;
}

tk::Kind kind_from(const std::string& at, const std::string& name) {
  if (name == "source") return tk::Kind::Source;
  if (name == "probe") return tk::Kind::Probe;
  if (name == "monitor") return tk::Kind::Monitor;
  if (name == "function") return tk::Kind::Function;
  throw std::invalid_argument(at + ": kind is source, probe, function or monitor, not " + name);
}

tk::BlockDef block_def(const std::string& name, const Def& d) {
  if (!d.is_object()) throw std::invalid_argument(name + ": a definition is an object");
  tk::BlockDef def;
  def.type = name;
  def.label = d.value("label", name);
  def.kind = kind_from(where(name, "kind"), d.value("kind", "function"));
  def.inputs = ports_from_json(where(name, "inputs"), d.value("inputs", Def()));
  def.outputs = ports_from_json(where(name, "outputs"), d.value("outputs", Def()));
  def.params = params_from_json(where(name, "params"), d.value("params", Def()));
  def.feedthrough = d.value("feedthrough", true);
  def.interactive = d.value("interactive", false);
  def.elementwise = d.value("elementwise", false);
  def.description = d.value("description", "");
  if (d.contains("flows")) def.flows = d["flows"].get<std::vector<std::string>>();
  if (def.kind == tk::Kind::Monitor) def.instrument = d.value("instrument", "graph");
  return def;
}

// --- values --------------------------------------------------------------------------------

json value_json(const tk::Value& value) {
  if (const auto* number = std::get_if<double>(&value)) return *number;
  if (const auto* vector = std::get_if<tk::Vector>(&value)) return *vector;
  if (const auto* table = std::get_if<tk::Table>(&value)) return *table;
  if (const auto* text = std::get_if<std::string>(&value)) return *text;
  throw std::runtime_error("a handle (" + std::get<tk::Handle>(value).kind +
                           ") cannot travel to a Julia or Python runtime");
}

json values_json(const tk::Values& values) {
  json out = json::object();
  for (const auto& [id, value] : values) out[id] = value_json(value);
  return out;
}

tk::Value value_from_json(const json& value) {
  if (value.is_number()) return value.get<double>();
  if (value.is_boolean()) return value.get<bool>() ? 1.0 : 0.0;
  if (value.is_string()) return value.get<std::string>();
  if (value.is_null()) return std::nan("");
  if (value.is_array()) {
    if (!value.empty() && value.front().is_array()) return value.get<tk::Table>();
    return value.get<tk::Vector>();
  }
  throw std::runtime_error("a value must be a number, text, a list or a table, not " + value.dump());
}

tk::Values values_from_json(const json& object) {
  tk::Values out;
  if (object.is_null()) return out;
  if (!object.is_object()) throw std::runtime_error("outputs must be a dict of port: value, not " + object.dump());
  for (const auto& [id, value] : object.items()) out[id] = value_from_json(value);
  return out;
}

std::vector<tk::Entity> entities_from_json(const json& list) {
  std::vector<tk::Entity> out;
  if (!list.is_array()) return out;
  for (const auto& item : list) {
    tk::Entity e;
    e.id = item.value("id", "");
    e.shape = item.value("shape", "box");
    const auto triple = [&](const char* key, std::array<double, 3>& into) {
      if (item.contains(key)) into = item[key].get<std::array<double, 3>>();
    };
    triple("pos", e.pos);
    triple("size", e.size);
    triple("rot", e.rot);
    triple("scale", e.scale);
    triple("to", e.to);
    e.src = item.value("src", "");
    // a mesh from a file has the file's own colours unless the station gives one (mesh_file, toolkit/scene.hpp)
    e.color = item.value("color", e.shape == "mesh" && !e.src.empty() ? "" : "#888888");
    if (item.contains("vertices")) e.vertices = item["vertices"].get<std::vector<double>>();
    if (item.contains("indices")) e.indices = item["indices"].get<std::vector<double>>();
    if (item.contains("values")) e.values = item["values"].get<std::vector<double>>();
    if (item.contains("range")) e.range = item["range"].get<std::array<double, 2>>();
    out.push_back(std::move(e));
  }
  return out;
}

// The params a `new` passes as keywords: numbers, booleans as true/false, text (Config) over them.
json instance_params(const std::vector<tk::ParamDef>& defs, const tk::Values& params, const tk::Config& config) {
  json out = values_json(params);
  for (const auto& p : defs)
    if (p.type == "boolean" && out.contains(p.id) && out[p.id].is_number()) out[p.id] = out[p.id].get<double>() != 0.0;
  for (const auto& [key, value] : config) out[key] = value;
  return out;
}

json context_json(const tk::Context& ctx) {
  json c = {{"t", ctx.t}, {"dt", ctx.dt}, {"id", std::string(ctx.node)}};
  if (ctx.keys_down) c["keys"] = *ctx.keys_down;
  return c;
}

// `message` with the station's own line that raised after its first line, " (file, line N)", as Paperboat says it for a
// fast call: the innermost frame of `traceback` in the station's folder. `folders` is that folder as the traceback may
// name it. Python's frames are `File "<path>", line N`, the innermost last (of the last traceback, where one was raised
// while another was handled); Julia's are `@ <module> <path>:N`, the innermost first.
std::string with_place(std::string message, std::string_view traceback, const std::vector<std::string>& folders) {
  if (const auto last = traceback.rfind("Traceback (most recent call last):"); last != std::string_view::npos)
    traceback.remove_prefix(last);
  std::string file, line;
  std::istringstream in{std::string(traceback)};
  for (std::string text; std::getline(in, text);) {
    const auto first = text.find_first_not_of(' ');
    if (first == std::string::npos) continue;
    const bool python = text.compare(first, 6, "File \"") == 0, julia = text.compare(first, 2, "@ ") == 0;
    if (!python && !julia) continue;
    for (const auto& folder : folders) {
      const auto found = text.find(folder + "/");
      if (found == std::string::npos) continue;
      const std::size_t from = found + folder.size() + 1;
      const auto to = python ? text.find("\", line ", from) : text.rfind(':');
      if (to == std::string::npos || to <= from) continue;
      file = text.substr(from, to - from);
      line = text.substr(to + (python ? 8 : 1));
      line.resize(std::min(line.find_first_not_of("0123456789"), line.size()));
      break;
    }
    if (julia && !line.empty()) break;  // its first frame is the innermost
  }
  // Python's SyntaxError says its own place, by the file's name
  if (line.empty() || message.find(fs::path(file).filename().string() + ", line " + line + ")") != std::string::npos)
    return message;
  message.insert(std::min(message.find('\n'), message.size()), " (" + file + ", line " + line + ")");
  return message;
}

// An error the runtime answered with.
struct RemoteError : std::runtime_error {
  RemoteError(std::string type_, const std::string& said_, std::string traceback_,
              const std::vector<std::string>& folders = {})
      : std::runtime_error(with_place(said_, traceback_, folders)),
        type(std::move(type_)),
        said(said_),
        traceback(std::move(traceback_)) {}
  std::string type, said, traceback;  // said: the runtime's words, without the place
  void print(std::string_view runtime) const {
    if (!traceback.empty()) std::cerr << "[" << runtime << "] " << traceback << std::endl;
  }
};

// True when `e` says the type has no `method` (an optional one: entities, read, link…), not
// that the method failed. Python: AttributeError naming it; Julia: no such function, or none for
// this type (a station that defines no `read` reaches Base.read).
bool absent(const RemoteError& e, std::string_view method) {
  const std::string &what = e.said, m(method);
  if (e.type == "AttributeError") return what.find("'" + m + "'") != std::string::npos;
  if (e.type == "UndefVarError") return what.find(m) != std::string::npos;
  if (e.type == "MethodError") return what.find("no method matching " + m + "(") != std::string::npos;
  return false;
}

}  // namespace

tk::BlockDef remote_block_def(const std::string& name, const Def& definition) { return block_def(name, definition); }

tk::Values remote_outputs(const tk::BlockDef& def, const json& given) {
  tk::Values out = values_from_json(given);
  for (const auto& [id, value] : out) {
    if (std::ranges::find(def.outputs, id, &tk::PortDef::id) != def.outputs.end()) continue;
    if (def.kind == tk::Kind::Monitor && id == "value") continue;  // what it shows
    std::vector<std::string> has;
    for (const auto& p : def.outputs) has.push_back(p.id);
    const std::string near = tk::nearest_name(id, has);
    throw std::runtime_error(def.type + " gives \"" + id + "\", an output that its definition doesn't have" +
                             (near.empty() ? "" : " (" + near + "?)"));
  }
  return out;
}

tk::ObjectDef remote_object_def(const std::string& name, const Def& d) {
  if (!d.is_object()) throw std::invalid_argument(name + ": a definition is an object");
  tk::ObjectDef def;
  def.type = name;
  def.label = d.value("label", name);
  def.role = d.value("role", "body");
  def.props = params_from_json(where(name, "props"), d.value("props", Def()));
  if (d.contains("links")) def.links = d["links"].get<std::vector<std::string>>();
  def.description = d.value("description", "");
  if (d.contains("block") && d["block"].is_object()) {
    def.block = block_def(name, d["block"]);  // the linked block has its object's id
    def.block->kind = kind_from(where(name, "block.kind"), d["block"].value("kind", "probe"));
  }
  return def;
}

#ifndef _WIN32
namespace {

std::string env(const char* name) {
  const char* v = std::getenv(name);
  return v ? v : "";
}

// paperboatd's socket (paperboat/docs/control.md).
fs::path control_socket() { return platform::runtime_dir() / "control.sock"; }

// paperboatd: $PAPERBOATD, else on PATH (beside `paperboat`).
std::string daemon_path() {
  if (const std::string named = platform::tool_env("PAPERBOATD"); !named.empty()) return named;
  return platform::find_tool("paperboatd").string();
}

int connect_unix(const fs::path& path) {
  sockaddr_un addr{};
  addr.sun_family = AF_UNIX;
  std::string p = path.string();
  int dir = -1;
#ifdef __linux__
  // A lease's socket under a long home passes sun_path's 108 bytes: reach it through its folder's fd.
  if (p.size() >= sizeof addr.sun_path && (dir = ::open(path.parent_path().c_str(), O_PATH | O_CLOEXEC)) >= 0)
    p = "/proc/self/fd/" + std::to_string(dir) + "/" + path.filename().string();
#endif
  if (p.size() >= sizeof addr.sun_path) throw std::runtime_error("socket path too long: " + path.string());
  std::memcpy(addr.sun_path, p.c_str(), p.size() + 1);
  const int fd = ::socket(AF_UNIX, SOCK_STREAM, 0);
  if (fd >= 0) ::fcntl(fd, F_SETFD, FD_CLOEXEC);  // a restart (exec) drops the lease
#ifdef SO_NOSIGPIPE
  if (fd >= 0) {
    int one = 1;
    ::setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof one);
  }
#endif
  const bool ok = fd >= 0 && ::connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof addr) == 0;
  if (dir >= 0) ::close(dir);
  if (ok) return fd;
  if (fd >= 0) ::close(fd);
  return -1;
}

#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0  // macOS: SO_NOSIGPIPE above
#endif

bool write_all(int fd, std::string_view data) {
  while (!data.empty()) {
    const ssize_t n = ::send(fd, data.data(), data.size(), MSG_NOSIGNAL);
    if (n <= 0) return false;
    data.remove_prefix(static_cast<std::size_t>(n));
  }
  return true;
}

// The most a runtime's frame or a line of paperboatd's may hold: whatever sends more is broken (#189).
constexpr std::size_t kMaxFrame = std::size_t{256} << 20;

// What there is, up to n bytes; 0 on a closed socket, or when `give_up` says so (polled every 100 ms).
template <class GiveUp>
std::size_t read_some(int fd, char* out, std::size_t n, GiveUp give_up) {
  for (;;) {
    pollfd p{fd, POLLIN, 0};
    if (const int r = ::poll(&p, 1, 100); r <= 0) {
      if ((r < 0 && errno != EINTR) || give_up()) return 0;
      continue;
    }
    const ssize_t r = ::recv(fd, out, n, 0);
    return r > 0 ? static_cast<std::size_t>(r) : 0;
  }
}

// Exactly n bytes; false as read_some's 0.
template <class GiveUp>
bool read_all(int fd, char* out, std::size_t n, GiveUp give_up) {
  while (n > 0) {
    const std::size_t r = read_some(fd, out, n, give_up);
    if (r == 0) return false;
    out += r;
    n -= r;
  }
  return true;
}

bool read_line_by(int fd, std::string& line, Clock::time_point deadline) {
  line.clear();
  for (char c;;) {
    if (!read_all(fd, &c, 1, [&] { return Clock::now() > deadline; })) return false;
    if (c == '\n') return true;
    line += c;
  }
}

// paperboatd, started as the CLI starts it when nobody listens.
int open_control() {
  const fs::path sock = control_socket();
  if (const int fd = connect_unix(sock); fd >= 0) return fd;
  const std::string d = daemon_path();
  if (d.empty())
    throw std::runtime_error("paperboatd not found: install Paperboat (the paperboat-cli package) or set PAPERBOATD");
  fs::create_directories(sock.parent_path());
  // made before the fork: the child of a program with threads may not allocate (a lock another thread held stays held)
  const std::string log = (sock.parent_path() / "paperboatd.log").string();
  const pid_t pid = fork();
  if (pid == 0) {
    setsid();
    int out = ::open(log.c_str(), O_WRONLY | O_CREAT | O_APPEND, 0600);
    // never the caller's: paperboatd outlives it, and whoever reads the caller's output would wait for paperboatd
    if (out < 0) out = ::open("/dev/null", O_WRONLY);
    const int in = ::open("/dev/null", O_RDONLY);
    if (in >= 0) dup2(in, 0);
    if (out >= 0) dup2(out, 1), dup2(out, 2);
    // nothing else of the station's: paperboatd outlives it and would hold its port
    for (int fd = 3; fd < 1024; ++fd) ::close(fd);
    sigset_t none;
    sigemptyset(&none);
    pthread_sigmask(SIG_SETMASK, &none, nullptr);  // the station blocks its signals for its watcher
    execl(d.c_str(), d.c_str(), "--socket", sock.c_str(), static_cast<char*>(nullptr));
    _exit(127);
  }
  for (int i = 0; i < 200; ++i) {  // up to 20 s: a first start probes podman and docker
    std::this_thread::sleep_for(100ms);
    if (const int fd = connect_unix(sock); fd >= 0) return fd;
    int status = 0;  // a program that didn't run at all won't come: not waited for
    if (pid > 0 && ::waitpid(pid, &status, WNOHANG) == pid && WIFEXITED(status) && WEXITSTATUS(status) == 127) break;
  }
  throw std::runtime_error("paperboatd did not start; see " + log);
}

// A start's progress uses its own subscription connection. The lease connection must stay un-subscribed:
// paperboatd broadcasts to every subscriber, and drops a blocked subscriber together with its leases.
class StartupEvents {
 public:
  StartupEvents(int port, int start_pid, std::string runtime)
      : port_(port), start_pid_(start_pid), runtime_(std::move(runtime)) {
    try {
      fd_ = connect_unix(control_socket());  // the lease connection already started paperboatd if needed
      if (fd_ < 0 || !write_all(fd_, R"({"id":1,"op":"subscribe"})"
                                     "\n")) {
        close();
        return;
      }
      const auto deadline = Clock::now() + 1s;  // progress is optional; do not hold up the acquire
      for (std::string line; read_line_by(fd_, line, deadline);) {
        const json message = json::parse(line, nullptr, false);
        if (message.is_object() && message.contains("event")) event(message);
        if (!message.is_object() || message.value("id", -1LL) != 1) continue;
        if (!message.value("ok", false)) {
          close();
          return;
        }
        reader_ = std::jthread([this](std::stop_token stop) { read_events(stop); });
        return;
      }
      close();
    } catch (...) {
      close();
    }
  }

  ~StartupEvents() { stop(); }
  StartupEvents(const StartupEvents&) = delete;
  StartupEvents& operator=(const StartupEvents&) = delete;

  // What paperboatd says it is doing, for whoever waits at a terminal.
  std::string doing() const {
    std::lock_guard lock(mutex_);
    return doing_;
  }

  void stop() {
    if (reader_.joinable()) {
      reader_.request_stop();
      reader_.join();
    }
    close();
  }

 private:
  void close() {
    if (fd_ >= 0) ::close(fd_);
    fd_ = -1;
  }

  void event(const json& message) {
    if (!message.is_object() || !message.value("event", json()).is_string()) return;
    const std::string name = message["event"];
    if (name == "engine.starting" && message.value("engine", "") == "podman") {
      say("Paperboat is starting Podman's machine", "podman");
      return;
    }
    if (name == "engine.started" && message.value("engine", "") == "podman") {
      say(kStarting, "runtime:" + runtime_);
      return;
    }
    const std::string id = message.value("runtime", "");
    if (id != runtime_ && !id.starts_with(runtime_ + "@")) return;
    if (name == "runtime.pulling") say("Paperboat is downloading its image", "runtime:" + id);
    else if (name == "runtime.pulled") say(kStarting, "runtime:" + id);
    // its container runs, and the runtime in it hasn't answered yet: still its start, until its file loads
    else if (name == "runtime.started") say(kStarting, "runtime:" + id);
  }

  void say(const std::string& doing, const std::string& stage) {
    {
      std::lock_guard lock(mutex_);
      doing_ = doing;
    }
    if (start_pid_ > 0) StationManager::update_start_stage(port_, stage, start_pid_);  // a window's start
  }

  void read_events(std::stop_token stop) {
    std::string pending;
    constexpr std::size_t shutdown_attempts = 32;
    std::size_t remaining_shutdown_attempts = shutdown_attempts;
    for (;;) {
      const bool stopping = stop.stop_requested();
      if (stopping && remaining_shutdown_attempts == 0) return;
      if (stopping) --remaining_shutdown_attempts;  // includes interrupted polls, not just reads
      pollfd ready{fd_, POLLIN, 0};
      const int status = ::poll(&ready, 1, stopping ? 0 : 200);
      if (status < 0) {
        if (errno == EINTR) continue;
        return;
      }
      if (status == 0) {
        if (stopping) return;  // drain events sent before the acquire reply, then close the bounded subscriber
        continue;
      }
      char chunk[4096];
      const ssize_t count = ::recv(fd_, chunk, sizeof chunk, 0);
      if (count <= 0) return;
      pending.append(chunk, static_cast<std::size_t>(count));
      if (pending.size() > 1024 * 1024) return;
      for (std::size_t at; (at = pending.find('\n')) != std::string::npos;) {
        const std::string line = pending.substr(0, at);
        pending.erase(0, at + 1);
        const json message = json::parse(line, nullptr, false);
        if (message.is_object() && message.contains("event")) {
          try {
            event(message);
          } catch (...) {
            // Progress is optional. A malformed or unavailable notice cannot fail a runtime start.
          }
        }
      }
    }
  }

  static constexpr const char* kStarting = "Paperboat is starting it";
  int port_;
  int start_pid_;
  std::string runtime_;
  mutable std::mutex mutex_;
  std::string doing_ = kStarting;
  int fd_ = -1;
  std::jthread reader_;
};

// A start that takes longer than a moment says what it waits for, once for each thing.
class Waiting {
 public:
  explicit Waiting(std::string runtime) : runtime_(std::move(runtime)) {}
  void say(const std::string& what) {
    if (what == said_ || Clock::now() - since_ < 2s) return;
    said_ = what;
    std::cerr << "waiting for the " << runtime_ << " runtime: " << what << std::endl;
  }

 private:
  std::string runtime_, said_;
  Clock::time_point since_ = Clock::now();
};

}  // namespace

void start_paperboatd() { ::close(open_control()); }

std::vector<std::string> used_kinds() {
  std::vector<std::string> out;
  std::stringstream in(env("PAPERBOAT_USES"));
  for (std::string k; std::getline(in, k, ',');)
    if (!k.empty()) out.push_back(k);
  if (out.empty()) out.push_back("toolkit");
  return out;
}

std::optional<json> toolkit_change(const json& event, const std::vector<std::string>& kinds) {
  if (!event.is_object() || event.value("event", "") != "packages.changed") return std::nullopt;
  const auto ours = [&](const json& k) {
    return k.is_string() && std::ranges::find(kinds, k.get<std::string>()) != kinds.end();
  };
  const auto mine = [&](const char* key) {
    json out = json::array();
    if (event.contains(key) && event[key].is_array())
      for (const auto& a : event[key])
        if (a.is_object() && a.contains("kind") && ours(a["kind"]))
          out.push_back({{"kind", a["kind"]}, {"name", a.value("name", "")}, {"version", a.value("version", "")}});
    return out;
  };
  json change = {
      {"added", mine("added")}, {"removed", mine("removed")}, {"package", nullptr}, {"from", event.value("from", "")}};
  if (change["added"].empty() && change["removed"].empty()) return std::nullopt;
  if (event.contains("packages") && event["packages"].is_array() && !event["packages"].empty() &&
      event["packages"][0].is_object()) {
    const auto& p = event["packages"][0];
    change["package"] = {
        {"name", p.value("name", "")}, {"version", p.value("version", "")}, {"was", p.value("was", "")}};
  }
  return change;
}

std::optional<json> engine_event(const json& event) {
  if (!event.is_object() || !event.contains("event") || !event["event"].is_string()) return std::nullopt;
  static const std::set<std::string> said = {
      "engine.starting", "engine.started",      "engine.start_failed",  "engine.machine_missing", "engine.machine_made",
      "runtime.pulling", "runtime.pull_failed", "packages.native_only", "runtime.emulated",       "list.changed"};
  const std::string name = event["event"];
  if (said.contains(name)) return event;
  // a lease's `why_native` comes with the runtime's start; most starts say nothing of it
  const auto given = [&](const char* key) {
    return event.contains(key) && event[key].is_string() && !event[key].get<std::string>().empty();
  };
  if (name == "runtime.started" && (given("why_native") || given("emulated"))) return event;
  return std::nullopt;
}

PackageWatch::PackageWatch(std::function<void(const json&)> on_change, std::function<void(const json&)> on_engine)
    : thread_([on_change = std::move(on_change), on_engine = std::move(on_engine)](std::stop_token stop) {
        const auto kinds = used_kinds();
        const auto rest = [&] {  // a few seconds, ended early by the stop
          for (int i = 0; i < 30 && !stop.stop_requested(); ++i) std::this_thread::sleep_for(100ms);
        };
        bool missed = false;  // there was none for a while: its list may have changed unheard
        while (!stop.stop_requested()) {
          const int fd = connect_unix(control_socket());  // a running paperboatd only
          if (fd < 0) {
            missed = true;
            rest();
            continue;
          }
          std::string buf;
          if (write_all(fd, "{\"id\":1,\"op\":\"subscribe\"}\n"))
            while (!stop.stop_requested()) {
              pollfd p{fd, POLLIN, 0};
              if (const int r = ::poll(&p, 1, 200); r <= 0) {
                if (r < 0 && errno != EINTR) break;
                continue;
              }
              char chunk[4096];
              const ssize_t n = ::recv(fd, chunk, sizeof chunk, 0);
              if (n <= 0) break;  // paperboatd went away: look for the next one
              buf.append(chunk, static_cast<std::size_t>(n));
              for (std::size_t at; (at = buf.find('\n')) != std::string::npos;) {
                json e = json::parse(buf.substr(0, at), nullptr, false);
                buf.erase(0, at + 1);
                if (missed && e.is_object() && e.contains("id")) {  // subscribed again: the page asks again
                  missed = false;
                  e = json::object({{"event", "list.changed"}});
                }
                if (auto change = toolkit_change(e, kinds)) try {
                    on_change(*change);
                  } catch (const std::exception& ex) {
                    std::cerr << "simplicial: a package change: " << ex.what() << '\n';
                  }
                if (on_engine)
                  if (auto said = engine_event(e)) try {
                      on_engine(*said);
                    } catch (const std::exception& ex) {
                      std::cerr << "simplicial: an engine event: " << ex.what() << '\n';
                    }
              }
            }
          ::close(fd);
          missed = true;
          rest();
        }
      }) {}

PackageWatch::~PackageWatch() = default;  // the jthread asks its stop and joins

struct RemoteRuntime::State {
  std::string runtime;
  fs::path project;
  std::string file;
  std::function<void()> before_code;
  std::chrono::seconds load_within{0};
  int port = 0;
  std::mutex mutex;  // one request in flight
  int control = -1;  // paperboatd: the lease lives as long as this connection
  int sock = -1;     // <ipc>/runtime.sock
  std::atomic<bool> ended{false};
  int generation = 0;
  long long next_id = 1;
  json lease;
  std::string body;    // the last frame read, as sent
  std::string unread;  // what came from paperboatd after the last line taken

  // acquire may pull the image: 30 minutes by default
  json control_call(const std::string& op, const json& args, std::chrono::seconds wait = 30min,
                    const std::function<void()>& meanwhile = {}) {
    const long long id = next_id++;
    if (!write_all(control, json{{"id", id}, {"op", op}, {"args", args}}.dump() + "\n"))
      throw std::runtime_error("paperboatd went away");
    const auto deadline = Clock::now() + wait;
    for (std::size_t seen = 0;;) {
      const std::size_t end = unread.find('\n', seen);
      if (end == std::string::npos) {
        seen = unread.size();
        if (seen > kMaxFrame) broken("paperboatd");
        char block[4096];
        const std::size_t n = read_some(control, block, sizeof block, [&] {
          if (meanwhile) meanwhile();
          return Clock::now() > deadline;
        });
        if (n == 0) throw std::runtime_error("paperboatd went away");
        unread.append(block, n);
        continue;
      }
      const json m = json::parse(unread.substr(0, end), nullptr, false);
      unread.erase(0, end + 1);
      seen = 0;
      if (!m.is_object() || m.value("id", -1LL) != id) continue;  // an event
      if (!m.value("ok", false)) throw std::runtime_error("paperboatd: " + m.value("error", "refused " + op));
      return m["result"];
    }
  }

  // Not kept warm: the next start loads edited code (and Python modules) fresh. A paperboatd before
  // paperboat#66 ignores `stop` and keeps it warm for its idle timeout.
  void release() noexcept {
    if (control < 0 || !lease.contains("id")) return;
    try {
      control_call("release", {{"lease", lease["id"]}, {"stop", true}}, 15s);
    } catch (...) {
    }
  }

  // Why the leased runtime can't come any more, empty while it may: paperboatd notices a container that ended, keeps
  // why, and its last words. An older paperboatd that doesn't answer is waited for as before.
  std::string gone() {
    try {
      for (const auto& l : control_call("ps", json::object(), 5s)) {
        if (l.value("id", json()) != lease.value("id", json())) continue;
        const std::string state = l.value("state", "");
        if (state != "failed" && state != "exited") return "";
        std::string why = l.value("error", "");
        if (why.empty()) why = "it " + state;
        const json logs = control_call("logs", {{"lease", lease["id"]}, {"tail", 20}}, 5s);
        std::string text = logs.value("text", "");
        while (!text.empty() && (text.back() == '\n' || text.back() == '\r')) text.pop_back();
        const std::string last = text.substr(text.find_last_of('\n') + 1);
        return last.empty() ? why : why + ": " + last;
      }
    } catch (const std::exception&) {
    }
    return "";
  }

  // A file of this computer as the runtime names it. Natively that is the same path; a container has the project at
  // /work/project (paperboat's docs/control.md, [mounts]) and nothing else of this computer.
  std::string path_there(const std::string& here) const {
    if (here.empty() || lease.value("backend", "native") == "native") return here;
    const fs::path rel = fs::weakly_canonical(here).lexically_relative(fs::weakly_canonical(project));
    if (rel.empty() || *rel.begin() == "..")
      throw std::runtime_error(here + " is outside the station's folder, and the container that runs its " + runtime +
                               " code has only that folder");
    return "/work/project/" + rel.generic_string();
  }

  // The station's folder as a traceback of the runtime may name it: a container has it at /work/project; natively it
  // is this computer's, resolved or not, and Julia writes the home folder "~".
  std::vector<std::string> folders() const {
    if (lease.value("backend", "native") != "native") return {"/work/project"};
    std::error_code ec;
    const std::string home = platform::home_dir().generic_string();
    std::vector<std::string> named;
    for (const fs::path& p : {fs::absolute(project), fs::weakly_canonical(project, ec)}) {
      std::string folder = p.lexically_normal().generic_string();
      while (folder.ends_with('/')) folder.pop_back();
      named.push_back(folder);
      if (!home.empty() && folder.starts_with(home + "/")) named.push_back("~" + folder.substr(home.size()));
    }
    return named;
  }

  void close_all() {
    if (sock >= 0) ::close(sock);
    if (control >= 0) ::close(control);
    sock = control = -1;
    unread.clear();
  }

  // What `who` sends is past all reading: its connection goes, and the next instance starts the runtime again.
  [[noreturn]] void broken(const std::string& who) {
    close_all();
    throw std::runtime_error(who + " sent more than 256 MiB in one reply");
  }

  bool read_frame(json& out, const std::function<bool()>& give_up) {
    unsigned char len[4];
    if (!read_all(sock, reinterpret_cast<char*>(len), 4, give_up)) return false;
    const std::uint32_t n =
        std::uint32_t{len[0]} | std::uint32_t{len[1]} << 8 | std::uint32_t{len[2]} << 16 | std::uint32_t{len[3]} << 24;
    if (n > kMaxFrame) broken(runtime);
    body.assign(n, '\0');
    if (!read_all(sock, body.data(), n, give_up)) return false;
    out = json::parse(body, nullptr, false);
    if (out.is_discarded())
      throw std::runtime_error(runtime + " sent a reply that isn't JSON (a NaN or Infinity in it?)");
    return true;
  }

  bool write_frame(const json& j) {
    const std::string text = j.dump();
    const auto n = static_cast<std::uint32_t>(text.size());
    std::string frame{static_cast<char>(n), static_cast<char>(n >> 8), static_cast<char>(n >> 16),
                      static_cast<char>(n >> 24)};
    return write_all(sock, frame + text);
  }

  // Lease the runtime, wait for its hello, load the domain file.
  Def start() {
    close_all();
    if (before_code) before_code();
    control = open_control();
    int start_pid = 0;
    if (port > 0) {
      const auto starting = StationManager::list_starting_stations();
      const auto found = std::ranges::find_if(starting.rbegin(), starting.rend(), [&](const StartingStation& station) {
        return station.port == port && station.state == "starting";
      });
      if (found != starting.rend()) start_pid = found->pid;
    }
    StartupEvents events(port, start_pid, runtime);
    std::cerr << "starting the " << runtime << " runtime…" << std::endl;
    json args = {{"runtime", runtime},
                 {"mode", "station"},
                 {"project", fs::absolute(project).string()},
                 // nobody else's: one that another start of this station uses has its modules as they were before an
                 // edit (paperboat#917). A paperboatd before 0.15 ignores it, and they share one as before
                 {"own", true},
                 {"owner", "simplicial:" + fs::absolute(project).string()}};
    // an example's station: paperboatd keeps the runtime from writing into it, on every backend (paperboat#85;
    // an older paperboatd ignores it, and only its containers mount the project read-only)
    if (examples::inside(project)) args["readonly"] = true;
    Waiting waiting(runtime);
    lease = control_call("acquire", args, 30min, [&] { waiting.say(events.doing()); });
    events.stop();
    // until the runtime answers: a runtime that paperboatd has given up says why at once, not when the wait is over
    auto asked = Clock::now();
    const auto await = [&] {
      waiting.say("it was started and hasn't answered yet");
      if (Clock::now() - asked < 1s) return;
      asked = Clock::now();
      if (const std::string why = gone(); !why.empty())
        throw std::runtime_error("the " + runtime + " runtime didn't start: " + why);
    };
    const fs::path path = fs::path(lease.value("ipc", "")) / "runtime.sock";
    for (const auto until = Clock::now() + 5min; (sock = connect_unix(path)) < 0;) {  // the image may still be pulling
      await();
      if (Clock::now() > until) throw std::runtime_error(runtime + " did not start (" + path.string() + ")");
      std::this_thread::sleep_for(100ms);
    }
    json hello;
    const auto deadline = Clock::now() + 2min;
    const auto late = [&] {
      await();
      return Clock::now() > deadline;
    };
    if (!read_frame(hello, late) || hello.value("type", "") != "hello") {
      asked = {};  // it hung up: paperboatd may know why
      await();
      throw std::runtime_error(runtime + " said no hello");
    }
    ++generation;
    std::cerr << runtime << " " << hello["runtime"].value("version", "") << " on " << lease.value("backend", "") << " ("
              << lease.value("instance", "") << ")" << std::endl;
    if (before_code) before_code();
    // the window says the station's file is loading, and for how long once it takes long (#607)
    if (start_pid > 0) StationManager::update_start_stage(port, "loading:" + file, start_pid);
    const auto loaded_by = load_within.count() > 0 ? std::optional(Clock::now() + load_within) : std::nullopt;
    request("load", {{"path", file}}, nullptr, loaded_by);
    if (start_pid > 0) StationManager::update_start_stage(port, "connecting", start_pid);
    return Def::parse(body).value("result", Def::object());  // its definitions in the file's order
  }

  // One request; notifications meanwhile go to ctx's Console. A cancelled run stops waiting a
  // few seconds after it asked (the connection goes with it: the next instance starts the runtime again).
  // Past `until` the runtime is stopped: code that hangs, or that ended its own thread, never answers (#607).
  json request(const std::string& op, const json& args, const tk::Context* ctx,
               std::optional<Clock::time_point> until = std::nullopt) {
    if (sock < 0) throw std::runtime_error("the " + runtime + " runtime has stopped; the next run starts it again");
    const long long id = next_id++;
    if (!write_frame({{"id", id}, {"op", op}, {"args", args}})) {
      close_all();
      throw std::runtime_error("the " + runtime + " runtime has stopped");
    }
    std::optional<Clock::time_point> cancelled;
    bool late = false;
    const auto give_up = [&] {
      if (until && Clock::now() > *until) return late = true;
      if (!ctx || !ctx->stop_requested()) return false;
      if (!cancelled) cancelled = Clock::now();
      return Clock::now() - *cancelled > 3s;
    };
    for (json m;;) {
      // asked again at each notification: code that prints all the time leaves no quiet moment to ask in
      if (!read_frame(m, give_up) || (m.contains("type") && give_up())) {
        if (late) release();
        close_all();
        if (late) {
          const auto s = load_within.count();
          const std::string limit =
              s >= 120 && s % 60 == 0 ? std::to_string(s / 60) + " minutes" : std::to_string(s) + " s";
          throw std::runtime_error(file + " was still running after " + limit +
                                   ". A station starts once its file has run to its end");
        }
        throw std::runtime_error(cancelled ? "cancelled while " + runtime + " was still in " + op
                                           : "the " + runtime + " runtime has stopped");
      }
      if (m.contains("type")) {  // a notification
        const std::string type = m.value("type", "");
        std::string text = m.value("text", type == "fast_error" ? m.value("message", "") : "");
        while (!text.empty() && (text.back() == '\n' || text.back() == '\r')) text.pop_back();
        if (text.empty()) continue;
        const std::string level = type == "log"                     ? m.value("level", "info")
                                  : m.value("name", "") == "stderr" ? "warn"
                                                                    : "info";
        if (ctx) ctx->log(text, level);
        else std::cerr << "[" << runtime << "] " << text << std::endl;
        continue;
      }
      if (m.value("id", -1LL) != id) continue;
      if (m.value("ok", false)) return m.value("result", json());
      const json& e = m["error"];
      if (!e.is_object()) throw RemoteError("", e.dump(), "");
      const std::string type = e.value("type", ""), message = e.value("message", "failed");
      // Python's message lacks its type (Julia's has it): "ZeroDivisionError: division by zero"
      throw RemoteError(type, type.empty() || message.starts_with(type) ? message : type + ": " + message,
                        e.value("traceback", ""), folders());
    }
  }
};

RemoteRuntime::RemoteRuntime(std::string runtime, fs::path project, std::string file,
                             std::function<void(RemoteRuntime&)> before_code, std::chrono::seconds load_within,
                             int port)
    : state_(new State) {
  state_->runtime = std::move(runtime);
  state_->project = std::move(project);
  state_->file = std::move(file);
  if (before_code) state_->before_code = [this, call = std::move(before_code)] { call(*this); };
  state_->load_within = load_within;
  state_->port = port;
  const auto drop = [this] {
    while (state_->ended) ::pause();  // a signal's thread is ending it, and the process with it: not a failed start
    state_->close_all();
    delete state_;
  };
  try {
    std::lock_guard lock(state_->mutex);
    types_ = state_->start().value("types", Def::array());
  } catch (const RemoteError& e) {  // the file failed to load: its traceback says where
    e.print(state_->runtime);
    drop();
    throw;
  } catch (...) {
    drop();
    throw;
  }
}

RemoteRuntime::~RemoteRuntime() {
  end();
  delete state_;
}

void RemoteRuntime::end() noexcept {
  // ponytail: no lock, so a signal can end a runtime that's busy; the process exits right after
  state_->ended = true;
  state_->release();
  state_->close_all();
}

RemoteRuntime::Instance RemoteRuntime::make(const std::string& type, const json& params) {
  std::lock_guard lock(state_->mutex);
  const auto args = [&] {  // for the runtime that is up now: another start may run it in another way
    json there = params;
    if (const auto files = files_.find(type); files != files_.end())
      for (const auto& id : files->second)
        if (there.contains(id) && there[id].is_string()) there[id] = state_->path_there(there[id]);
    return json{{"type", type}, {"params", std::move(there)}};
  };
  if (state_->sock < 0) state_->start();  // it stopped: start it again for this run
  json made;
  try {
    made = state_->request("new", args(), nullptr);
  } catch (const RemoteError&) {
    throw;
  } catch (const std::runtime_error&) {
    if (state_->sock >= 0) throw;
    std::cerr << "the " << state_->runtime << " runtime had stopped: starting it again" << std::endl;
    state_->start();  // it died since the last run (a crash, an OOM kill)
    made = state_->request("new", args(), nullptr);
  }
  return {made.value("instance", 0), state_->generation};
}

json RemoteRuntime::call(const Instance& instance, std::string_view method, json args, const tk::Context* ctx) {
  std::lock_guard lock(state_->mutex);
  if (instance.generation != state_->generation)
    throw std::runtime_error("the " + state_->runtime + " runtime restarted; run again");
  return state_->request("call",
                         {{"instance", instance.id}, {"method", std::string(method)}, {"args", std::move(args)}}, ctx);
}

void RemoteRuntime::drop(const Instance& instance) noexcept {
  std::lock_guard lock(state_->mutex);
  if (instance.generation != state_->generation || state_->sock < 0) return;
  try {
    state_->request("drop", {{"instance", instance.id}}, nullptr);
  } catch (...) {
  }
}

#else  // _WIN32: no runtimes yet (pb#438 phase 8)

void start_paperboatd() { throw std::runtime_error("Windows has no paperboatd yet"); }

struct RemoteRuntime::State {};
RemoteRuntime::RemoteRuntime(std::string, fs::path, std::string, std::function<void(RemoteRuntime&)>,
                             std::chrono::seconds, int)
    : state_(nullptr) {
  throw std::runtime_error("Julia and Python stations need Linux or macOS; Windows has no runtime for them");
}
RemoteRuntime::~RemoteRuntime() = default;
void RemoteRuntime::end() noexcept {}
RemoteRuntime::Instance RemoteRuntime::make(const std::string&, const json&) { return {}; }
json RemoteRuntime::call(const Instance&, std::string_view, json, const tk::Context*) { return {}; }
void RemoteRuntime::drop(const Instance&) noexcept {}

#endif

// --- the adapters --------------------------------------------------------------------------

namespace {

// One instance in the runtime: dropped with its adapter. Optional methods the type lacks are
// remembered, so a block that draws nothing costs one call per run, not one per frame.
class Remote {
 public:
  Remote(RemoteRuntime& runtime, RemoteRuntime::Instance instance, std::string name)
      : runtime_(runtime), instance_(instance), name_(std::move(name)) {}
  ~Remote() { runtime_.drop(instance_); }
  Remote(const Remote&) = delete;
  Remote& operator=(const Remote&) = delete;

  json call(std::string_view method, json args, const tk::Context* ctx = nullptr) const {
    try {
      return runtime_.call(instance_, method, std::move(args), ctx);
    } catch (const RemoteError& e) {
      if (!absent(e, method)) e.print(name_);
      throw;
    }
  }
  // nullopt when the type has no such method.
  std::optional<json> maybe(std::string_view method, json args, const tk::Context* ctx = nullptr) const {
    {
      std::lock_guard lock(mutex_);
      if (absent_.contains(std::string(method))) return std::nullopt;
    }
    try {
      return call(method, std::move(args), ctx);
    } catch (const RemoteError& e) {
      if (!absent(e, method)) throw;
      std::lock_guard lock(mutex_);
      absent_.insert(std::string(method));
      return std::nullopt;
    }
  }

 private:
  RemoteRuntime& runtime_;
  RemoteRuntime::Instance instance_;
  std::string name_;  // its type, for its tracebacks
  mutable std::mutex mutex_;
  mutable std::set<std::string, std::less<>> absent_;
};

// A signal block: step(ctx, inputs) -> {port: value}; current() without feedthrough; entities().
class RemoteBlock final : public tk::Block {
 public:
  RemoteBlock(RemoteRuntime& runtime, RemoteRuntime::Instance instance, tk::BlockDef def)
      : remote_(runtime, instance, def.type), def_(std::move(def)) {}
  tk::Values step(const tk::Context& ctx, const tk::Values& in) override {
    return remote_outputs(def_, remote_.call("step", json::array({context_json(ctx), values_json(in)}), &ctx));
  }
  tk::Values outputs() const override {
    return feedthrough() ? tk::Values{} : remote_outputs(def_, remote_.call("current", json::array()));
  }
  bool feedthrough() const override { return def_.feedthrough; }
  std::vector<tk::Entity> entities() const override {
    return entities_from_json(remote_.maybe("entities", json::array()).value_or(json()));
  }

 private:
  Remote remote_;
  tk::BlockDef def_;
};

// A block on a Step flow's path: enter(ctx, inputs), tick(ctx, inputs) -> the port to leave by ("" stays).
class RemoteStep final : public tk::Step {
 public:
  RemoteStep(RemoteRuntime& runtime, RemoteRuntime::Instance instance, tk::BlockDef def)
      : remote_(runtime, instance, def.type), def_(std::move(def)) {}
  tk::Values outputs() const override {
    return remote_outputs(def_, remote_.maybe("outputs", json::array()).value_or(json()));
  }
  void enter(const tk::Context& ctx, const tk::Values& in) override {
    remote_.maybe("enter", json::array({context_json(ctx), values_json(in)}), &ctx);
  }
  std::string tick(const tk::Context& ctx, const tk::Values& in) override {
    const json port = remote_.call("tick", json::array({context_json(ctx), values_json(in)}), &ctx);
    return port.is_string() ? port.get<std::string>() : "";
  }
  bool may_start() const override { return flag("may_start"); }
  bool ends_run() const override { return flag("ends_run"); }
  bool restarts() const override { return flag("restarts"); }
  bool shared() const override { return flag("shared"); }

 private:
  bool flag(std::string_view method) const {
    const json v = remote_.maybe(method, json::array()).value_or(false);
    return v.is_boolean() ? v.get<bool>() : v.is_number() && v.get<double>() != 0.0;
  }
  Remote remote_;
  tk::BlockDef def_;
};

// What read() gives for an object with a linked block is that block's outputs: by their names, as a block's are.
tk::Values remote_reading(const std::optional<tk::BlockDef>& block, const std::optional<json>& given) {
  return block ? remote_outputs(*block, given.value_or(json())) : values_from_json(given.value_or(json()));
}

// A station object: read() -> its linked block's outputs, step(ctx, inputs), entities(id, z), link(slot, other id).
class RemoteObject final : public tk::StationObject {
 public:
  RemoteObject(RemoteRuntime& runtime, RemoteRuntime::Instance instance, std::string name,
               std::optional<tk::BlockDef> block)
      : remote_(runtime, instance, std::move(name)), block_(std::move(block)) {}
  tk::Values read() const override { return remote_reading(block_, remote_.maybe("read", json::array())); }
  void step(const tk::Context& ctx, const tk::Values& in) override {
    remote_.maybe("step", json::array({context_json(ctx), values_json(in)}), &ctx);
  }
  std::vector<tk::Entity> entities(const std::string& id, double z) const override {
    return entities_from_json(remote_.maybe("entities", json::array({id, z})).value_or(json()));
  }
  void link(std::string_view slot, tk::StationObject&) override {
    remote_.maybe("link", json::array({std::string(slot)}));
  }

 private:
  Remote remote_;
  std::optional<tk::BlockDef> block_;
};

// A model: the engine's solver integrates derivatives(t, x, inputs) -> dx from initial(); read(x) -> outputs.
class RemoteModel final : public tk::Model {
 public:
  RemoteModel(std::unique_ptr<Remote> remote, tk::solve::State initial, std::string_view solver,
              std::optional<tk::BlockDef> block)
      : tk::Model(std::move(initial), solver), remote_(std::move(remote)), block_(std::move(block)) {}
  tk::Values read() const override { return remote_reading(block_, remote_->maybe("read", json::array({x()}))); }
  tk::solve::State derivatives(double t, const tk::solve::State& x, const tk::Values& in) const override {
    return remote_->call("derivatives", json::array({t, x, values_json(in)})).get<tk::solve::State>();
  }
  std::vector<tk::Entity> entities(const std::string& id, double z) const override {
    return entities_from_json(remote_->maybe("entities", json::array({id, z, x()})).value_or(json()));
  }

 private:
  std::unique_ptr<Remote> remote_;
  std::optional<tk::BlockDef> block_;
};

std::string read_text(const fs::path& path) {
  std::ifstream in(path);
  if (!in) throw std::runtime_error("cannot read " + path.string());
  std::stringstream text;
  text << in.rdbuf();
  return text.str();
}

}  // namespace

void RemoteRuntime::register_types(tk::Registry& registry, const std::string& package) {
  const auto note_files = [this](const std::string& type, const std::vector<tk::ParamDef>& defs) {
    for (const auto& p : defs)
      if (p.type == "file") files_[type].insert(p.id);
  };
  for (const auto& item : types_) {
    const std::string name = item.value("name", "");
    const Def definition = item.value("definition", Def::object());
    const std::string base = definition.value("base", "block");
    if (base == "object" || base == "model") {
      tk::StationTemplate t;
      t.def = remote_object_def(name, definition);
      t.name = package + "/" + name;
      const auto props = t.def.props;
      note_files(name, props);
      if (base == "model") {
        const std::string solver = definition.value("solver", "");
        t.make = [this, name, props, solver,
                  block = t.def.block](const tk::Values& values) -> std::unique_ptr<tk::StationObject> {
          auto remote = std::make_unique<Remote>(*this, make(name, instance_params(props, values, {})), name);
          const json initial = remote->call("initial", json::array());
          return std::make_unique<RemoteModel>(std::move(remote), initial.get<tk::solve::State>(), solver, block);
        };
      } else {
        t.make = [this, name, props,
                  block = t.def.block](const tk::Values& values) -> std::unique_ptr<tk::StationObject> {
          return std::make_unique<RemoteObject>(*this, make(name, instance_params(props, values, {})), name, block);
        };
      }
      registry.add(std::move(t));
      continue;
    }
    if (base != "block" && base != "step")
      throw std::invalid_argument(name + ": base is block, step, object or model, not " + base);
    tk::Template t;
    t.def = remote_block_def(name, definition);
    note_files(name, t.def.params);
    t.name = package + "/" + name;
    if (base == "step") {
      t.make_step = [this, name, def = t.def](const tk::Values& values,
                                              const tk::Config& config) -> std::unique_ptr<tk::Step> {
        return std::make_unique<RemoteStep>(*this, make(name, instance_params(def.params, values, config)), def);
      };
    } else {
      t.make = [this, name, def = t.def](const tk::Values& values,
                                         const tk::Config& config) -> std::unique_ptr<tk::Block> {
        return std::make_unique<RemoteBlock>(*this, make(name, instance_params(def.params, values, config)), def);
      };
    }
    registry.add(std::move(t));
  }
}

std::chrono::seconds load_limit(std::string_view language, bool check, bool window) {
  // `check` asks for the catalog, and has to end: its smoke test gives a whole start 2 minutes. Julia may compile the
  // station's packages first.
  if (check) return language == "julia" ? 10min : 2min;
  // A file may wait for hardware that is switched on later, so a start from a terminal or a service waits for it.
  if (!window) return 0min;
  // A window gives up on a file that hangs, well past the minutes a large package takes to compile or load.
  const char* test = std::getenv("PAPERBOAT_TEST_WINDOW_WAIT");  // seconds, for the tests
  return test ? std::chrono::seconds(std::atoi(test)) : std::chrono::seconds(10min);
}

int host_remote_station(const fs::path& dir, int argc, char** argv, std::vector<std::string> process) {
  remember_args(std::move(process));
  static std::atomic<RemoteRuntime*> running{nullptr};
#ifndef _WIN32
  // Ctrl+C or a stop ends the runtime with the station: block the signals in every thread
  // (the server's come later and inherit the mask) and wait for them on one.
  static sigset_t signals;
  sigemptyset(&signals);
  for (const int s : {SIGINT, SIGTERM, SIGHUP}) sigaddset(&signals, s);
  pthread_sigmask(SIG_BLOCK, &signals, nullptr);
  std::thread([] {
    int sig = 0;
    sigwait(&signals, &sig);
    if (RemoteRuntime* r = running.load()) r->end();
    _exit(0);
  }).detach();
#endif
  std::string error;
  const StationManifest manifest = StationManager::load_manifest(dir, &error);
  if (!error.empty() || !manifest.has_manifest) {
    std::cerr << "error: " << (error.empty() ? "no station.toml in " + dir.string() : error) << '\n';
    return 1;
  }
  if (manifest.language != "julia" && manifest.language != "python") {
    std::cerr << "error: " << dir.string() << " is a " << manifest.language << " station, not a Julia or Python one\n";
    return 1;
  }
  Options asked;
  try {
    asked = parse_options(argc, argv, manifest.port);
  } catch (const std::exception& e) {  // before the station's code is loaded; exit 2, as a C++ station's own main
    std::cerr << "error: " << e.what() << '\n';
    return 2;
  }
  try {
    const fs::path descriptor = dir / manifest.descriptor;
    const std::string domain = tk::descriptor_domain(read_text(descriptor));
    if (domain.empty())
      throw std::runtime_error(descriptor.string() + ": needs a `domain`, the package its types join");
    // A start nobody asked for loads the station's code only as it was at the last asked one, however late the load
    // is; an asked start is remembered as it loads, its packages in place.
    const char* how = std::getenv(kStartEnv);
    const std::string start = how ? how : "";
    bool started = false;
    const auto before_code = [&](RemoteRuntime& starting) {
      running = &starting;  // a stop from here on ends the runtime too, while its file still loads (#607)
      StationManager::drop_python_caches(dir);  // only sources that can be read run
      if (start == "by-itself" && !StationManager::starts_by_itself(dir)) throw std::runtime_error(kStationWaits);
      if (start == "asked" && !started) StationManager::remember_start(dir);
    };
    const auto load_within =
        load_limit(manifest.language, asked.catalog, !asked.run && std::getenv(kWindowStartEnv) != nullptr);
    // a page waits for a station that serves: not for a headless run, nor for a listing of the blocks
    RemoteRuntime runtime(manifest.language, dir, manifest.run, before_code, load_within,
                          asked.run || asked.catalog ? 0 : asked.port);
    started = true;
    static tk::Registry registry = tk::builtins();
    // installed toolkits, as the scratchpad loads them; a WebAssembly one sees the station's folder and its output/ only
    for (const auto& p : tk::load_plugins(registry, tk::plugin_dirs(),
                                          {.read = {fs::absolute(dir)}, .write = {fs::absolute(dir) / "output"}}))
      if (!p.ok) std::cerr << "toolkit " << p.name << " not loaded: " << p.message << " (" << p.path.string() << ")\n";
    runtime.register_types(registry, domain);
    static tk::Catalog catalog;
    catalog = tk::load_descriptor_file(descriptor, registry);
    Station station{.engine = manifest.name.empty() ? domain : manifest.name, .catalog = &catalog};
    if (!manifest.solver.empty()) station.run.solver = manifest.solver;
    // The run's length and step: what a C++ station sets in code, station.toml [run] here.
    const toml::table doc = toml::parse_file((dir / "station.toml").string());
    station.run.duration = doc["run"]["duration"].value_or(station.run.duration);
    station.run.dt = doc["run"]["dt"].value_or(station.run.dt);
    station.run.emit_every = std::max<int>(1, doc["run"]["emit_every"].value_or(station.run.emit_every));
    station.run.speed = doc["run"]["speed"].value_or(station.run.speed);
    if (doc["run"]["mode"].value_or(std::string("clock")) == "once") station.run.mode = RunSettings::Mode::Once;
    if (const auto* view = doc["view"].as_table()) {  // the scene's camera hint, as a C++ station's Station::view
      std::stringstream text;
      text << toml::json_formatter{*view};
      station.view = json::parse(text.str());
    }
    const int code = main(station, argc, argv, manifest.port);
    running = nullptr;
    return code;
  } catch (const std::exception& e) {
    running = nullptr;  // gone with the try
    std::cerr << "error: " << e.what() << '\n';
    return 1;
  }
}

}  // namespace paperboat::core
