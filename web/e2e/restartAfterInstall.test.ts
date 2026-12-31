// End to end: after a toolkit is installed, a station that takes it starts again by itself, at once while nothing runs,
// else when the run ends, and the page says which. The flow on the canvas stays. Paperboat and paperboatd are stand-ins.
import assert from "node:assert/strict";
import fs from "node:fs";
import net from "node:net";
import path from "node:path";
import { test } from "node:test";
import { answerAsPaperboatd, missing, startApp, tempDir, testEnv, waitFor } from "./harness.ts";

test("an installed toolkit starts the station again by itself, or when the run ends", {
  skip: missing || (process.platform === "win32" && "a Unix socket"),
  timeout: 240_000,
}, async () => {
  const tmp = tempDir("restart-after-install"),
    folder = path.join(tmp, "work"),
    run = path.join(tmp, "run"),
    cli = path.join(tmp, "paperboat");
  for (const dir of [folder, run]) fs.mkdirSync(dir);
  fs.writeFileSync(
    path.join(folder, "one.psf"),
    `${JSON.stringify({
      paperboat: 1,
      station: { name: "scratchpad" },
      flow: { nodes: [{ id: "sine", type: "sine", pos: [0, 0] }], edges: [] },
      run: { duration: 600, speed: 1 },
    })}\n`,
  );
  fs.writeFileSync(
    cli,
    `#!/bin/sh\ncase "$*" in "list --json"|"toolkit list --json") echo '[]' ;; *) exit 1 ;; esac\n`,
    {
      mode: 0o755,
    },
  );
  // paperboatd's place: every station process that follows it subscribes anew, so a new one is a station started again
  const told = new Set<net.Socket>();
  let stations = 0;
  const daemon = net.createServer((s) => {
    s.on("error", () => {});
    s.on("close", () => told.delete(s));
    s.on("data", (d) => {
      answerAsPaperboatd(s, d);
      if (!String(d).includes('"subscribe"') || told.has(s)) return;
      told.add(s);
      stations++;
    });
  });
  await new Promise<void>((up) => daemon.listen(path.join(run, "control.sock"), up));
  const installed = (version: string) => {
    const event = {
      event: "packages.changed",
      from: "launcher",
      added: [{ kind: "toolkit", name: "acme", version }],
      removed: [],
      packages: [],
    };
    for (const s of told) s.write(`${JSON.stringify(event)}\n`);
  };
  const env = testEnv(tmp, { PAPERBOAT_BIN: cli, PAPERBOAT_RUNTIME_DIR: run });
  const app = await startApp(tmp, { folder, env });
  try {
    const { run: js, until, key, cmd, settled } = app.page;
    const status = `document.querySelector(".run-state")?.dataset.status`,
      nodes = `document.querySelectorAll(".react-flow__node").length`,
      says = (words: string) =>
        `[...document.querySelectorAll(".toast")].some((t) => t.textContent.includes("${words}"))`;
    const search = async (text: string) => {
      await key("k", "KeyK", 75, 2);
      await until("the search", `document.querySelector(".search input")`);
      await cmd("Input.insertText", { text });
      await settled();
      await key("Enter", "Enter", 13);
      await until("the search closed", `!document.querySelector(".search")`);
    };
    await cmd("Page.navigate", { url: app.url("one.psf") });
    await until("the flow", `document.querySelector(".react-flow__node")`, 40_000);
    await waitFor("the station to follow paperboatd", () => stations === 1);
    await search("gain"); // a change no file has yet
    await until("the block added", `${nodes} === 2`);

    installed("1.0.0");
    await until("what the page says", says("its blocks come in a moment"));
    await app.shot("restart-itself");
    await waitFor("the station started again", () => stations === 2, 60_000);
    // back: a run starts, of the flow as it was
    for (let i = 0; i < 40 && (await js<string>(status)) !== "running"; i++) {
      await key("r", "KeyR", 82, 2);
      await new Promise((r) => setTimeout(r, 500));
    }
    await until("the run", `${status} === "running"`, 20_000);
    assert.equal(await js<number>(nodes), 2);

    installed("1.1.0");
    await until("what the page says", says("its blocks come when the run ends"));
    await app.shot("restart-after-run");
    await new Promise((r) => setTimeout(r, 3000));
    assert.equal(stations, 2, "a station that runs is left alone");
    assert.equal(await js<string>(status), "running");
    await search("cancel");
    await waitFor("the station started again after the run", () => stations === 3, 60_000);
    await until("the flow as it was", `${nodes} === 2`);
  } finally {
    await app.stop();
    daemon.close();
  }
});
