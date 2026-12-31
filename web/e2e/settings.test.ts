// settings.json through the page server (paperboat-ui#124): GET is the file as it is; POST a patch, written by
// `paperboat settings set` (here a stand-in that writes down what it was given); a socket is sent the file as it is,
// then at each change (the page's live settings); index.html comes with <html data-theme> from the file. Read
// through `paperboat settings` too (the one reader; here the stand-in prints the file).
import assert from "node:assert/strict";
import { spawn } from "node:child_process";
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { test } from "node:test";
import { ENGINE, endsWithUs, PAGE, port } from "./harness.ts";

const missing = !fs.existsSync(ENGINE)
  ? "no engine build (cmake --build engine/build)"
  : !fs.existsSync(PAGE)
    ? "no page build (npm run build)"
    : false;

test("settings: the file as it is, a patch through the CLI, each change over a socket, the first frame's theme", {
  skip: missing,
  timeout: 90_000,
}, async () => {
  const tmp = fs.realpathSync(fs.mkdtempSync(path.join(os.tmpdir(), "simplicial-settings-")));
  const home = path.join(tmp, "home"),
    file = path.join(home, "settings.json"),
    cli = path.join(tmp, "paperboat"),
    said = path.join(tmp, "said"),
    // the server's folder is beside the stand-in paperboat, never around it: nothing in an opened folder is a tool
    folder = path.join(tmp, "lab");
  fs.mkdirSync(home);
  fs.mkdirSync(folder);
  fs.writeFileSync(file, JSON.stringify({ version: 1, rev: 3, theme: "dark", "simplicial.minimap": false }));
  // settings set: what it was given (its arguments, then its stdin) written down; a patch saying "hang" never answers
  fs.writeFileSync(
    cli,
    `#!/bin/sh\n[ "$*" = "settings --json" ] && { cat ${file}; exit 0; }\n[ "$1 $2" = "settings set" ] && { echo "$*" > ${said}; cat >> ${said}; grep -q hang ${said} && exec sleep 60; echo '{}'; exit 0; }\necho '[]'\n`,
    { mode: 0o755 },
  );
  const web = await port(),
    base = `http://127.0.0.1:${web}`;
  const env = { ...process.env, PAPERBOAT_HOME: home, PAPERBOAT_BIN: cli, PAPERBOAT_NO_SCRATCHPAD: "1" };
  const server = endsWithUs(
    spawn(ENGINE, ["web", "start", "--port", String(web), "--host", "127.0.0.1", "--folder", folder], {
      cwd: folder,
      env,
      stdio: "ignore",
    }),
  );
  let socket: WebSocket | undefined;
  try {
    for (let i = 0; i < 100; i++) {
      if (
        await fetch(`${base}/__paperboat/settings`).then(
          (r) => r.ok,
          () => false,
        )
      )
        break;
      await new Promise((r) => setTimeout(r, 100));
    }
    const get = async (q = "") => (await fetch(`${base}/__paperboat/settings${q}`)).json();
    assert.deepEqual(await get(), { version: 1, rev: 3, theme: "dark", "simplicial.minimap": false }); // as it is
    assert.match(await (await fetch(`${base}/`)).text(), /<html[^>]* data-theme="dark"/);

    // a patch: handed to the CLI (its lock), the server's own writer gone
    const r = await fetch(`${base}/__paperboat/settings`, {
      method: "POST",
      headers: { "content-type": "application/json", "X-Paperboat-Page": "1" },
      body: JSON.stringify({ "simplicial.minimap": true }),
    });
    assert.equal(r.status, 200, await r.clone().text());
    assert.equal(fs.readFileSync(said, "utf8"), 'settings set --json\n{"simplicial.minimap":true}'); // the patch on stdin
    const post = (body: object) =>
      fetch(`${base}/__paperboat/settings`, {
        method: "POST",
        headers: { "content-type": "application/json", "X-Paperboat-Page": "1" },
        body: JSON.stringify(body),
      });
    // a patch past an argument's 128 KiB goes through
    assert.equal((await post({ "editor.themes": { mine: { base: "x".repeat(200_000) } } })).status, 200);
    assert.equal(fs.readFileSync(said, "utf8").length > 200_000, true);
    // a CLI that never answers: its own error, in 10 s
    const sent = Date.now(),
      hung = await post({ hang: true });
    assert.equal(hung.status, 504);
    assert.match(await hung.text(), /no answer in 10 s/);
    assert.ok(Date.now() - sent < 15_000);

    // the page's live settings: a socket, never a request that is held
    assert.equal((await fetch(`${base}/__paperboat/settings/events`)).status, 426);
    const heard: { rev: number; theme: string }[] = [];
    socket = new WebSocket(`ws://127.0.0.1:${web}/__paperboat/settings/events`);
    socket.onmessage = ({ data }) => {
      if (String(data).startsWith("data: ")) heard.push(JSON.parse(String(data).slice(6)));
    };
    const next = async (n: number) => {
      for (let i = 0; i < 200 && heard.length < n; i++) await new Promise((z) => setTimeout(z, 50));
      return heard[n - 1];
    };
    const write = (doc: object) => {
      fs.writeFileSync(`${file}.t`, JSON.stringify(doc));
      fs.renameSync(`${file}.t`, file);
    };
    assert.equal((await next(1))?.theme, "dark"); // the file as it is, at once
    write({ version: 1, rev: 4, theme: "light" });
    assert.equal((await next(2))?.theme, "light");
    write({ version: 1, rev: 4, theme: "dark", "simplicial.minimap": true }); // a hand edit keeps the rev
    assert.equal((await next(3))?.["rev"], 4);
    assert.equal(heard.length, 3, "one message a change");
  } finally {
    socket?.close();
    server.kill();
    fs.rmSync(tmp, { recursive: true, force: true });
  }
});
