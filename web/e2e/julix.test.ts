// End to end: Julix's variables with no station running (the owner's report on #80). Julix finds the page's server by
// its record in paperboat's runtime dir, as it finds a station, and sends it `variables.set` (server/share.ts). The
// page shows them From Julix with no station; a station started later gets them from the page (Julix never heard of
// it): the dropdown lists k, a click binds it, and a run uses its value.
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { test } from "node:test";
import { missing, running, spawnStation, startApp, tempDir, testEnv, waitFor } from "./harness.ts";

test("Julix's variables reach the page with no station, and a station started later runs with them", {
  skip: missing,
  timeout: 180_000,
}, async () => {
  const tmp = tempDir("julix");
  const folder = path.join(tmp, "flows");
  fs.mkdirSync(folder);
  fs.writeFileSync(
    path.join(folder, "live.psf"),
    `${JSON.stringify(
      {
        paperboat: 1,
        station: { name: "scratchpad" },
        flow: {
          nodes: [
            { id: "c1", type: "constant", params: {}, pos: [0, 0] },
            { id: "d1", type: "display", params: {}, pos: [200, 0] },
          ],
          edges: [{ from: ["c1", "y"], to: ["d1", "in"] }],
        },
        run: { duration: 0.2 },
      },
      null,
      2,
    )}\n`,
  );
  // a runtime dir of its own (#97): the records Julix reads are this test's only
  const RECORDS = path.join(tmp, "run");
  const env = testEnv(tmp, { PAPERBOAT_RUNTIME_DIR: RECORDS });
  // no station yet: one starts later, on app.station
  const app = await startApp(tmp, { folder, env, station: false });
  const { page, station, web, base } = app;
  let julix: WebSocket | undefined;
  try {
    const { cmd, run, until, mouse, key, click } = page;

    // Julix, as server/share.ts: what runs (the page's server is a session of its own), a socket to it,
    // `variables.set` with its source. No station runs.
    const mine = () => running(env, "session.list").then((l) => l.find((s) => s.port === web));
    await waitFor("the page server's session", async () => !!(await mine()), 4000);
    const r = (await mine())!;
    assert.equal(r.app, "simplicial");
    assert.equal(r.pid, app.kids[0].pid);
    assert.deepEqual(
      ((await (await fetch(`${base}/__paperboat/stations`)).json()) as { port: number }[]).filter(
        (s) => s.port === web,
      ),
      [],
      "no station list has it",
    );
    julix = new WebSocket(`ws://127.0.0.1:${web}/__paperboat/share`);
    await new Promise((ok, no) => {
      julix!.onopen = ok;
      julix!.onerror = no;
    });
    julix.send(
      JSON.stringify({
        type: "variables.set",
        source: "julix",
        variables: [
          { name: "k", type: "number", value: 2.5 },
          { name: "x", type: "number", value: 1 },
        ],
      }),
    );

    // the flow with no station: From Julix lists k
    const fromJulix = `[...document.querySelectorAll('.var-group[aria-label="From Julix"] .var-row-name b')].map((b) => b.textContent)`;
    await cmd("Page.navigate", { url: `${base}/?open=:live.psf&nostation=1` });
    await until("k From Julix, with no station", `${fromJulix}.includes("k")`, 40000);

    // a station starts (Julix never hears of it: it sends to the page's server only); the page hands it Julix's k
    app.kids.push(spawnStation(station, folder, env));
    await waitFor(
      "the station to answer",
      () => fetch(`http://127.0.0.1:${station}/variables.remote`).then(() => true),
      20_000,
      250,
    );
    await cmd("Page.navigate", { url: app.url("live.psf") });
    await until(
      "the flow on its station",
      `(document.querySelector(".pg-flow .sum")?.textContent ?? "").includes("2 blocks")`,
      40000,
    );
    // the station's live variables, read as a program reads them (no page may: #175)
    const stationHas = (what: string, ok: (vars: { name: string; value?: unknown }[]) => boolean) =>
      waitFor(
        what,
        async () =>
          ok(
            (
              (await (await fetch(`http://127.0.0.1:${station}/variables.remote`)).json()) as {
                variables: { name: string; value?: unknown }[];
              }
            ).variables,
          ),
        20_000,
      );
    await stationHas("the station to have k from the page", (vars) =>
      vars.some((v) => v.name === "k" && v.value === 2.5),
    );

    // the dropdown: c1's value field, ↓ lists k, a click binds it; a run shows 2.5
    const field = `document.querySelector('.react-flow__node[data-id="c1"] [aria-label="value"]')`;
    const hint = `[...document.querySelectorAll(".param-hint")].find((h) => h.querySelector("b").textContent === "k")`;
    const plate = `document.querySelector('.react-flow__node[data-id="c1"] .plate')`;
    await until("c1's plate", plate);
    await until("the flow taken", `document.querySelector(".pg-flow [data-taken]")`);
    await mouse(plate, 2);
    await until("c1's card", field);
    await mouse(field);
    await until("the field focused", `document.activeElement === ${field}`);
    await key("ArrowDown", "ArrowDown", 40);
    await until("k in the dropdown", hint);
    await mouse(hint);
    await key("Enter", "Enter", 13);
    await until("c1 bound to k", `${field}?.value === "k" && ${field}.classList.contains("bound")`);
    await key("Escape", "Escape", 27);
    await key("r", "KeyR", 82, 2);
    await until(
      "the run to end",
      `document.querySelector(".run-status.status-done, .run-status.status-failed")`,
      40000,
    );
    assert.equal(await run<boolean>(`!!document.querySelector(".run-status.status-done")`), true);
    await until("the Display", `document.querySelector(".display output")?.textContent.trim() === "2.5"`);

    // a new variable leaves Julix's names to Julix: its x stays the one that is used
    await click(`.panel[aria-label="Variables"] .key`, "Variable");
    const names = `[...document.querySelectorAll(".var-list .var-row-name b")].map((b) => b.textContent).join()`;
    await until("the new variable", `${names}.split(",").length === 3`);
    assert.equal(await run(names), "x_2,k,x");

    // Julix quits: the page's server drops its list, and the page takes it back from the station
    julix.close();
    await stationHas("k gone from the station", (vars) => !vars.some((v) => v.name === "k"));
    assert.deepEqual(page.errors, []);
  } finally {
    julix?.close();
    await app.end();
    try {
      const left = async () => (await running(env, "session.list")).some((s) => s.port === web);
      await waitFor("the page server's session to go with it", async () => !(await left()), 10_000);
    } finally {
      await app.stop();
    }
  }
});
