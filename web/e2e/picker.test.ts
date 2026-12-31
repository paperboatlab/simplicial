// End to end: Choose a station when Simplicial starts with no file (#88). The page then tries its own host, the page's
// server, which takes Julix's WebSocket (#84) but isn't a station: it closes the page's, and the page asks. Picking a
// station from the list opens it, and so does Open .pst… on a station package. A window opened on a .psf goes to the
// flow's station and never asks, and so does an example's (Ctrl K › Open example: `paperboat example open`, #99).
import assert from "node:assert/strict";
import { spawn, spawnSync, type ChildProcess } from "node:child_process";
import fs from "node:fs";
import net from "node:net";
import path from "node:path";
import { test } from "node:test";
import {
  answerAsPaperboatd,
  connect,
  control,
  endsWithUs,
  ENGINE,
  missing,
  ROOT,
  sleep,
  port,
  running,
  spawnBrowser,
  spawnServer,
  spawnStation,
  STATION,
  stopAll,
  tempDir,
  waitFor,
  waitForServer,
  waitForStation,
  removeTemp,
} from "./harness.ts";

/** paperboatd: $PAPERBOATD, else on PATH; "" when it isn't installed. */
const PAPERBOATD =
  process.env.PAPERBOATD ||
  ((process.env.PATH ?? "")
    .split(path.delimiter)
    .map((d) => path.join(d, "paperboatd"))
    .find((f) => fs.existsSync(f)) ??
    "");

/** Whether `url` says hello (a station listening). */
const hello = (url: string) =>
  new Promise<boolean>((done) => {
    const ws = new WebSocket(url);
    const end = (ok: boolean) => {
      clearTimeout(t);
      ws.onmessage = ws.onerror = ws.onclose = null;
      ws.close();
      done(ok);
    };
    const t = setTimeout(() => end(false), 2000);
    ws.onerror = ws.onclose = () => end(false);
    ws.onmessage = (e) => {
      try {
        if (JSON.parse(String(e.data)).type === "hello") end(true);
      } catch {
        /* not ours: wait for the hello */
      }
    };
  });

/** A page server, a scratchpad on a port the picker looks on and a browser, all the test's own; `daemon`: a paperboatd
 *  too (its socket, PAPERBOAT_RUNTIME_DIR, and its state), so a python station's runtime never comes from the developer's;
 *  "broken": one whose only backend fails, as a podman that can't start does; `example`: the page's server on an example
 *  (a station folder: C++, or the remote test station in python), as `paperboat example open` starts it. */
async function start(t: string, o: { daemon?: boolean | "broken"; example?: "cpp" | "python" } = {}) {
  const tmp = tempDir(t);
  const folder = path.join(tmp, "flows");
  fs.mkdirSync(folder);
  fs.writeFileSync(
    path.join(folder, "one.psf"),
    `${JSON.stringify(
      {
        paperboat: 1,
        station: { name: "scratchpad" },
        flow: { nodes: [{ id: "c1", type: "constant", params: {}, pos: [0, 0] }], edges: [] },
      },
      null,
      2,
    )}\n`,
  );
  // HOME too: a .pst the page starts unpacks into ~/.paperboat/stations
  const env = {
    ...process.env,
    HOME: path.join(tmp, "home"),
    PAPERBOAT_HOME: path.join(tmp, "home"),
    PAPERBOAT_ROOT: ROOT,
    PAPERBOAT_BIN: "/bin/false",
  };
  const kids: ChildProcess[] = [];
  // a runtime dir of its own: its list of what runs is a paperboatd's of its own, whose socket's path has a length limit
  // (remote_test.cpp's): a short folder
  const run = fs.mkdtempSync("/tmp/pbrt-e2e-");
  Object.assign(env, { PAPERBOAT_RUNTIME_DIR: run });
  let daemon: ChildProcess | undefined;
  if (o.daemon) {
    Object.assign(env, { PAPERBOATD });
    // HOME as the developer's, podman the sandbox's (its images kept between runs); the socket and the state its own
    // broken: podman its only backend, and a podman whose `info` fails (the journeys' once: no pause process)
    const stub = path.join(tmp, "stub");
    if (o.daemon === "broken") {
      fs.mkdirSync(stub);
      fs.writeFileSync(
        path.join(stub, "podman"),
        "#!/bin/sh\necho 'Error: unable to create a new pause process' >&2\nexit 125\n",
        { mode: 0o755 },
      );
    }
    const broken =
      o.daemon === "broken"
        ? { PAPERBOAT_BACKENDS: "podman", PATH: `${stub}${path.delimiter}${process.env.PATH}` }
        : {};
    daemon = endsWithUs(
      spawn(PAPERBOATD, ["--socket", path.join(run, "control.sock"), "--state", path.join(run, "state")], {
        env: { ...process.env, ...broken, PAPERBOAT_RUNTIME_DIR: run },
        stdio: "ignore",
      }),
    );
    try {
      await waitFor("our paperboatd's socket", () => fs.existsSync(path.join(run, "control.sock")), 20_000);
    } catch (e) {
      daemon.kill("SIGKILL");
      removeTemp(run);
      throw e;
    }
  }
  // our station, on a port of this file's own (harness.ts): any program of this computer may hold one of the picker's,
  // 51301–51312
  const station = await port();
  kids.push(spawnStation(station, folder, env));
  // an example: a C++ station folder, its program the built scratchpad (named so, the engine builds no other), or a
  // python one (the remote test station's, its runtime from our paperboatd)
  const example = path.join(tmp, "examples", o.example === "python" ? "remote-python" : "scratchpad");
  if (o.example === "python")
    fs.cpSync(path.join(ROOT, "engine/tests/remote-stations/python"), example, { recursive: true });
  else if (o.example) {
    fs.mkdirSync(example, { recursive: true });
    fs.writeFileSync(path.join(example, "CMakeLists.txt"), "");
    fs.writeFileSync(
      path.join(example, "station.toml"),
      `[station]\nformat = 0\nname = "scratchpad"\nversion = "0.0.1-e2e"\nlanguage = "cpp"\nrun = ${JSON.stringify(STATION)}\n`,
    );
  }
  const web = await port();
  kids.push(
    o.example
      ? spawnServer(web, example, { ...env, PAPERBOAT_EXAMPLE: `simplicial/${path.basename(example)}` })
      : spawnServer(web, folder, env),
  );
  const chromium = spawnBrowser(tmp);
  kids.push(chromium);
  const stop = async (page?: Awaited<ReturnType<typeof connect>>) => {
    await stopAll(kids, page);
    spawnSync("pkill", ["-f", "--", `start ${folder}/`]); // a station the page started (Open .pst…), and its host
    spawnSync("pkill", ["-f", "--", `start ${example} `]); // the example's
    for (let i = 0; i < 40 && spawnSync("pgrep", ["-f", "--", `${tmp}/home/.paperboat/stations/`]).status === 0; i++)
      await sleep(250);
    spawnSync("pkill", ["-9", "-f", "--", `${tmp}/home/.paperboat/stations/`]);
    await sleep(500);
    // what is still listed with a folder of ours, the page started it (the servers' own has ended with them)
    const own = { PAPERBOAT_RUNTIME_DIR: run };
    for (const s of await running(own).catch(() => []))
      if (s.cwd?.startsWith(tmp) && s.pid)
        try {
          process.kill(s.pid);
        } catch {
          /* gone */
        }
    if (daemon) {
      // it stops the runtimes it started
      const gone = new Promise((r) => daemon!.once("exit", r));
      daemon.kill("SIGTERM");
      if (daemon.exitCode === null && daemon.signalCode === null) await Promise.race([gone, sleep(10000)]);
      daemon.kill("SIGKILL");
    } else {
      // the one the page server started goes now, not after its ten idle minutes
      await control(own)
        .then((d) => d.ask("shutdown").finally(() => d.close()))
        .catch(() => {});
    }
    removeTemp(run);
    removeTemp(tmp);
  };
  let page;
  try {
    await waitFor("our station", () => hello(`ws://127.0.0.1:${station}`), 30_000);
    page = await connect(chromium);
    // the picker finds it as a station this page used before (stations.ts keeps those, and asks them too)
    await page.cmd("Page.addScriptToEvaluateOnNewDocument", {
      source: `if (location.protocol === "http:" && !localStorage.getItem("simplicial.stations"))
        localStorage.setItem("simplicial.stations", '["ws://localhost:${station}"]')`,
    });
  } catch (e) {
    await stop(page);
    throw e;
  }
  const base = `http://127.0.0.1:${web}`;
  try {
    await waitForServer(web, 60_000);
  } catch (e) {
    await stop(page);
    throw e;
  }
  return { page, base, station, folder, example, env, run, stop: () => stop(page) };
}

const picker = `[...document.querySelectorAll("[role=dialog], dialog")].find((d) => d.textContent.includes("Choose a station"))`;

test("with no file, Choose a station shows, and picking one opens it", {
  skip: missing,
  timeout: 120_000,
}, async () => {
  const { page, base, station, stop } = await start("picker");
  try {
    const { cmd, run, until, key } = page;
    // as `paperboat app open simplicial` and the Launcher's Open: the page's server's address, nothing more
    await cmd("Page.navigate", { url: `${base}/` });
    await until("Choose a station", picker, 20000);
    const row = `.stations-list .hub-pick small`; // the kit's PickRow
    await until(
      "our station in the list",
      `[...document.querySelectorAll("${row}")].some((e) => e.textContent === "localhost:${station}")`,
      20000,
    );
    // Tab reaches the row, and shows that it did: the focus ring, not only a slightly stronger border
    const focused = `document.activeElement.closest(".stations-list .hub-pick")`;
    const ours = `!!${focused}?.textContent.includes("localhost:${station}")`;
    for (let i = 0; i < 20 && !(await run<boolean>(ours)); i++) await key("Tab", "Tab", 9);
    assert.equal(await run<boolean>(ours), true, "Tab reaches our station");
    assert.equal(await run<string>(`getComputedStyle(${focused}).outlineStyle`), "solid", "with the focus ring");
    await run(`${focused}.click()`);
    await until(
      "the station to open",
      `location.search.includes("station=ws") && !document.querySelector(".splash") && !(${picker})`,
      30000,
    );
    assert.equal(new URLSearchParams(await run<string>("location.search")).get("station"), `ws://localhost:${station}`);
  } finally {
    await stop();
  }
});

// A station whose hello takes longer than the 4 s an unknown port gets, as in a container (#616): held still meanwhile,
// it listens and says nothing.
test("a station on record that is slow to answer is waited for, never said not to be there", {
  skip: missing,
  timeout: 120_000,
}, async () => {
  const { page, base, station, run: records, stop } = await start("picker-slow");
  await waitForStation({ PAPERBOAT_RUNTIME_DIR: records }, station);
  const { pid } = (await running({ PAPERBOAT_RUNTIME_DIR: records })).find((s) => s.port === station)!;
  try {
    const { cmd, run, until } = page;
    process.kill(pid, "SIGSTOP");
    await cmd("Page.navigate", { url: `${base}/` });
    await until("Choose a station", picker, 20000);
    const notes = `[...document.querySelectorAll(".stations-note")].map((n) => n.textContent).join(" ")`;
    await sleep(7000);
    assert.match(await run<string>(notes), /Looking on this machine/, "still looking after 7 s");
    process.kill(pid, "SIGCONT");
    await until(
      "our station in the list, with no Look again",
      `[...document.querySelectorAll(".stations-list .hub-pick small")].some((e) => e.textContent === "localhost:${station}")`,
      20000,
    );
  } finally {
    process.kill(pid, "SIGCONT"); // a process held still doesn't end
    await stop();
  }
});

// #1157: every window has a scratchpad, on a port of its page server's own: whatever else runs on this computer, and
// whoever else serves a page. A window on a folder opens on it without asking, its server's list has no other window's
// (#574), and it ends with its server.
test("each window opens on a scratchpad of its own, without asking, which ends with its page server", {
  skip: missing,
  timeout: 240_000,
}, async () => {
  const tmp = tempDir("own");
  const folder = path.join(tmp, "flows");
  fs.mkdirSync(folder);
  fs.writeFileSync(
    path.join(folder, "one.psf"),
    `${JSON.stringify({ paperboat: 1, station: { name: "scratchpad" }, flow: { nodes: [{ id: "c1", type: "constant", params: {}, pos: [0, 0] }], edges: [] } })}\n`,
  );
  const records = fs.mkdtempSync("/tmp/pbrt-e2e-");
  const env = {
    ...process.env,
    HOME: path.join(tmp, "home"),
    PAPERBOAT_HOME: path.join(tmp, "home"),
    PAPERBOAT_ROOT: ROOT,
    PAPERBOAT_BIN: "/bin/false",
    PAPERBOAT_RUNTIME_DIR: records,
    PAPERBOAT_NO_SCRATCHPAD: "0", // the harness's "1" keeps a page server's scratchpad from the other tests
  };
  const kids: ChildProcess[] = [];
  const webs = [await port(), await port()];
  const servers = webs.map((web) => spawnServer(web, folder, env));
  kids.push(...servers);
  const pages: Awaited<ReturnType<typeof connect>>[] = [];
  const onStationPage = `!!document.querySelector(".station-page")?.textContent.includes("Scratchpad") && !document.querySelector(".splash")`;
  const listed = `fetch("/__paperboat/stations").then((r) => r.json()).then((l) => JSON.stringify(l.map((s) => s.port)))`;
  try {
    const pads: number[] = [];
    for (const [i, web] of webs.entries()) {
      await waitForServer(web, 60_000);
      const at = path.join(tmp, `browser-${i}`);
      fs.mkdirSync(at);
      const chromium = spawnBrowser(at);
      kids.push(chromium);
      const page = await connect(chromium);
      pages.push(page);
      await page.cmd("Page.navigate", { url: `http://127.0.0.1:${web}/` });
      await page.until("the scratchpad's station page", onStationPage, 30000);
      assert.equal(await page.run<boolean>(`!!(${picker})`), false, "nothing asks for a station");
      pads.push(Number(await page.run<string>("document.documentElement.dataset.station")));
      assert.deepEqual(JSON.parse(await page.run<string>(listed)), [pads[i]], "its own, and no other window's");
    }
    assert.notEqual(pads[0], pads[1]);
    assert.ok(!pads.includes(51301), String(pads));

    // a flow that names the scratchpad opens on the window's own
    await pages[0].cmd("Page.navigate", { url: `http://127.0.0.1:${webs[0]}/?open=:one.psf` });
    await pages[0].until(
      "the flow",
      `!!document.querySelector(".react-flow__node") && !document.querySelector(".splash")`,
      30000,
    );
    assert.equal(await pages[0].run<boolean>(`!!(${picker})`), false);
    assert.doesNotMatch(await pages[0].run<string>("document.body.innerText"), /Can't find/);

    // its server ends: its scratchpad with it, the other's stays
    servers[0].kill();
    await waitFor("its scratchpad to end", async () => !(await hello(`ws://127.0.0.1:${pads[0]}`)), 20_000);
    assert.ok(await hello(`ws://127.0.0.1:${pads[1]}`), "the other window's is there");

    // started again, the server's scratchpad has the port it had, so an address that holds it stays good
    kids.push(spawnServer(webs[0], folder, env));
    await waitFor("its scratchpad again", () => hello(`ws://127.0.0.1:${pads[0]}`), 30_000);
  } finally {
    for (const page of pages.slice(1)) page.close();
    await stopAll(kids, pages[0]);
    // paperboatd ends what the servers started, then goes itself
    const own = { PAPERBOAT_RUNTIME_DIR: records };
    await waitFor("what they started to end", async () => !(await running(own)).length, 20_000).finally(async () => {
      const daemon = await control(own);
      await daemon.ask("shutdown").finally(() => daemon.close());
    });
    removeTemp(records);
    removeTemp(tmp);
  }
});

// While the station a window started is still on its way, another Simplicial's can take its port: the window took that
// one's flow and runs for its own, without a word (#609).
test("a window waiting for the station it started doesn't take another Simplicial's on its port", {
  skip: missing,
  timeout: 120_000,
}, async () => {
  const { page, base, folder, env, stop } = await start("waits");
  const theirs = fs.mkdtempSync("/tmp/pbrt-e2e-");
  const at = await port();
  const other = spawnStation(at, folder, { ...env, PAPERBOAT_RUNTIME_DIR: theirs });
  const stations = [other];
  try {
    await waitFor("the other's station", () => hello(`ws://127.0.0.1:${at}`), 30_000);
    const { cmd, run, until } = page;
    const asked = new URLSearchParams({ station: `ws://localhost:${at}`, start: JSON.stringify({ name: "tiny" }) });
    await cmd("Page.navigate", { url: `${base}/?${asked}` });
    await until("the window to wait", `document.querySelector(".splash")`, 20000);
    await sleep(4000); // it asks each second, and the splash hands over within one
    assert.ok(await run<boolean>(`!!document.querySelector(".splash")`), "still waiting for its own");
    // the other's gone, and its own is there
    await stopAll([other]);
    stations.push(spawnStation(at, folder, env));
    await until("its own station", `!document.querySelector(".splash") && document.querySelector(".pg-flow")`, 30000);
  } finally {
    await stopAll(stations);
    await stop();
    removeTemp(theirs);
  }
});

test("opening a .psf goes to its flow and never asks for a station", { skip: missing, timeout: 120_000 }, async () => {
  const { page, base, station, stop } = await start("psf");
  try {
    const { cmd, run, until } = page;
    const flowHead = `document.querySelector(".pg-flow .sum")?.textContent ?? ""`;
    // watch the whole way in: the picker never shows, not even for a frame
    await cmd("Page.addScriptToEvaluateOnNewDocument", {
      source: `addEventListener("DOMContentLoaded", () => new MutationObserver(() => {
      if (${picker}) sessionStorage.setItem("asked", "1"); }).observe(document.body, { childList: true, subtree: true }))`,
    });
    // where opening a .psf lands (switchTo, after the flow's station is found): its station and the file. Not ?open= alone:
    // the find by name would take whatever scratchpad runs on this machine first, the owner's too
    await cmd("Page.navigate", { url: `${base}/?station=ws://localhost:${station}&open=:one.psf` });
    await until("the flow to open", `(${flowHead}).startsWith("one.psf")`, 40000);
    await sleep(1500); // the picker would ask in this time: it must not
    assert.equal(
      await run<boolean>(`!!sessionStorage.getItem("asked") || !!(${picker})`),
      false,
      "no Choose a station",
    );
    assert.equal(
      new URLSearchParams(await run<string>("location.search")).get("station"),
      `ws://localhost:${station}`,
      "on the flow's station",
    );
  } finally {
    await stop();
  }
});

test("an example's window opens on its own station, never the picker, and a reload finds it again", {
  skip: missing,
  timeout: 240_000,
}, async () => {
  const { page, base, station, example, run: records, stop } = await start("example", { example: "cpp" });
  try {
    const { cmd, run, until } = page;
    await cmd("Page.addScriptToEvaluateOnNewDocument", {
      source: `addEventListener("DOMContentLoaded", () => new MutationObserver(() => {
      if (${picker}) sessionStorage.setItem("asked", "1"); }).observe(document.body, { childList: true, subtree: true }))`,
    });
    // as `paperboat example open` opens its window: the page's server on the example's folder, ?example= and nothing more
    await cmd("Page.navigate", { url: `${base}/?example=simplicial/scratchpad&name=Scratchpad` });
    await until(
      "the example on a station",
      `location.search.includes("station=ws") && !document.querySelector(".splash")`,
      90000,
    );
    await until(
      "its banner",
      `[...document.querySelectorAll("[role=note]")].some((n) => n.textContent.includes("read-only"))`,
      20000,
    );
    const q = new URLSearchParams(await run<string>("location.search"));
    assert.notEqual(q.get("station"), `ws://localhost:${station}`, "its own station, not the one running");
    assert.match(q.get("start") ?? "", /"path":"scratchpad"/, `started from the example's folder: ${q}`);
    assert.equal(q.get("example"), "simplicial/scratchpad", "still the example");
    assert.equal(
      await run<boolean>(`!!sessionStorage.getItem("asked") || !!(${picker})`),
      false,
      "no Choose a station",
    );

    // loaded again, three times: the station running for the example, never one more (the review of #100)
    const url = `${base}/?example=simplicial/scratchpad&name=Scratchpad`;
    for (let i = 0; i < 3; i++) {
      await cmd("Page.navigate", { url });
      await until(
        `load ${i + 2} on a station`,
        `location.search.includes("station=ws") && !document.querySelector(".splash")`,
        60000,
      );
      assert.equal(
        new URLSearchParams(await run<string>("location.search")).get("station"),
        q.get("station"),
        `load ${i + 2}: the same station`,
      );
    }
    const ours = (await running({ PAPERBOAT_RUNTIME_DIR: records })).filter((s) => s.cwd === example);
    assert.equal(ours.length, 1, `one station for the example: ${ours.map((s) => s.port).join(", ")}`);
  } finally {
    await stop();
  }
});

// A python example (#100's smoke run): its runtime from our paperboatd, the station says hello and runs; and when paperboatd
// can't give one, the window says why instead of waiting on the station for ever.
// One built from Paperboat's source for the list of what runs (scripts/build_pbr_service.sh) has no runtime beside it,
// where paperboatd looks for them.
const hasRuntimes = (daemon: string) => {
  if (!fs.existsSync(daemon)) return false;
  const bin = path.dirname(fs.realpathSync(daemon));
  return [path.join(bin, "..", "share", "paperboat", "runtimes"), path.join(bin, "runtimes")].some(fs.existsSync);
};
const needsDaemon =
  missing || (!hasRuntimes(PAPERBOATD) && "no paperboatd with its runtimes: install Paperboat or set PAPERBOATD");
test("a python example's window opens on its own station, and it runs", {
  skip: needsDaemon,
  timeout: 240_000,
}, async () => {
  const { page, base, run: daemonDir, stop } = await start("example-py", { daemon: true, example: "python" });
  try {
    const { cmd, run, until, key } = page;
    await cmd("Page.navigate", { url: `${base}/?example=simplicial/remote-python&name=Remote` });
    await until(
      "the example on its station",
      `location.search.includes("station=ws") && !document.querySelector(".splash")`,
      180000,
    );
    await until("remote-python's hello", `document.body.innerText.includes("remote-python")`, 20000);
    assert.match(
      new URLSearchParams(await run<string>("location.search")).get("start") ?? "",
      /"path":"remote-python"/,
    );
    assert.ok(fs.readdirSync(path.join(daemonDir, "state", "leases")).length > 0, "a lease from our paperboatd");
    await until("the starter taken", `document.querySelector(".pg-flow [data-taken]")`);
    await key("r", "KeyR", 82, 2);
    await until(
      "the run to end",
      `document.querySelector(".run-status.status-done, .run-status.status-failed")`,
      60000,
    );
    assert.equal(
      await run<boolean>(`!!document.querySelector(".run-status.status-done")`),
      true,
      "the run is done, not failed",
    );
  } finally {
    await stop();
  }
});

test("a python example whose runtime paperboatd can't start says so", {
  skip: needsDaemon,
  timeout: 120_000,
}, async () => {
  const { page, base, stop } = await start("example-nort", { daemon: "broken", example: "python" });
  try {
    const { cmd, until } = page;
    await cmd("Page.navigate", { url: `${base}/?example=simplicial/remote-python&name=Remote` });
    await until(
      "it says it didn't start, and why",
      // paperboat's words: before 0.9.0 "no backend can run python@3.12: podman: …"; from it one sentence,
      // "python 3.12 can't run here, as podman is installed but not running: start podman" (paperboat#620)
      `document.body.innerText.includes("didn't start") && (document.body.innerText.includes("no backend can run python") || /python \\S+ can't run here, as /.test(document.body.innerText))`,
      60000,
    );
  } finally {
    await stop();
  }
});

// A station's file that waits as it loads (#607): the window names the file and, once that takes long, says for how long,
// with the kit's way to the log beside it (which a line that changes each second mustn't keep from coming).
test("a python station whose file hangs as it loads: the window says which file and for how long", {
  skip: needsDaemon,
  timeout: 240_000,
}, async () => {
  const { page, base, example, stop } = await start("example-hang", { daemon: true, example: "python" });
  try {
    const { cmd, until } = page;
    fs.appendFileSync(path.join(example, "station.py"), "\nimport time\n\ntime.sleep(10**6)\n");
    await cmd("Page.navigate", { url: `${base}/?example=simplicial/remote-python&name=Remote` });
    await until("the file named", `document.body.innerText.includes("Loading station.py")`, 180000);
    await until("how long", `/It has been running for 0:\\d\\d/.test(document.body.innerText)`, 30000);
    await until("the log", `document.body.innerText.includes("Show log")`, 20000);
  } finally {
    await stop();
  }
});

// Picking a package there asks for its start: a Python one is tried, not left waiting for a person. Without paperboatd,
// so that CI runs it: the start fails, for that reason alone.
test("with no file, a Python package picked in Open .pst… is started, not left waiting", {
  skip: needsDaemon,
  timeout: 120_000,
}, async () => {
  const { page, base, folder, env, stop } = await start("pst-asked", { daemon: "broken" });
  try {
    const { cmd, run, until, click, key } = page;
    const pst = path.join(folder, "remote-python-0.1.0.pst");
    const packed = spawnSync(ENGINE, ["pack", path.join(ROOT, "engine/tests/remote-stations/python")], {
      cwd: folder,
      env,
      encoding: "utf8",
    });
    assert.ok(fs.existsSync(pst), `pack: ${packed.stdout}${packed.stderr}`);
    await cmd("Page.navigate", { url: `${base}/` });
    await until("Choose a station", picker, 20000);
    await click(".stations-window .key", "Open .pst");
    await until("the path to type", `document.querySelector('input[aria-label$="path"]')`);
    await run(`document.querySelector('input[aria-label$="path"]').select()`);
    await cmd("Input.insertText", { text: pst });
    await key("Enter", "Enter", 13);
    await until("the start's end", `document.body.innerText.includes("didn't start")`, 60000);
    const said = await run<string>("document.body.innerText");
    assert.ok(!said.includes("waits for you"), said);
  } finally {
    await stop();
  }
});

// Opened by its address, nobody asked: a Python package waits, and says so, not that it failed. With a paperboatd that
// can't give a runtime, as above: the key asks for the start, which then fails for that reason.
test("a station package opened by its address that waits says so, with the key that starts it", {
  skip: needsDaemon,
  timeout: 120_000,
}, async () => {
  const { page, base, folder, env, stop } = await start("pst-waits", { daemon: "broken" });
  try {
    const { cmd, run, until, click } = page;
    const packed = spawnSync(ENGINE, ["pack", path.join(ROOT, "engine/tests/remote-stations/python")], {
      cwd: folder,
      env,
      encoding: "utf8",
    });
    assert.ok(fs.existsSync(path.join(folder, "remote-python-0.1.0.pst")), `pack: ${packed.stdout}${packed.stderr}`);
    await cmd("Page.navigate", { url: `${base}/?open=:remote-python-0.1.0.pst` });
    await until("it says it waits", `document.body.innerText.includes("remote-python-0.1.0 is not started")`, 60000);
    const said = await run<string>("document.body.innerText");
    assert.ok(said.includes("This station waits for you to start it."), said);
    assert.ok(!/didn't start|Retry/.test(said), said);
    await click(".splash-more .key", "Start station");
    await until("the start's end", `document.body.innerText.includes("didn't start")`, 60000);
  } finally {
    await stop();
  }
});

// A python station's runtime comes from paperboatd (as remote_test.cpp's), our own: skipped where it isn't installed (CI).
test("with no file, Open .pst… on a station package opens its station", {
  skip: needsDaemon,
  timeout: 240_000,
}, async () => {
  const { page, base, folder, env, run: daemonDir, stop } = await start("pst", { daemon: true });
  try {
    const { cmd, run, until, click, key } = page;
    // a .pst as Articula's Export station… makes one: the remote test station (python), packed
    const pst = path.join(folder, "remote-python-0.1.0.pst");
    const packed = spawnSync(ENGINE, ["pack", path.join(ROOT, "engine/tests/remote-stations/python")], {
      cwd: folder,
      env,
      encoding: "utf8",
    });
    assert.ok(fs.existsSync(pst), `pack: ${packed.stdout}${packed.stderr}`);
    await cmd("Page.navigate", { url: `${base}/` });
    await until("Choose a station", picker, 20000);
    await click(".stations-window .key", "Open .pst");
    // no hub and no Paperboat window here: the path typed
    await until("the path to type", `document.querySelector('input[aria-label$="path"]')`);
    await run(`document.querySelector('input[aria-label$="path"]').select()`);
    await cmd("Input.insertText", { text: pst });
    await key("Enter", "Enter", 13);
    await until(
      "the station to open",
      `location.search.includes("station=ws") && !document.querySelector(".splash") && !(${picker})`,
      180000,
    );
    await until("remote-python's hello", `document.body.innerText.includes("remote-python")`, 20000);
    // its runtime is a lease of our paperboatd's, not of one the developer runs; paperboatd takes it on its own time
    await waitFor(
      "a lease from our paperboatd",
      () => fs.readdirSync(path.join(daemonDir, "state", "leases")).length > 0,
    );
    // and the picker lists it next time, as a .pst opened lately
    await cmd("Page.navigate", { url: `${base}/` });
    await until("Choose a station again", picker, 20000);
    await until(
      "the recent .pst",
      `[...document.querySelectorAll(".stations-list .hub-pick")].some((b) => b.title === ${JSON.stringify(pst)})`,
      10000,
    );
  } finally {
    await stop();
  }
});

// A station host built with an older Simplicial lists no engine name in paperboatd (only the starter's `name`):
// the picker must still show it from `/__paperboat/stations` and connect when chosen.
test("a station whose host lists no engine name is still shown and connects", {
  skip: missing,
  timeout: 120_000,
}, async () => {
  const tmp = tempDir("unnamed");
  const folder = path.join(tmp, "flows");
  fs.mkdirSync(folder);
  const run = fs.mkdtempSync("/tmp/pbrt-e2e-");
  const env = {
    ...process.env,
    HOME: path.join(tmp, "home"),
    PAPERBOAT_HOME: path.join(tmp, "home"),
    PAPERBOAT_ROOT: ROOT,
    PAPERBOAT_BIN: "/bin/false",
    PAPERBOAT_RUNTIME_DIR: run,
    PAPERBOAT_NO_SCRATCHPAD: "1",
  };
  const station = await port();
  const stationProc = spawnStation(station, folder, env);
  const daemon = net.createServer((s) => {
    s.on("error", () => {});
    let buf = "";
    s.on("data", (d) => {
      buf += String(d);
      const lines = buf.split("\n");
      buf = lines.pop() ?? "";
      for (const line of lines.filter(Boolean)) {
        const msg = JSON.parse(line) as { id?: number; op: string };
        if (msg.id === undefined) continue;
        if (msg.op === "station.list") {
          s.write(
            `${JSON.stringify({
              id: msg.id,
              ok: true,
              result: [
                {
                  port: station,
                  pid: stationProc.pid,
                  state: "running",
                  name: "scratchpad",
                  engine: "",
                  domain: "scratchpad",
                  dir: folder,
                  cwd: folder,
                },
              ],
            })}\n`,
          );
        } else {
          answerAsPaperboatd(s, Buffer.from(`${line}\n`));
        }
      }
    });
  });
  await new Promise<void>((up) => daemon.listen(path.join(run, "control.sock"), up));
  const web = await port();
  const server = spawnServer(web, folder, env);
  const chromium = spawnBrowser(tmp);
  const kids = [stationProc, server, chromium];
  let page: Awaited<ReturnType<typeof connect>> | undefined;
  try {
    await waitFor("our station", () => hello(`ws://127.0.0.1:${station}`), 30_000);
    await waitForServer(web, 60_000);
    page = await connect(chromium);
    const { cmd, run: js, until } = page;
    await cmd("Page.navigate", { url: `http://127.0.0.1:${web}/` });
    await until("Choose a station", picker, 20_000);
    await until(
      "unnamed station in the list",
      `[...document.querySelectorAll(".stations-list .hub-pick")].some((b) => b.textContent.includes("localhost:${station}"))`,
      20_000,
    );
    await js(
      `[...document.querySelectorAll(".stations-list .hub-pick")].find((b) => b.textContent.includes("localhost:${station}")).click()`,
    );
    await until(
      "the station to open",
      `location.search.includes("station=ws") && !document.querySelector(".splash") && !(${picker})`,
      30_000,
    );
    assert.equal(new URLSearchParams(await js<string>("location.search")).get("station"), `ws://localhost:${station}`);
  } finally {
    await stopAll(kids, page);
    await new Promise<void>((r) => daemon.close(() => r()));
    removeTemp(run);
    removeTemp(tmp);
  }
});
