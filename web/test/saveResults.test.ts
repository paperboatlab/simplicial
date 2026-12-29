// Save results… (simplicial#466): what the dialog offers, the names it takes, and what it asks Paperboat's results
// service to write.
import assert from "node:assert/strict";
import { test } from "node:test";
import { type PbrClient, pbrClient, writeFrame } from "@paperboatlab/ui/pbr";
import type { RunState } from "../src/engine.ts";
import {
  carriesText,
  everyText,
  nameProblem,
  rangeText,
  resultsName,
  roundRange,
  savedText,
  whyNoResults,
  writeResults,
} from "../src/saveResults.ts";

const kept: RunState = {
  id: "run-1",
  progress: 1,
  status: "done",
  results: {
    spool: "simplicial",
    run: "20261214-101010-000-1-000000-run-1.pbr",
    guaranteed: false,
    tables: 2,
    signals: 6,
  },
};

test("why it can't: a run going, none yet, none kept, an example, no folder; else it can", () => {
  const can = { running: false, root: true, readOnly: "" };
  assert.match(whyNoResults(kept, { ...can, running: true }), /in progress/);
  assert.match(whyNoResults(null, can), /Run the flow first/);
  assert.match(whyNoResults({ ...kept, results: undefined }, can), /weren't kept/);
  // as the station host of an earlier Paperboat says it
  assert.match(whyNoResults({ ...kept, results: { ...kept.results!, run: undefined! } }, can), /Update Paperboat/);
  assert.equal(whyNoResults(kept, { ...can, readOnly: "An example is read-only" }), "An example is read-only");
  assert.match(whyNoResults(kept, { ...can, root: false }), /Open a folder or hub/);
  assert.equal(whyNoResults(kept, can), "");
});

test("the name it offers, and the names it takes", () => {
  assert.equal(resultsName("flows/motor-control.psf"), "runs/motor-control.pbr");
  assert.equal(resultsName(null), "runs/results.pbr");
  assert.equal(nameProblem("runs/motor-step.pbr"), "");
  assert.match(nameProblem("runs/motor.PBR"), /\.pbr/, "the engine takes .pbr as it is written");
  assert.match(nameProblem(""), /name/);
  assert.match(nameProblem("runs/motor.csv"), /\.pbr/);
  assert.match(nameProblem("../motor.pbr"), /in this folder/);
  assert.match(nameProblem("/tmp/motor.pbr"), /in this folder/);
  assert.match(nameProblem("runs//motor.pbr"), /in this folder/);
  assert.match(nameProblem("runs/.motor.pbr"), /hidden/);
});

test("names the engine would refuse with words of its own are refused here first (#574)", () => {
  assert.match(nameProblem("node_modules/motor.pbr"), /node_modules/);
  assert.match(nameProblem("runs/Node_Modules/motor.pbr"), /node_modules/);
  assert.equal(nameProblem("runs/node_modules_old.pbr"), "");
  // a name of 255 bytes is the longest a disk takes; the engine writes it (its temporary name is short), a byte more not
  assert.equal(nameProblem(`runs/${"x".repeat(251)}.pbr`), "");
  assert.match(nameProblem(`runs/${"x".repeat(252)}.pbr`), /255 bytes/);
  assert.equal(nameProblem(`${"d".repeat(255)}/m.pbr`), "");
  assert.match(nameProblem(`${"d".repeat(256)}/m.pbr`), /255 bytes/);
  // bytes, not letters: 2 bytes each
  assert.match(nameProblem(`runs/${"é".repeat(126)}.pbr`), /255 bytes/);
  assert.equal(nameProblem(`runs/${"é".repeat(125)}.pbr`), "");
});

test("a backslash is no folder mark: the engine would name a file with it (#554 S6)", () => {
  assert.match(nameProblem("runs\\motor.pbr"), /with \//);
  assert.match(nameProblem("..\\motor.pbr"), /with \//);
  assert.match(nameProblem("runs/sub\\motor.pbr"), /with \//);
  assert.equal(nameProblem("runs/sub/motor.pbr"), "");
});

test("the file keeps the range the dialog says: the plot's noise is rounded off (#554)", () => {
  const noisy = [0.3999999999999999, 1.6000000000000003] as const;
  assert.deepEqual(roundRange(noisy), [0.4, 1.6]);
  assert.equal(rangeText(noisy), "0.4 – 1.6 s");
  assert.deepEqual(roundRange([0.8, 1.6]), [0.8, 1.6]);
  // never narrower than what is shown: the start down, the stop up
  assert.deepEqual(roundRange([0.4004, 1.6004]), [0.4, 1.61]);
  assert.deepEqual(roundRange([0.123456, 0.1239]), [0.123456, 0.1239]);
  // a range too short for six digits stays as it is, never a start that meets its stop
  assert.deepEqual(roundRange([1e-9, 2e-9]), [1e-9, 2e-9]);
});

/** The service as a page's fetch meets it: `rows` answers what a table has in the asked range; the saves it was asked. */
function service(answers: { rows?: (q: URLSearchParams) => Uint8Array | string; subset?: [number, string, string] }) {
  const asked: Record<string, unknown>[] = [];
  const signal = (id: string, table: string, more = {}) => ({ id, table, type: "f64", columns: [id], ...more });
  const signals = [
    signal("scope.a", "main"),
    signal("scope.b", "main", { columns: ["scope.b[1]", "scope.b[2]"] }),
    signal("scope2", "main"),
    signal("said", "main2", { type: "text" }),
  ];
  const fail = (status: number, code: string, message: string) =>
    Response.json({ error: { code, message } }, { status });
  const fetch = async (url: string | URL | Request, init?: RequestInit) => {
    const at = new URL(String(url), "http://here"),
      q = at.searchParams;
    if (at.pathname.endsWith("/subset")) {
      if (answers.subset) return fail(...answers.subset);
      asked.push(JSON.parse(String(init!.body)));
      return Response.json({ path: "r.pbr" });
    }
    assert.equal(q.get("root"), "spool:simplicial");
    if (q.get("path") !== "s.pbr") return fail(404, "missing", "no file");
    if (at.pathname.endsWith("/results/signals")) return Response.json({ tables: [], signals });
    return new Response(answers.rows!(q) as BodyInit);
  };
  return { asked, client: pbrClient({ fetch }) as PbrClient };
}
const run = { spool: "simplicial", run: "s.pbr" };
const all = { path: "r.pbr", monitors: null, range: null, parameters: true };

test("what is asked: every monitor and the whole run leave theirs out, and a file is replaced only when told to", async () => {
  const { asked, client } = service({
    rows: () => writeFrame([{ id: "scope.a", type: "f64", values: Float64Array.of(1) }]),
  });
  const base = { app: "simplicial", source: run };
  await writeResults(client, run, all);
  await writeResults(client, run, all, true);
  await writeResults(client, run, {
    ...all,
    monitors: ["scope"],
    range: [0.3999999999999999, 1.6000000000000003],
    parameters: false,
  });
  assert.deepEqual(asked, [
    { ...base, to: { path: "r.pbr", over: false } },
    { ...base, to: { path: "r.pbr", over: true } },
    {
      ...base,
      to: { path: "r.pbr", over: false },
      signals: ["scope.a", "scope.b"], // the monitor's own, not another's whose name begins the same
      range: [0.4, 1.6], // the plot's noise is rounded off, as the dialog says it (#554)
      drop_parameters: ["variable", "prop"],
    },
  ]);
});

test("a range with no sample of the monitors chosen is said, and nothing is saved (#574)", async () => {
  const mask = (missing: number) => ({
    id: "scope.a",
    type: "f64" as const,
    values: Float64Array.of(0, 0),
    missing: Uint8Array.of(1, missing),
  });
  const t = { id: "t", type: "f64" as const, values: Float64Array.of(1, 2) };
  const says = async (monitors: string[] | null, rows: (q: URLSearchParams) => Uint8Array | string) => {
    const { asked, client } = service({ rows });
    const why = await writeResults(client, run, { ...all, monitors, range: [1, 2] }).then(
      () => "saved",
      (e: Error & { msg?: string }) => `${e.msg} ${e.message}`,
    );
    assert.equal(asked.length, why === "saved" ? 1 : 0);
    return why;
  };
  const none = "simplicial.msg.results-no-samples No samples between 1 and 2 s";
  assert.equal(await says(["scope"], () => writeFrame([t, mask(1)])), none, "rows of another monitor");
  assert.equal(await says(["scope"], () => writeFrame([{ ...t, values: new Float64Array() }])), none, "no row");
  assert.equal(await says(["scope"], () => writeFrame([t, mask(0)])), "saved");
  assert.equal(await says(["said"], () => "t,said\n1,\n"), none);
  assert.equal(await says(["said"], () => "t,said\n1,\n2,on\n"), "saved");
  // every monitor: a table of text alone has the only sample
  assert.equal(await says(null, (q) => (q.get("as") === "csv" ? "t,said\n2,on\n" : writeFrame([t, mask(1)]))), "saved");
});

test("what can't be done is said in the page's words", async () => {
  const why = (subset: [number, string, string], of = run) =>
    writeResults(service({ subset }).client, of, { ...all, path: "runs/r.pbr" }).then(
      () => "saved",
      (e: Error & { msg?: string }) => `${e.msg ?? ""} ${e.message}`.trim(),
    );
  assert.equal(
    await why([409, "exists", "runs/r.pbr is there already"]),
    "simplicial.msg.results-exists runs/r.pbr already exists",
  );
  assert.match(
    await why([404, "missing", "no file s.pbr"]),
    /^simplicial.msg.results-gone this run's results aren't kept/,
  );
  assert.match(await why([502, "io", "the pbr service can't be reached"]), /start or update Paperboat/);
  assert.equal(await why([403, "refused", "runs/r.pbr is read-only"]), "runs/r.pbr is read-only");
  assert.equal(
    await why([403, "refused", "runs/r.pbr: this folder is read-only"]),
    "Couldn't save runs/r.pbr: this folder is read-only",
  );
  assert.equal(await why([500, "io", "runs/r.pbr: the disk is full"]), "Couldn't save runs/r.pbr: the disk is full");
});

test("the dialog's words, as the mockup's", () => {
  assert.equal(everyText(3, kept.results), "3 · 6 signals · 2 rates");
  assert.equal(everyText(1, { ...kept.results!, signals: 1, tables: 1 }), "1 · 1 signal · 1 rate");
  assert.equal(everyText(2, undefined), "2");
  assert.equal(rangeText([0.8, 1.6]), "0.8 – 1.6 s");
  assert.equal(rangeText([0.123456, 0.1239]), "0.123456 – 0.1239 s");
  assert.equal(
    carriesText("RK45 · dt 0.001 s", "0.6.0"),
    "the flow as it ran, RK45 · dt 0.001 s settings, Simplicial 0.6.0, the run's time",
  );
  assert.equal(
    carriesText("RK4 · dt 0.01 s", "0.6.0", "Uno R3"),
    "the flow as it ran, RK4 · dt 0.01 s settings, run on the Uno R3, Simplicial 0.6.0, the run's time",
  );
  assert.equal(
    savedText({ path: "r.pbr", monitors: null, range: null, parameters: true }),
    "every monitor, the whole run",
  );
  assert.equal(
    savedText({ path: "r.pbr", monitors: ["a", "b"], range: [0.8, 1.6], parameters: true }),
    "2 monitors, 0.8 – 1.6 s",
  );
});
