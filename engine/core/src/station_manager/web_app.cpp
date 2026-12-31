// StationManager, the web app: starting, stopping and building it.

#include "common.hpp"

#include "../web/http.hpp"  // percent_encoded

namespace paperboat::core {

using namespace station_manager_detail;

StationManager::Scratchpad StationManager::start_scratchpad(int port, int page_port) {
  // a test's page server: its stations are its own, and a scratchpad started here outlives it (#71)
  if (const char* no = std::getenv("PAPERBOAT_NO_SCRATCHPAD"); no && *no && std::string_view(no) != "0") return {};
  const fs::path root = toolkit::find_repo_root();
  std::error_code ec;
  const fs::path source = root.empty() || !fs::is_directory(root / "engine" / "scratchpad", ec)
                              ? fs::path{}
                              : root / "engine" / "scratchpad";
  if (std::string error; !source.empty() && !ensure_built(source, false, false, &error)) return {};
  const fs::path bin = scratchpad_binary(root);
  if (bin.empty()) return {};
  const fs::path cwd = source.empty() ? bin.parent_path() : source;
  const fs::path last_port = platform::runtime_dir() / ("scratchpad-" + std::to_string(page_port) + ".port");
  int last = 0;
  if (!port && page_port) std::ifstream(last_port) >> last;
  std::vector<std::pair<std::string, std::string>> env;
  if (page_port) env.emplace_back("PAPERBOAT_PAGE_PORT", std::to_string(page_port));
  // once more where another program took the port between the pick and the start
  for (int go = 0; go < 3; ++go) {
    const int at = port ? port : go == 0 && last > 0 && port_free(last) ? last : any_free_port();
    if (at <= 0 || (port && !port_free(at))) return {};
    const fs::path log = platform::runtime_dir() / (page_port ? "scratchpad-" + std::to_string(page_port) + ".log"
                                                              : "station-" + std::to_string(at) + ".log");
    const int pid = ProcessRunner::run_detached({bin.string(), "--port", std::to_string(at)}, cwd, env, log);
    if (pid <= 0) return {};
    const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (ProcessRunner::is_alive(pid) && !is_port_listening(at) && std::chrono::steady_clock::now() < until)
      std::this_thread::sleep_for(std::chrono::milliseconds(20));
    if (!ProcessRunner::is_alive(pid)) continue;
    if (page_port) std::ofstream(last_port) << at;
    return {at, pid};
  }
  return {};
}

void StationManager::stop_scratchpad(const Scratchpad& pad) {
  if (pad.pid <= 0) return;
  if (ProcessRunner::is_alive(pad.pid)) ProcessRunner::kill_pid(pad.pid, SIGTERM, 1000);
  unregister_running_station(pad.port);
}

bool StationManager::start_app(int port, const std::string& host, bool daemon, const fs::path& folder,
                               const fs::path& open) {
  const fs::path root = toolkit::find_repo_root();
  // An installed paperboat (.tar.gz, .zip) has no checkout to run `npm run dev`
  // in: it serves the web app built into share/paperboat/web itself.
  if (root.empty() || !fs::is_regular_file(root / "apps" / "web" / "package.json")) {
    const fs::path exe = platform::exe_path();
    fs::path web = root.empty() ? fs::path{} : root / "web" / "dist";  // the page, built (npm run build)
    if (!fs::is_regular_file(web / "index.html")) web = exe.parent_path().parent_path() / "share" / "paperboat" / "web";
    if (!fs::is_regular_file(web / "index.html")) {
      std::cerr
          << "error: no web app here: run it from a Paperboat checkout (npm install), or install a release package\n";
      return false;
    }
    if (!free_port(port, 2000)) {
      std::cerr << "error: port " << port << " is in use by another program: choose another with --port\n";
      return false;
    }
    if (daemon) {
      const fs::path log_path = platform::runtime_dir() / "paperboat-web.log";
      std::vector<std::string> argv = {exe.string(), "web", "start", "--port", std::to_string(port), "--host", host};
      if (!folder.empty()) argv.insert(argv.end(), {"--folder", folder.string()});
      if (!open.empty()) argv.insert(argv.end(), {"--open", open.string()});
      std::error_code ec;
      const std::uintmax_t logged = fs::is_regular_file(log_path, ec) ? fs::file_size(log_path, ec) : 0;
      const int pid = ProcessRunner::run_detached(argv, web, {}, log_path);
      if (pid <= 0) return false;
      // It is in the background once it serves the page and recorded itself (on any --host, so its port isn't asked).
      // One that ended before that refused what it was given (a --folder or --open that is none): said here, in its own
      // words, as the same command says it in the foreground.
      const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(15);
      while (recorded_pid(port) != pid && std::chrono::steady_clock::now() < until) {
        if (!ProcessRunner::is_alive(pid)) {
          std::ifstream log(log_path, std::ios::binary);
          log.seekg(static_cast<std::streamoff>(logged));
          const std::string why{std::istreambuf_iterator<char>(log), {}};
          std::cerr << (why.empty() ? "error: the web app ended as it started\n" : why);
          return false;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
      }
      std::cout << "Web app on http://localhost:" << port << "/ in the background (PID " << pid << ", log: " << log_path
                << ")\n";
      return true;
    }
    return serve_files(web, port, host, folder, open) == 0;
  }

  if (!free_port(port, 2000)) {
    std::cerr << "error: port " << port << " is in use by another program: choose another with --port\n";
    return false;
  }

  std::cout << "==> Starting web application in dev mode on port " << port << "…\n";
  std::vector<std::string> args = {"npm", "run", "dev", "--", "--host", host, "--port", std::to_string(port)};

  if (daemon) {
    fs::path log_path = platform::runtime_dir() / "paperboat-web.log";
    int pid = ProcessRunner::run_detached(args, root, {}, log_path);
    if (pid > 0) {
      std::cout << "Web application started in background (PID " << pid << ", log: " << log_path << ")\n";
      return true;
    }
    return false;
  } else {
    return ProcessRunner::run_stream(args, root, {}, [](std::string_view stream, std::string_view line) {
             (stream == "stderr" ? std::cerr : std::cout) << line << std::endl;
           }) == 0;
  }
}

bool StationManager::stop_app(int port) {
  std::cout << "==> Stopping web application on port " << port << "…\n";
  if (!free_port(port, 2000)) {  // a unit of ours on it too; never another's paperboat-web.service
    std::cerr << "error: port " << port << " is held by another program, not Paperboat's web app: left alone\n";
    return false;
  }
  std::cout << "==> Web application stopped.\n";
  return true;
}

std::string StationManager::open_flow(const fs::path& root, const fs::path& file, int port, std::string& error) {
  const fs::path cli = paperboat_cli();
  if (cli.empty()) {
    error = "paperboat opens the window, and isn't installed or on the PATH (PAPERBOAT_BIN)";
    return {};
  }
  std::vector<std::string> ask{cli.string(), "app", "open", "simplicial", root.string(), "--no-open", "--json"};
  if (port > 0) ask.insert(ask.end(), {"--port", std::to_string(port)});
  const auto r = ProcessRunner::run_sync(ask, {}, {}, std::chrono::seconds(60));
  const auto said = nlohmann::json::parse(r.stdout_text, nullptr, /*allow_exceptions=*/false);
  if (!r.ok() || !said.is_object() || !said.contains("url") || !said["url"].is_string()) {
    error = said.is_object() && said.contains("error") && said["error"].is_string() ? said["error"].get<std::string>()
                                                                                    : "paperboat can't open Simplicial";
    return {};
  }
  std::string url = said["url"].get<std::string>();
  if (!url.ends_with('/')) url += '/';
  // `:<path>`: in the folder the server works in, whatever the path holds
  url += "?open=" + web::percent_encoded(":" + file.lexically_relative(root).generic_string());

  // as `paperboat app open` opens its window: the Launcher when it is here, else the browser
  const std::string named = platform::tool_env("PAPERBOAT_LAUNCHER");
  const fs::path launcher =
      named == "browser" ? fs::path{} : platform::find_tool(named.empty() ? "paperboat-launcher" : named);
#ifdef __APPLE__
  const std::string opener = "open";
#else
  const std::string opener = "xdg-open";
#endif
  if (!launcher.empty()) {
    ProcessRunner::run_detached({launcher.string(), "--open", url, "--title", "Simplicial"});
  } else if (const fs::path browser = platform::find_tool(opener); !browser.empty()) {
    ProcessRunner::run_detached({browser.string(), url});
  }
  return url;
}

bool StationManager::build_app() {
  const fs::path root = toolkit::find_repo_root();
  if (root.empty()) {
    std::cerr << "error: repository root not found\n";
    return false;
  }

  std::cout << "==> Building web application…\n";
  auto res = ProcessRunner::run_sync({"npm", "run", "build"}, root);
  if (!res.ok()) {
    std::cerr << res.stderr_text << '\n';
    return false;
  }
  std::cout << res.stdout_text << '\n';
  std::cout << "==> Web build complete.\n";
  return true;
}

}  // namespace paperboat::core
