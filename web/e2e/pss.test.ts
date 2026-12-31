// End to end (#235): a subsystem's parameters (its mask) and Save as .pss. Tick a param inside: the group's card shows
// it as its field, labelled; Save as .pss refuses a param bound to the flow's variable and lists it, Expose makes it
// the group's, and the file is written beside the flow, self-contained. A run fills the group's parameters in, so
// the station never sees the names. Saved, the group is linked: the .psf keeps only it and its wires; a second
// instance is placed from the folder's picker; a changed file is taken up, a moved one is found again, and a missing one
// keeps its ports and wires. The page has no crypto.subtle, as over plain http (a hub on a home network).
import assert from "node:assert/strict";
import { createHash } from "node:crypto";
import fs from "node:fs";
import path from "node:path";
import { test } from "node:test";
import { missing, startApp, tempDir, testEnv, waitFor } from "./harness.ts";

const FLOW = {
  paperboat: 1,
  station: { name: "scratchpad" },
  variables: [{ name: "g", type: "number", value: 3 }],
  flow: {
    nodes: [
      { id: "sine", type: "sine", pos: [0, 40] },
      { id: "in1", type: "inport", pos: [200, 40] },
      { id: "gain1", type: "gain", params: { k: 2 }, pos: [300, 40] },
      { id: "gain2", type: "gain", params: { k: { var: "g" } }, pos: [420, 40] },
      { id: "out1", type: "outport", pos: [540, 40] },
      { id: "scope", type: "scope", pos: [760, 40] },
    ],
    edges: [
      { from: ["sine", "y"], to: ["in1", "outer"] },
      { from: ["in1", "y"], to: ["gain1", "u"] },
      { from: ["gain1", "y"], to: ["gain2", "u"] },
      { from: ["gain2", "y"], to: ["out1", "u"] },
      { from: ["out1", "outer"], to: ["scope", "a"] },
    ],
    groups: [
      { id: "ctl", kind: "subsystem", label: "Controller", nodes: ["in1", "gain1", "gain2", "out1"], pos: [180, 0] },
    ],
  },
  run: { duration: 0.5 },
};

test("a subsystem's mask, Save as .pss (refused, then self-contained), linked, placed again, changed, moved, missing", {
  skip: missing,
  timeout: 180_000,
}, async () => {
  const tmp = tempDir("pss");
  const folder = path.join(tmp, "flows");
  fs.mkdirSync(folder);
  fs.writeFileSync(path.join(folder, "ctl.psf"), JSON.stringify(FLOW));
  const env = testEnv(tmp);
  const app = await startApp(tmp, { folder, env });
  const { page } = app;
  try {
    const { cmd, run, until, click, key, mouse } = page;
    // as over plain http at an address that isn't this computer's, where a browser gives no crypto.subtle
    await cmd("Page.addScriptToEvaluateOnNewDocument", {
      source: `Object.defineProperty(Crypto.prototype, "subtle", { get: () => undefined, configurable: true })`,
    });
    await cmd("Page.navigate", { url: app.url("ctl.psf") });
    await until("the flow", `document.querySelector(".pg-flow .sum")?.textContent.startsWith("ctl.psf")`, 40000);
    await key("2", "Digit2", 50, 1); // Alt 2: the Flow
    assert.equal(await run<string>("typeof crypto.subtle"), "undefined");
    const card = `document.querySelector('.react-flow__node[data-id="ctl"]')`;
    await until("the subsystem's card", card);
    await until("the flow taken", `document.querySelector(".pg-flow [data-taken]")`);

    // its parameters: tick gain1's k, label it
    await mouse(`[...${card}.querySelectorAll(".key")].find((k) => k.textContent.trim() === "params")`);
    await until("the mask dialog", `document.querySelector(".mask-dialog")`);
    const tick = (block: string, param: string) =>
      `[...[...document.querySelectorAll(".mask-inside > div")].find((d) => d.querySelector("h4").textContent.includes(${JSON.stringify(block)}))` +
      `.querySelectorAll("label")].find((l) => l.textContent.startsWith(${JSON.stringify(param)})).querySelector("input")`;
    await mouse(tick("gain1", "k"));
    await until("k in the table", `document.querySelector('.mask-table input[aria-label="k label"]')`);
    await run(
      `(() => { const i = document.querySelector('.mask-table input[aria-label="k label"]'); Object.getOwnPropertyDescriptor(HTMLInputElement.prototype, "value").set.call(i, "Gain"); i.dispatchEvent(new Event("input", { bubbles: true })); })()`,
    );
    await until(
      "the card's Gain field",
      `[...${card}.querySelectorAll(".param-label")].some((l) => l.textContent.trim() === "Gain")`,
    );

    // Save as .pss: gain2's k is the flow's g, so it is refused and listed; Expose, and it saves
    await click(".mask-dialog .key", "Save as .pss");
    await until("the refusal", `document.querySelector(".mask-refused")?.textContent.includes("the flow")`);
    assert.match(await run<string>(`document.querySelector(".mask-refused").textContent`), /gain2 · k\s*g\s*the flow/);
    assert.ok(!fs.existsSync(path.join(folder, "controller.pss")), "written though refused");
    await click(".mask-refused .key", "Expose");
    await until("the refusal gone", `!document.querySelector(".mask-refused")`);
    await click(".mask-dialog .key", "Save as .pss");
    await until("the dialog closed", `!document.querySelector(".mask-dialog")`);
    const saved = JSON.parse(fs.readFileSync(path.join(folder, "controller.pss"), "utf8"));
    assert.equal(saved.kind, "subsystem");
    assert.deepEqual(
      saved.params.map((p: { name: string; label?: string; value?: number }) => [p.name, p.label, p.value]),
      [
        ["k", "Gain", 2],
        ["g", undefined, 3],
      ],
    );
    assert.deepEqual(
      saved.flow.nodes.map((n: { id: string; params?: object }) => [n.id, n.params]),
      [
        ["in1", { name: "" }],
        ["gain1", { k: { var: "k" } }],
        ["gain2", { k: { var: "g" } }],
        ["out1", { name: "" }],
      ],
    );
    assert.equal(saved.flow.edges.length, 3, "the wires from outside are left out");

    // a run: the station gets the group's values, not its names (an unknown k would fail it)
    const runIt = async () => {
      await key(".", "Period", 190, 2);
      await click(".notch-full .key", "Run");
      await until("the run done", `document.querySelector('.run-state[data-status="done"]')`, 30000);
      await key(".", "Period", 190, 2);
    };
    await runIt();

    // saved, the group is linked to its file: its card offers unlink; the .psf keeps only the group and its wires
    const keys = (id: string) =>
      `[...document.querySelectorAll('.react-flow__node[data-id="${id}"] .key')].map((k) => k.textContent.trim())`;
    await until("linked", `${keys("ctl")}.includes("unlink") && !${keys("ctl")}.includes("params")`);
    type Psf = { flow: { nodes: { id: string }[]; groups?: { source?: { path: string; sha256?: string } }[] } };
    const written = async (test: (f: Psf) => boolean) => {
      let f = JSON.parse("{}");
      await waitFor(
        "ctl.psf saved",
        () => test((f = JSON.parse(fs.readFileSync(path.join(folder, "ctl.psf"), "utf8")))),
        10_000,
        250,
      );
      return f;
    };
    await key("s", "KeyS", 83, 2);
    const psf = await written((f) => !!f.flow.groups?.[0]?.source);
    const ctl = psf.flow.groups.find((g: { id: string }) => g.id === "ctl");
    assert.equal(ctl.source.path, "controller.pss");
    // what a .pss is linked by: the SHA-256 of its bytes, as before
    const sum = (file: string) =>
      createHash("sha256")
        .update(fs.readFileSync(path.join(folder, file)))
        .digest("hex");
    assert.equal(ctl.source.sha256, sum("controller.pss"));
    assert.deepEqual(ctl.nodes, []);
    assert.deepEqual(
      psf.flow.nodes.map((n: { id: string }) => n.id),
      ["sine", "scope"],
    );
    assert.deepEqual(psf.flow.edges, [
      { from: ["sine", "y"], to: ["ctl/in1", "outer"] },
      { from: ["ctl/out1", "outer"], to: ["scope", "a"] },
    ]);

    // a second one, placed from the folder's picker
    await click(".menubar .menu-title", "Edit");
    await click(".menu .menu-item", "Place a subsystem file");
    await until(
      "the picker",
      `[...document.querySelectorAll(".open-file .file-row")].some((r) => r.textContent.includes("controller.pss"))`,
    );
    await mouse(
      `[...document.querySelectorAll(".open-file .file-row")].find((r) => r.textContent.includes("controller.pss"))`,
    );
    await click(".open-file .key", "Open");
    await until("two linked", `document.querySelectorAll(".react-flow__node-frame").length === 2`);
    await key("s", "KeyS", 83, 2);
    const two = await written((f) => f.flow.groups?.length === 2);
    assert.deepEqual(
      two.flow.groups.map((g: { source?: { path: string } }) => g.source?.path),
      ["controller.pss", "controller.pss"],
    );

    const reopen = async () => {
      await cmd("Page.navigate", { url: app.url("ctl.psf") });
      await until("the flow", `document.querySelector(".pg-flow .sum")?.textContent.startsWith("ctl.psf")`, 40000);
      await key("2", "Digit2", 50, 1);
      await until("the flow taken", `document.querySelector(".pg-flow [data-taken]")`);
    };
    const sums = (f: Psf) => f.flow.groups?.map((g) => g.source?.sha256);
    const paths = (f: Psf) => f.flow.groups?.map((g) => g.source?.path);
    const twice = <T>(x: T) => [x, x];
    const unsaved = `!!document.querySelector(".pg-flow .dirty")`;
    const kept = `Object.keys(localStorage).some((k) => k.startsWith("simplicial.autosave:"))`;

    // changed since the flow was saved: said, both instances take it up, and the flow stays saved
    const pss = JSON.parse(fs.readFileSync(path.join(folder, "controller.pss"), "utf8"));
    pss.params[0].label = "Loop gain";
    fs.writeFileSync(path.join(folder, "controller.pss"), JSON.stringify(pss, null, 2));
    await reopen();
    await until("the changed note", `document.body.innerText.includes("controller.pss changed")`);
    await until(
      "both take it up",
      `[...document.querySelectorAll(".react-flow__node-frame .param-label")].filter((l) => l.textContent.trim() === "Loop gain").length === 2`,
    );
    assert.equal(await run<boolean>(unsaved), false, "nobody edited the flow");
    assert.equal(await run<boolean>(kept), false, "and nothing is kept to restore");

    // a Save writes the new sum, and Undo of an edit made before it does not bring the old one back
    const sine = `document.querySelector('.react-flow__node[data-id="sine"]')`;
    await mouse(`${sine}.querySelector(".plate")`);
    await key("Delete", "Delete", 46);
    await until("sine gone", `!${sine}`);
    await key("s", "KeyS", 83, 2);
    const saved2 = await written((f) => !f.flow.nodes.some((n) => n.id === "sine"));
    assert.deepEqual(sums(saved2), twice(sum("controller.pss")));
    await until("saved", `!(${unsaved})`);
    await key("z", "KeyZ", 90, 2);
    await until("sine back", sine);
    await until("unsaved", unsaved);
    await key("s", "KeyS", 83, 2);
    const undone = await written((f) => f.flow.nodes.some((n) => n.id === "sine"));
    assert.deepEqual(sums(undone), twice(sum("controller.pss")));

    // changed and then moved: found by the sum that Save wrote, the flow stays saved, and a Save writes the new path
    fs.mkdirSync(path.join(folder, "parts"));
    fs.renameSync(path.join(folder, "controller.pss"), path.join(folder, "parts", "pid.pss"));
    await reopen();
    await until("the moved note", `document.body.innerText.includes("pid.pss moved")`);
    await until("its inside back", `${keys("ctl")}.includes("unlink")`);
    assert.equal(await run<boolean>(unsaved), false, "nobody edited the flow");
    assert.deepEqual(paths(JSON.parse(fs.readFileSync(path.join(folder, "ctl.psf"), "utf8"))), twice("controller.pss"));
    await key("s", "KeyS", 83, 2);
    await written((f) => !!f.flow.groups?.every((g) => g.source?.path === "parts/pid.pss"));
    await runIt();

    // missing: its ports and wires stay, Run says why, its card offers locate
    fs.rmSync(path.join(folder, "parts"), { recursive: true });
    await reopen();
    await until("the missing note", `document.body.innerText.includes("Can't find")`);
    await until("locate", `${keys("ctl")}.includes("locate")`);
    assert.equal(
      await run<number>(`document.querySelectorAll(".react-flow__edge").length`),
      2,
      "its wires kept: sine → ctl, ctl → scope",
    );
    await click(".menubar .menu-title", "Run");
    const runItem = `[...document.querySelectorAll(".menu .menu-item")].find((m) => m.textContent.trim().startsWith("Run"))`;
    await until("the Run menu", runItem);
    assert.equal(
      await run<boolean>(
        `(() => { const m = ${runItem}; return m.disabled || m.getAttribute("aria-disabled") === "true"; })()`,
      ),
      true,
      "Run refused while its file is missing",
    );
    await key("Escape", "Escape", 27);
    assert.deepEqual(page.errors, []);
  } finally {
    await app.stop();
  }
});

test("a subsystem's Parameters window shows a label and a param's value whole", {
  skip: missing,
  timeout: 180_000,
}, async () => {
  const tmp = tempDir("pss-window");
  const folder = path.join(tmp, "flows");
  fs.mkdirSync(folder);
  const label = { kp: "Proportional gain", u_max: "Largest voltage" };
  fs.writeFileSync(
    path.join(folder, "speed.psf"),
    JSON.stringify({
      paperboat: 1,
      station: { name: "scratchpad" },
      flow: {
        // a PID: external_gains is as long as a param's name gets
        nodes: [{ id: "pid", type: "pid", params: { kp: { var: "kp" }, u_max: { var: "u_max" } }, pos: [0, 0] }],
        edges: [],
        groups: [
          {
            id: "ctl",
            kind: "subsystem",
            label: "Controller",
            nodes: ["pid"],
            pos: [0, 0],
            mask: Object.entries(label).map(([name, label]) => ({ name, label, type: "number", value: 1 })),
          },
        ],
      },
    }),
  );
  const app = await startApp(tmp, { folder, env: testEnv(tmp) });
  const { page } = app;
  try {
    const { cmd, run, until, key, mouse, settled } = page;
    await cmd("Page.navigate", { url: app.url("speed.psf") });
    await until("the flow taken", `document.querySelector(".pg-flow [data-taken]")`, 40000);
    await key("2", "Digit2", 50, 1); // Alt 2: the Flow
    await settled();
    const card = `document.querySelector('.react-flow__node[data-id="ctl"]')`;
    await mouse(`[...${card}.querySelectorAll(".key")].find((k) => k.textContent.trim() === "params")`);
    await until("the mask dialog", `document.querySelector(".mask-dialog .mask-table input")`);
    await settled();
    assert.deepEqual(
      await run(
        `[...document.querySelectorAll(".mask-table input.mask-label")].map((i) => [i.value, i.scrollWidth - i.clientWidth])`,
      ),
      Object.values(label).map((said) => [said, 0]),
    );
    const past = await run(`(() => {
      const list = document.querySelector(".mask-inside");
      const edge = list.getBoundingClientRect().left + list.clientLeft + list.clientWidth;
      const values = [...list.querySelectorAll("label > .hint")];
      return { sideways: list.scrollWidth - list.clientWidth, cut: values.filter((v) => v.getBoundingClientRect().right > edge || v.scrollWidth > v.clientWidth).map((v) => v.textContent) };
    })()`);
    assert.deepEqual(past, { sideways: 0, cut: [] });
    assert.deepEqual(page.errors, []);
  } finally {
    await app.stop();
  }
});
