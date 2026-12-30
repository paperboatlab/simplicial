import { strict as assert } from "node:assert";
import { test } from "node:test";
import {
  applyGraphEdit,
  applyEdit,
  carry,
  expandGraph,
  ordinaryDocument,
  ordinaryGraph,
  recoveryEdits,
  FlowHistory,
  type LiveDocument,
  flowAdapter,
  insidesOf,
  learnInsides,
  topology,
  unknownLinks,
  wireId,
} from "../src/flow/liveGraph.ts";
import { resolveMasks } from "../src/flow/pss.ts";
import { checkSaveBindings, renameBindings } from "../src/flow/variableBindings.ts";
import type { Graph, GraphEdge, GraphGroup, StationFlow } from "../src/protocol.ts";

const first: GraphEdge = { from: ["a", "y"], to: ["b", "u"], points: [[5, 15]] };
const graph: Graph = {
  nodes: [
    { id: "a", type: "source", pos: [0, 0], params: { x: 1, y: 1 }, comment: "note", rotation: 90 },
    { id: "b", type: "target", pos: [200, 30] },
  ],
  edges: [first],
};
const base = { flow: graph };
const moved: LiveDocument = { flow: { ...graph, nodes: [{ ...graph.nodes[0], pos: [120, 45] }, graph.nodes[1]] } };
const edited = { flow: { ...graph, nodes: [{ ...graph.nodes[0], params: { x: 2, y: 1 } }, graph.nodes[1]] } };
const deleted = { flow: { nodes: [graph.nodes[1]], edges: [] } };

test("rebase a move and a parameter change in either order and undo only this window", () => {
  const adapter = flowAdapter(topology, (e) => assert.fail(String(e)));
  const local = { before: base, after: moved };
  const peer = { before: base, after: edited };
  const [ours, theirs] = adapter.rebase(local, peer);
  const current = adapter.apply(moved, theirs, "peer");
  assert.deepEqual(current, adapter.apply(edited, ours, "local"));
  assert.deepEqual(current.flow.nodes[0], { ...edited.flow.nodes[0], pos: [120, 45] });
  const history = new FlowHistory(topology);
  history.add(local);
  history.peer(current);
  assert.deepEqual(history.step(current, false)?.after, edited);
  assert.deepEqual(history.step(edited, true)?.after, current);
  history.peer(edited);
  history.peer(current);
  assert.equal(history.step(current, false), null);
});

test("the same change from another is taken once, not refused", () => {
  const adapter = flowAdapter(topology, (e) => assert.fail(String(e)));
  const edit = { before: base, after: moved };
  const taken = { before: moved, after: moved };
  assert.deepEqual(adapter.rebase(edit, structuredClone(edit)), [taken, taken]);
});

function move(g: LiveDocument, id: string, x: number): LiveDocument {
  return { ...g, flow: { ...g.flow, nodes: g.flow.nodes.map((n) => (n.id === id ? { ...n, pos: [x, 0] } : n)) } };
}

test("a peer moving a new block back to its first position owns it across the whole undo stack", () => {
  const history = new FlowHistory(topology);
  const added = move({ flow: { ...graph, edges: [] } }, "a", 10);
  const local = move(added, "a", 20);
  history.add({ before: deleted, after: added });
  history.add({ before: added, after: local });
  history.peer(added);
  assert.equal(history.step(added, false), null);
});

test("a peer returning to an intermediate position invalidates older moves but keeps independent inverses", () => {
  const history = new FlowHistory(topology);
  const other = move(base, "b", 30);
  const ten = move(other, "a", 10);
  const param = move(move(edited, "b", 30), "a", 10);
  const twenty = move(param, "a", 20);
  history.add({ before: base, after: other });
  history.add({ before: other, after: ten });
  history.add({ before: ten, after: param });
  history.add({ before: param, after: twenty });
  history.peer(param);
  assert.deepEqual(history.step(param, false)?.after, ten);
  const onlyPeer = move(base, "a", 10);
  assert.deepEqual(history.step(ten, false)?.after, onlyPeer);
  assert.equal(history.step(onlyPeer, false), null);
  assert.deepEqual(history.step(onlyPeer, true)?.after, ten);
  assert.deepEqual(history.step(ten, true)?.after, param);
  assert.equal(history.step(param, true), null);
});

test("redo skips every move on a peer-owned field while retaining an independent change", () => {
  const history = new FlowHistory(topology);
  const ten = move(base, "a", 10);
  const twenty = move(base, "a", 20);
  const both = move(twenty, "b", 40);
  history.add({ before: base, after: ten });
  history.add({ before: ten, after: twenty });
  history.add({ before: twenty, after: both });
  assert.deepEqual(history.step(both, false)?.after, twenty);
  assert.deepEqual(history.step(twenty, false)?.after, ten);
  assert.deepEqual(history.step(ten, false)?.after, base);
  history.peer(ten);
  const independent = move(ten, "b", 40);
  assert.deepEqual(history.step(ten, true)?.after, independent);
  assert.equal(history.step(independent, true), null);
});

test("a peer changing a value and restoring it cannot revive either stack or claim another parameter", () => {
  const history = new FlowHistory(topology);
  const param = (x: number) => ({
    flow: { ...graph, nodes: [{ ...graph.nodes[0], params: { x, y: 7 } }, graph.nodes[1]] },
  });
  const y = param(1),
    x = param(2),
    later = param(3);
  history.add({ before: base, after: y });
  history.add({ before: y, after: x });
  history.add({ before: x, after: later });
  assert.deepEqual(history.step(later, false)?.after, x);
  history.peer(y);
  history.peer(x);
  assert.equal(history.step(x, true), null);
  assert.deepEqual(history.step(x, false)?.after, edited);
  assert.equal(history.step(edited, false), null);
});

test("parameter identity and wire identity include both ports, bends and linked subsystems survive", () => {
  const linked: Graph = {
    ...graph,
    nodes: [{ ...graph.nodes[0], params: { x: 1, y: 8 } }, graph.nodes[1]],
    edges: [...graph.edges, { from: ["a", "z"], to: ["b", "v"] }, { from: ["link/inner", "y"], to: ["b", "w"] }],
    groups: [{ id: "link", kind: "subsystem", source: { path: "control.pss", name: "control" }, nodes: [] }],
  };
  const next = applyGraphEdit({ before: graph, after: edited.flow }, linked);
  assert.deepEqual(next.nodes[0].params, { x: 2, y: 8 });
  assert.deepEqual(next.groups, linked.groups);
  assert.deepEqual(next.edges, linked.edges);
  assert.notEqual(wireId(next.edges[0]), wireId(next.edges[1]));
  const disconnected = applyGraphEdit({ before: graph, after: { ...graph, edges: [] } }, linked);
  assert.deepEqual(disconnected.edges, linked.edges.slice(1));
});

test("blocks with long names, as in subsystems within each other, are edited and deleted together", () => {
  const long = (id: string) => `${"front_left_suspension/".repeat(7)}${id}`;
  const nodes = graph.nodes.map((n) => ({ ...n, id: long(n.id) }));
  const wire: GraphEdge = { from: [long("a"), "y"], to: [long("b"), "u"] };
  const flow: Graph = { nodes, edges: [wire] };
  const adapter = flowAdapter(topology, (e) => assert.fail(String(e)));
  const after = move({ flow }, long("a"), 120);
  assert.deepEqual(adapter.apply({ flow }, { before: { flow }, after }, "local"), after);
  const gone = { nodes: [nodes[1]], edges: [] };
  assert.deepEqual(applyGraphEdit({ before: flow, after: gone }, flow), gone);
  // a peer's new wire is never removed with the block
  const more = { ...flow, edges: [wire, { ...wire, to: [long("b"), "v"] } as GraphEdge] };
  assert.throws(() => applyGraphEdit({ before: flow, after: gone }, more), /changed the same block/);
  assert.throws(() => topology({ nodes: [...nodes, nodes[0]], edges: [] }), /Duplicate/);
  assert.throws(() => topology({ nodes: [nodes[0]], edges: [wire] }), /Invalid connection/);
  assert.throws(() => topology({ nodes: [{ ...nodes[0], id: "" }], edges: [] }), /stable object ID/);
});

test("stale deletes, conflicting moves and connecting to a deleted block fail atomically", () => {
  const wire: GraphEdge = { from: ["a", "y"], to: ["b", "other"] };
  const connected = { ...graph, edges: [first, wire] };
  assert.throws(() => applyGraphEdit({ before: graph, after: connected }, deleted.flow));
  assert.throws(() => applyGraphEdit({ before: graph, after: deleted.flow }, connected));
  assert.throws(() => applyGraphEdit({ before: graph, after: moved.flow }, deleted.flow));
  assert.throws(() => applyGraphEdit({ before: graph, after: moved.flow }, moved.flow));
  assert.throws(() => applyGraphEdit({ before: graph, after: edited.flow }, edited.flow));
  assert.deepEqual(
    applyGraphEdit({ before: graph, after: { ...deleted.flow, edges: [first] } }, graph, false),
    deleted.flow,
  );
  const history = new FlowHistory(topology);
  history.add({ before: deleted, after: base });
  history.peer({ flow: connected });
  assert.equal(history.step({ flow: connected }, false), null);
});

test("a canvas move preserves the file's absent defaults, view fields and extension data", () => {
  const saved = { ...graph, nodes: [{ ...graph.nodes[0], params: undefined, extra: true }, graph.nodes[1]] };
  assert.deepEqual(applyGraphEdit({ before: graph, after: moved.flow }, saved, false).nodes[0], {
    ...saved.nodes[0],
    pos: [120, 45],
  });
});

test("a peer using a port retires reconnect on undo and redo, even after freeing the port", () => {
  const alternate: GraphEdge = { from: ["a", "other"], to: first.to };
  const disconnected = { flow: { ...graph, edges: [] } };
  const occupied = { flow: { ...graph, edges: [alternate] } };
  const check = (g: Graph) => {
    topology(g);
    if (g.edges.length > 1) throw new Error("occupied");
  };
  for (const redo of [false, true]) {
    const history = new FlowHistory(check);
    if (redo) {
      history.add({ before: disconnected, after: base });
      assert.deepEqual(history.step(base, false)?.after, disconnected);
    } else history.add({ before: base, after: disconnected });
    history.peer(occupied);
    history.peer(disconnected);
    assert.equal(history.step(disconnected, redo), null);
  }
  // Also guard the final invocation in case the rules changed in place.
  const history = new FlowHistory(check);
  history.add({ before: base, after: disconnected });
  assert.equal(history.step(occupied, false), null);
});

test("a rename merges with a move, but cannot leave a peer binding or formula dangling", () => {
  function bound(name: string): LiveDocument {
    return {
      variables: [
        { name, type: "number", value: 52 },
        { name: "twice", type: "number", expr: `${name} * 2` },
      ],
      variableOverrides: { gain: { expr: `${name} / 2` } },
      flow: { ...graph, nodes: [{ ...graph.nodes[0], params: { x: { var: name } } }, graph.nodes[1]] },
    };
  }
  const before = bound("hold"),
    after = bound("changed");
  const rename = { before, after };
  const peer = move(before, "b", 50);
  const merged = move(after, "b", 50);
  assert.deepEqual(applyEdit(rename, peer), merged);
  assert.deepEqual(applyEdit({ before, after: peer }, after), merged);
  assert.throws(() => applyEdit(rename, bound("other")));
  const history = new FlowHistory(topology);
  history.add(rename);
  history.peer(merged);
  assert.deepEqual(history.step(merged, false)?.after, peer);
  assert.deepEqual(history.step(peer, true)?.after, merged);
  for (const value of [{ var: "hold" }, { expr: "hold * 3" }]) {
    const newUse = {
      ...before,
      flow: { ...graph, nodes: [before.flow.nodes[0], { ...graph.nodes[1], params: { value } }] },
    };
    assert.throws(() => applyEdit(rename, newUse));
    assert.throws(() => applyEdit({ before, after: newUse }, after));
  }
  const peerUse = {
    ...after,
    flow: { ...graph, nodes: [after.flow.nodes[0], { ...graph.nodes[1], params: { x: { var: "changed" } } }] },
  };
  history.peer(peerUse);
  assert.equal(history.step(peerUse, false), null);
});

function scoped(name: string): LiveDocument & { flow: Graph & { groups: GraphGroup[] } } {
  return {
    variables: [{ name, type: "number", value: 52 }],
    variableOverrides: { gain: { expr: `${name} * 2` } },
    flow: {
      nodes: [
        { id: "x", type: "constant", params: { x: { var: name }, text: "hold" } },
        { id: "y", type: "constant", params: { x: { expr: "hold + local" }, y: { var: "hold" } } },
        { id: "z", type: "constant", params: { x: { expr: `${name} + threshold + hold_2` } } },
      ],
      edges: [],
      groups: [
        {
          id: "inner",
          kind: "subsystem",
          parent: "frame",
          nodes: ["y"],
          mask: [{ name: "local", type: "number", value: 1 }],
          values: { local: { expr: "hold * 2" } },
        },
        { id: "frame", kind: "visual", parent: "outer", nodes: [] },
        {
          id: "outer",
          kind: "story",
          nodes: [],
          mask: [
            { name: "hold", type: "number", value: 19 },
            { name: "k", type: "number", value: 0 },
          ],
          values: { hold: { var: name }, k: { expr: "hold + 1" } },
        },
        { id: "other", kind: "subsystem", nodes: ["z"] },
        {
          id: "linked",
          kind: "subsystem",
          parent: "other",
          nodes: [],
          source: { path: "part.pss", name: "part", version: "1.0.0" },
          values: { x: { var: name }, y: { expr: `2 * ${name} + ${name}` }, text: "hold" },
        },
      ],
    },
  };
}

test("nested masks shadow globals except in their own instance binding, including formulas and links", () => {
  const before = scoped("hold"),
    after = scoped("changed");
  const rename = { before, after };
  const flow = renameBindings(before.flow, "hold", "changed");
  assert.deepEqual(flow, after.flow);
  assert.deepEqual(resolveMasks(flow).nodes[1].params, {
    x: { expr: "(changed) + ((changed) * 2)" },
    y: { var: "changed" },
  });
  assert.deepEqual(before, scoped("hold"));
  assert.deepEqual(applyEdit(rename, before), after);
  const expanded = structuredClone(before.flow);
  expanded.groups.reverse();
  expanded.groups[0].nodes.push("linked/g");
  expanded.nodes.push({ id: "linked/g", type: "gain", params: { k: { var: "x" } } });
  const painted = expandGraph(before.flow, after.flow, expanded);
  assert.deepEqual(painted.groups?.[0], { ...expanded.groups[0], values: after.flow.groups[4].values });
  assert.deepEqual(painted.nodes.at(-1), expanded.nodes.at(-1));
  assert.deepEqual(expandGraph(after.flow, before.flow, painted), expanded);
});

test("capture, active mask defaults, and a rename that is partial or has other group edits in it are refused", () => {
  const before = scoped("hold");
  const adapter = flowAdapter(topology, () => {});
  const invalid = (change: (groups: GraphGroup[], nodes: Graph["nodes"]) => void) => {
    const after = scoped("changed");
    change(after.flow.groups, after.flow.nodes);
    assert.throws(() => adapter.apply(before, { before, after }, "local"));
    assert.throws(() => applyEdit({ before, after }, before, false));
  };
  invalid((g) => Object.assign(g[4].values ?? {}, { y: { expr: "2 * hold + changed" } }));
  invalid((g) => Object.assign(g[4], { source: { path: "other.pss", name: "part" } }));
  invalid((g) => Object.assign(g[2], { mask: [] }));
  invalid((g) => Object.assign(g[0], { parent: "outer" }));
  invalid((g) => Object.assign(g[0], { values: { local: { expr: "changed * 2" } } }));
  invalid((_, n) => Object.assign(n[1].params ?? {}, { y: { var: "changed" } }));
  invalid((g) => Object.assign(g[4].values ?? {}, { x: { var: "other" } }));
  invalid((_, n) => Object.assign(n[2], { params: { x: { expr: "changed + threshold + changed_2" } } }));
  for (const id of [2, 3, 4]) {
    const capture = scoped("hold");
    const g = capture.flow.groups[id];
    g.mask = [...(g.mask ?? []), { name: "changed", type: "number", value: 7 }];
    assert.throws(() => renameBindings(capture.flow, "hold", "changed"), /local parameter/);
  }
  const active = scoped("hold");
  active.flow.groups[3].mask = [{ name: "k", type: "number", expr: "hold * 3" }];
  assert.throws(() => renameBindings(active.flow, "hold", "changed"), /default/);
  // "threshold" is used here: free, unless another source has it (Julix, whose variables the flow can use)
  const live = [{ name: "threshold", type: "number" as const, value: 3 }];
  assert.throws(() => renameBindings(before.flow, "hold", "threshold", undefined, live), /already uses "threshold"/);
  assert.deepEqual(renameBindings(before.flow, "hold", "changed", undefined, live), scoped("changed").flow);
});

test("a variable takes a name that params use when no variable has it, and an undo gives each its own again", () => {
  /** `mine`: the variable's name, and that of the param bound to it. The others say kq. */
  function flow(mine: string): LiveDocument & { flow: Graph & { groups: GraphGroup[] } } {
    return {
      variables: [
        { name: mine, type: "number", value: 4 },
        { name: "twice", type: "number", expr: `${mine} + kq` },
      ],
      variableOverrides: { gain: { expr: "kq / 2" } },
      flow: {
        nodes: [
          { id: "a", type: "gain", params: { k: { var: mine } } },
          { id: "b", type: "pid", params: { anti_windup: { var: "kq" }, kp: { expr: `2 * kq + ${mine}` } } },
          { id: "c", type: "integrator", params: { limit: { expr: "kq > 0" } } },
          { id: "d", type: "pid", params: { kp: { var: "local" }, ki: { var: mine } } },
        ],
        edges: [],
        groups: [
          {
            id: "g",
            kind: "subsystem",
            nodes: ["d"],
            mask: [
              { name: "local", type: "number", value: 1 },
              { name: "other", type: "number", expr: "kq * 3" },
            ],
            values: { local: { var: "kq" } },
          },
        ],
      },
    };
  }
  const before = flow("x"),
    after = flow("kq");
  assert.deepEqual(renameBindings(before.flow, "x", "kq"), after.flow);
  assert.throws(() => renameBindings(before.flow, "x", "local"), /"local" would use a local parameter in "g"/);

  // in a shared flow: one step, and one back
  const rename = { before, after };
  const adapter = flowAdapter(topology, (e) => assert.fail(String(e)));
  assert.deepEqual(adapter.apply(before, rename, "local"), after);
  const history = new FlowHistory(topology);
  history.add(rename);
  const undo = history.step(after, false);
  assert.deepEqual(undo, { before: after, after: before, undo: true });
  assert.deepEqual(adapter.apply(after, undo, "local"), before);
  const redo = history.step(before, true);
  assert.deepEqual(redo, rename);
  // a step that is no undo can't leave kq without its variable
  assert.throws(() => flowAdapter(topology, () => {}).apply(after, { before: after, after: before }, "local"));

  // beside a peer's: a move goes with it from both sides, a new use of kq keeps it from being undone
  const moved = move(after, "a", 90);
  history.peer(moved);
  assert.deepEqual(history.step(moved, false)?.after, move(before, "a", 90));
  const [mine, theirs] = adapter.rebase({ before: after, after: moved }, undo);
  assert.deepEqual(
    [mine.after, theirs],
    [move(before, "a", 90), { before: moved, after: move(before, "a", 90), undo: true }],
  );
  history.step(move(before, "a", 90), true);
  const used = structuredClone(moved);
  used.flow.nodes.push({ id: "e", type: "gain", params: { k: { var: "kq" } } });
  history.peer(used);
  assert.equal(history.step(used, false), null);

  // a variable added under a name in use goes again with its undo
  const none = { ...before, variables: [] };
  const adding = new FlowHistory(topology);
  adding.add({ before: none, after: { ...before, variables: [{ name: "x", type: "number", value: 0 }] } });
  assert.deepEqual(
    adding.step({ ...before, variables: [{ name: "x", type: "number", value: 0 }] }, false)?.after,
    none,
  );
});

test("a peer binding invalidates rename history across both undo and redo, but an independent move survives", () => {
  const before = scoped("hold"),
    after = scoped("changed");
  for (const redo of [false, true]) {
    const history = new FlowHistory(topology);
    history.add({ before, after });
    if (redo) assert.deepEqual(history.step(after, false)?.after, before);
    const current = redo ? before : after;
    const peer = structuredClone(current);
    peer.flow.nodes[0].params = { ...peer.flow.nodes[0].params, x: 71 };
    history.peer(peer);
    history.peer(current);
    assert.equal(history.step(current, redo), null);
    assert.throws(() => applyEdit({ before: current, after: redo ? after : before }, peer));
  }
  const moved = move(after, "y", 32);
  const history = new FlowHistory(topology);
  history.add({ before, after });
  history.peer(moved);
  const undone = move(before, "y", 32);
  assert.deepEqual(history.step(moved, false)?.after, undone);
  assert.deepEqual(history.step(undone, true)?.after, moved);
});

/** Two blocks in a subsystem, one outside it, and a frame: what two people edit at the same time. */
function held(): LiveDocument & { flow: Graph & { groups: GraphGroup[] } } {
  return {
    flow: {
      nodes: ["a", "b", "c"].map((id, i) => ({ id, type: "gain", params: { k: i }, pos: [i * 200, 0] })),
      edges: [{ from: ["a", "y"], to: ["c", "u"] }],
      groups: [
        { id: "ctl", kind: "subsystem", label: "Control", nodes: ["a", "b"], pos: [-20, -40], values: { p: 1, q: 1 } },
        { id: "note", kind: "visual", label: "Plant", nodes: ["c"], pos: [380, -40], collapsed: false },
      ],
    },
  };
}
const change = (edit: (doc: ReturnType<typeof held>) => void) => {
  const doc = held();
  edit(doc);
  return doc;
};

test("edits in and of a subsystem merge with another person's, in either order, and undo takes back only its own", () => {
  const before = held();
  // the subsystem moved with its blocks, and one more in it
  const mine = change(({ flow }) => {
    flow.groups[0].pos = [80, 10];
    for (const n of flow.nodes.slice(0, 2)) n.pos = [n.pos![0] + 100, 50];
    flow.nodes.push({ id: "d", type: "gain", pos: [0, 200] });
    flow.groups[0].nodes.push("d");
    flow.groups[0].values = { p: 5, q: 1 };
  });
  // its name, another value and a block in it that goes, with its wire
  const theirs = change(({ flow }) => {
    flow.nodes.shift();
    flow.edges = [];
    Object.assign(flow.groups[0], { label: "Speed control", nodes: ["b"], values: { p: 1, q: 7 } });
  });
  const adapter = flowAdapter(topology, (e) => assert.fail(String(e)));
  // a block that goes in one window and moves in the other is a conflict, in a subsystem or not
  assert.throws(() => applyEdit({ before, after: mine }, theirs));
  const still = change(({ flow }) => {
    Object.assign(flow, structuredClone(mine.flow));
    flow.nodes[0].pos = [0, 0];
  });
  const [ours, peer] = adapter.rebase({ before, after: still }, { before, after: theirs });
  const both = adapter.apply(still, peer, "peer");
  assert.deepEqual(both, adapter.apply(theirs, ours, "local"));
  assert.deepEqual(both.flow.groups?.[0], {
    id: "ctl",
    kind: "subsystem",
    label: "Speed control",
    nodes: ["b", "d"],
    pos: [80, 10],
    values: { p: 5, q: 7 },
  });
  assert.deepEqual(
    both.flow.nodes.map((n) => n.id),
    ["b", "c", "d"],
  );
  const history = new FlowHistory(topology);
  history.add({ before, after: still });
  history.peer(both);
  assert.deepEqual(history.step(both, false)?.after, theirs);
  assert.deepEqual(history.step(theirs, true)?.after, both);
});

test("a group made, renamed or taken apart is one step, and never holds a block twice or one that is gone", () => {
  const before = held();
  const grouped = change(({ flow }) => {
    flow.nodes.push({ id: "e", type: "gain" });
    flow.groups[1].nodes = [];
    flow.groups.push({ id: "part", kind: "subsystem", parent: "note", nodes: ["c", "e"] });
  });
  assert.deepEqual(applyEdit({ before, after: grouped }, before), grouped);
  assert.deepEqual(applyEdit({ before: grouped, after: before }, grouped), before);
  const renamedGroup = change(({ flow }) => void (flow.groups[0].label = "Speed"));
  assert.deepEqual(applyEdit({ before, after: grouped }, renamedGroup).flow.groups?.[0].label, "Speed");
  // the block the other window took away isn't in the new group either
  const gone = change(({ flow }) => {
    flow.nodes.pop();
    flow.edges = [];
    flow.groups[1].nodes = [];
  });
  assert.deepEqual(applyEdit({ before, after: grouped }, gone).flow.groups?.[2].nodes, ["e"]);
  // both windows put the same block in a group of their own, or one in itself
  const other = change(({ flow }) => {
    flow.groups[1].nodes = [];
    flow.groups.push({ id: "mine", kind: "subsystem", nodes: ["c"] });
  });
  assert.throws(() => applyEdit({ before, after: grouped }, other));
  const looped = change(({ flow }) => void (flow.groups[0].parent = "ctl"));
  assert.throws(() => applyEdit({ before, after: looped }, before));
  // a subsystem taken apart in one window while the other changes it
  const apart = change(({ flow }) => void flow.groups.shift());
  assert.deepEqual(applyEdit({ before, after: apart }, before), apart);
  assert.throws(() => applyEdit({ before, after: apart }, renamedGroup));
  // a story's own wires go with it
  const story = change(({ flow }) => {
    flow.groups[0].kind = "story";
    flow.edges.push({ from: ["c", "path"], to: ["ctl", "in"] });
  });
  const cut = structuredClone(story);
  cut.flow.groups.shift();
  cut.flow.edges.pop();
  assert.deepEqual(applyEdit({ before: story, after: cut }, story), cut);
});

test("a linked subsystem another window moves, places or takes away has its file's inside where it is now", () => {
  const source = { path: "part.pss", name: "part", sha256: "1" };
  const link = (id: string, x: number): GraphGroup => ({ id, kind: "subsystem", nodes: [], pos: [x, 0], source });
  const file = change(({ flow }) => flow.groups.push(link("one", 100))).flow;
  const shown: Graph = {
    ...file,
    nodes: [
      ...file.nodes,
      { id: "one/g", type: "gain", pos: [130, 30] },
      { id: "one/h", type: "gain", pos: [160, 90] },
    ],
    edges: [...file.edges, { from: ["one/g", "y"], to: ["one/h", "u"], points: [[140, 40]] }],
    groups: [
      ...file.groups!.slice(0, 2),
      // its file has changed since the flow was saved: opened, the link names it as it is now
      {
        ...link("one", 100),
        source: { ...source, version: "1.1", sha256: "2" },
        nodes: ["one/g"],
        mask: [{ name: "k", type: "number", value: 2 }],
      },
      { id: "one/in", kind: "visual", parent: "one", nodes: ["one/h"], pos: [150, 80] },
    ],
  };
  const known = insidesOf(shown, file);
  assert.deepEqual(unknownLinks(file, known), []);
  const movedLink = { ...file, groups: [...file.groups!.slice(0, 2), link("one", 150)] };
  const at = (g: Graph, id: string) => [...g.nodes, ...g.groups!].find((x) => x.id === id)?.pos;
  const after = expandGraph(file, movedLink, shown, known);
  assert.deepEqual(
    ["one", "one/g", "one/h", "one/in"].map((id) => at(after, id)),
    [
      [150, 0],
      [180, 30],
      [210, 90],
      [200, 80],
    ],
  );
  assert.deepEqual(after.edges.at(-1)?.points, [[190, 40]]);
  assert.deepEqual(after.groups?.[2].mask, shown.groups?.[2].mask);
  assert.deepEqual(expandGraph(movedLink, file, after, known), shown);
  // one placed in another window: its file is read first
  const placed = { ...file, groups: [...file.groups!, link("two", 500)] };
  assert.deepEqual(
    unknownLinks(placed, known).map((g) => g.id),
    ["two"],
  );
  assert.throws(() => expandGraph(file, placed, shown, known), /couldn't be read/);
  learnInsides(known, {
    nodes: [{ id: "two/g", type: "gain", pos: [430, 30] }],
    edges: [],
    groups: [{ ...link("two", 400), nodes: ["two/g"] }],
  });
  assert.deepEqual(at(expandGraph(file, placed, shown, known), "two/g"), [530, 30]);
  assert.deepEqual(unknownLinks(placed, known), []);
  const without = { ...file, groups: file.groups!.slice(0, 2) };
  const { groups: _g, ...rest } = expandGraph(file, without, shown, known);
  assert.deepEqual(rest, { nodes: file.nodes, edges: file.edges });
});

test("mask substitution can leave a global dependency through siblings", () => {
  const variable = { name: "hold", type: "number" as const, value: 52 };
  const mask = [variable, { ...variable, name: "localGain" }];
  const group: GraphGroup = {
    id: "g",
    kind: "subsystem",
    nodes: ["y"],
    mask,
    values: { hold: { var: "localGain" }, localGain: { var: "hold" } },
  };
  for (const value of [{ var: "localGain" }, { expr: "localGain + 2" }]) {
    const flow: Graph = { nodes: [{ id: "y", type: "constant", params: { value } }], edges: [], groups: [group] };
    const file: StationFlow = { paperboat: 1, station: { name: "scratchpad" }, flow };
    const before = { flow, variables: [variable] };
    checkSaveBindings({ ...file, ...before });
    assert.throws(() => checkSaveBindings(file), /y.value still uses "hold"/);
    assert.throws(() => renameBindings(flow, "hold", "changed"), /still uses "hold"/);
    for (const variables of [[], [{ ...variable, name: "changed" }]]) {
      const after = { flow, variables };
      assert.throws(() => applyEdit({ before, after }, before), /still uses "hold"/);
      assert.throws(
        () => flowAdapter(topology, () => {}).apply(before, { before, after }, "local"),
        /still uses "hold"/,
      );
    }
    const source = { path: "part.pss", name: "part" };
    const linked: Graph = { nodes: [], edges: [], groups: [{ ...group, nodes: [], mask: undefined, source }] };
    const expanded: Graph = {
      ...flow,
      nodes: [{ ...flow.nodes[0], id: "g/y" }],
      groups: [{ ...group, source, nodes: ["g/y"], values: { hold: 19 } }],
    };
    assert.throws(() => checkSaveBindings({ ...file, flow: linked }, [], expanded), /g\/y.value still uses "hold"/);
    assert.throws(() => renameBindings(linked, "hold", "changed", expanded), /still uses "hold"/);
    const nested = {
      ...flow,
      groups: [
        { ...group, parent: "outer" },
        { id: "outer", kind: "subsystem" as const, nodes: [], mask: [variable] },
      ],
    };
    checkSaveBindings({ ...file, flow: nested });
    assert.deepEqual(renameBindings(nested, "hold", "changed"), nested);
    const sibling = { ...flow, groups: [{ ...group, values: { hold: 19, localGain: { var: "hold" } } }] };
    checkSaveBindings({ ...file, flow: sibling });
    assert.deepEqual(renameBindings(sibling, "hold", "changed"), sibling);
  }
});

test("saving a recovered file checks each binding even without any rename history", () => {
  const file: StationFlow = {
    paperboat: 1,
    station: { name: "scratchpad" },
    flow: { nodes: [], edges: [] },
  };
  const dangling = { var: "hold" };
  const formula = { expr: "sqrt(hold + 1e1) + pi" };
  const group: GraphGroup = {
    id: "g",
    kind: "subsystem",
    nodes: [],
    mask: [{ name: "hold", type: "number", value: 19 }],
  };
  for (const value of [dangling, formula]) {
    const node = { id: "x", type: "constant", params: { value } };
    assert.throws(
      () => checkSaveBindings({ ...file, flow: { nodes: [node], edges: [] } }),
      /x.value still uses "hold"/,
    );
    const instance = (values: GraphGroup["values"]): StationFlow => ({
      ...file,
      flow: { ...file.flow, groups: [{ ...group, values }] },
    });
    // The instance's own hold searches outward. Its siblings can read the local default.
    assert.throws(() => checkSaveBindings(instance({ hold: value })), /g.hold still uses "hold"/);
    checkSaveBindings(instance({ other: value }));
    checkSaveBindings(instance({ hold: value }), [{ name: "hold", type: "number", value: 52 }]);
  }
  assert.throws(
    () => checkSaveBindings({ ...file, variables: [{ name: "twice", type: "number", ...formula }] }),
    /twice still uses "hold"/,
  );
  assert.throws(
    () => checkSaveBindings({ ...file, overrides: { variables: { gain: formula } } }),
    /gain still uses "hold"/,
  );
  assert.throws(
    () => checkSaveBindings({ ...file, overrides: { objects: { motor: { props: { speed: dangling } } } } }),
    /motor.speed still uses "hold"/,
  );
  const local = { name: "hold", type: "number" as const, expr: "hold * 2" };
  const linked = { ...group, source: { name: "part", path: "part.pss" }, mask: undefined, values: { gain: formula } };
  const doc = { ...file, flow: { ...file.flow, groups: [linked] } };
  checkSaveBindings(doc, [], { ...file.flow, groups: [{ ...linked, mask: group.mask }] });
  assert.throws(
    () => checkSaveBindings(doc, [], { ...file.flow, groups: [{ ...linked, mask: [local] }] }),
    /g.hold still uses "hold"/,
  );
  checkSaveBindings({ ...doc, flow: { ...doc.flow, groups: [{ ...linked, values: { hold: 3 } }] } }, [], {
    ...file.flow,
    groups: [{ ...linked, mask: [local] }],
  });
});

test("ordinary Save keeps extensions and blocks a canvas-only reversal of a pending rename", () => {
  const file = (name: string) => {
    const { flow, variables, variableOverrides } = scoped(name);
    return {
      paperboat: 1 as const,
      station: { name: "scratchpad" },
      flow,
      variables,
      overrides: { variables: variableOverrides },
    };
  };
  const before = file("hold"),
    after = file("changed");
  const original = { ...before, extra: { custom: true } };
  assert.deepEqual(ordinaryDocument(original, before, after), { ...after, extra: original.extra });
  const station = ["threshold", "hold_2"].map((name) => ({ name, type: "number" as const, value: 1 }));
  checkSaveBindings(after, station);
  for (const baseline of [before, after]) {
    const stale = ordinaryDocument(baseline, baseline, { ...after, flow: before.flow });
    assert.throws(() => checkSaveBindings(stale, station), /still uses "hold"/);
  }
});

test("only undo restores the original wire, omitted defaults and hidden fields after a deletion", () => {
  const file: StationFlow = { paperboat: 1, station: { name: "scratchpad" }, flow: structuredClone(graph) };
  const view = structuredClone(file);
  delete file.flow.nodes[0].params;
  Object.assign(file.flow.nodes[0], { ext: 611, mirror: false });
  Object.assign(file.flow.edges[0], { tag: "original" });
  const source = { file: file.flow, view: view.flow };
  const deleted = { ...view, flow: { nodes: view.flow.nodes.slice(1), edges: [] } };
  const written = ordinaryDocument(file, view, deleted, source);
  assert.deepEqual(written, deleted);
  assert.deepEqual(ordinaryDocument(written, deleted, view, source), file);
  const newBlock = structuredClone(view.flow.nodes[0]);
  const newWire = { from: first.from, to: first.to };
  const replacement = { ...deleted.flow, nodes: [...deleted.flow.nodes, newBlock], edges: [newWire] };
  assert.deepEqual(ordinaryGraph({ view: deleted.flow, file: written.flow }, replacement), replacement);
});

test("ordinary Save transfers independent changes without normalizing untouched fields", () => {
  const file: StationFlow = {
    paperboat: 1,
    station: { name: "scratchpad" },
    variables: [{ name: "hold", type: "number", value: 52 }],
    flow: structuredClone(graph),
    ui: { lock: { arrange: true } },
    run: { duration: 1 },
    overrides: { variables: { gain: { expr: "hold + 2" } } },
  };
  Object.assign(file.flow, { custom: true });
  Object.assign(file.flow.edges[0], { tag: "wire" });
  Object.assign(file.flow.nodes[0], { ext: { title: "note" }, mirror: false });
  assert.ok(file.overrides);
  Object.assign(file.overrides, { extra: 7 });
  const baseline = structuredClone(file);
  delete baseline.ui;
  baseline.flow.nodes.reverse();
  baseline.flow.nodes[0].params = {};
  baseline.flow.nodes[1].params = { x: 1, y: 1, implicit: 3 };
  function edit(doc: StationFlow) {
    assert.ok(doc.variables && doc.overrides);
    doc.variables[0].name = "changed";
    doc.overrides.variables = { gain: { expr: "changed + 2" } };
    doc.run = { dt: 0.01 };
    doc.board = { columns: 4, instruments: [] };
    const a = doc.flow.nodes.find((n) => n.id === "a");
    assert.ok(a?.params);
    a.params.x = { var: "changed" };
    a.pos = [36, 18];
    delete a.comment;
    delete doc.flow.edges[0].points;
    doc.flow.nodes.push({ id: "c", type: "target" });
    return doc;
  }
  const next = edit(structuredClone(baseline));
  const expected = edit(structuredClone(file));
  const written = ordinaryDocument(file, baseline, next);
  assert.deepEqual(written, expected);
  assert.deepEqual(ordinaryDocument(written, next, next), expected);
  const stale = structuredClone(baseline);
  assert.ok(stale.flow.nodes[1].params);
  stale.flow.nodes[1].params.y = 87;
  assert.throws(() => ordinaryDocument(file, stale, edit(structuredClone(stale))), /disagree/);
});

test("recovery splits a rename from positions only, leaving both edits subject to validation", () => {
  const before = scoped("hold"),
    renamed = scoped("changed"),
    after = move(renamed, "x", 36);
  const edits = recoveryEdits(before, after);
  assert.deepEqual(edits, [
    { before, after: renamed },
    { before: renamed, after },
  ]);
  const adapter = flowAdapter(topology, (e) => assert.fail(String(e)));
  assert.deepEqual(
    edits.reduce((doc, step) => adapter.apply(doc, step, "local"), before as LiveDocument),
    after,
  );
  assert.throws(() => applyEdit({ before, after }, before));
  assert.throws(() => recoveryEdits(before, { ...after, variables: [{ name: "changed", value: 71, type: "number" }] }));
  assert.throws(() => recoveryEdits(before, { ...after, flow: { ...after.flow, groups: before.flow.groups } }));
});

test("Board arrangements merge independent instruments and undo only our own gesture", () => {
  const layout = (x: number, y: number): LiveDocument => ({
    flow: graph,
    board: {
      columns: 6,
      instruments: [
        { block: "a", at: [x, 0] },
        { block: "b", at: [3, y] },
      ],
    },
  });
  const before = layout(0, 0),
    after = layout(1, 0),
    peer = layout(0, 1);
  const merged = applyEdit({ before, after }, peer);
  assert.deepEqual(merged, layout(1, 1));
  const history = new FlowHistory(topology);
  history.add({ before, after });
  history.peer(merged);
  assert.deepEqual(history.step(merged, false)?.after, peer);
  assert.deepEqual(history.step(peer, true)?.after, merged);
  assert.throws(() => applyEdit({ before, after }, layout(2, 0)), /another edit/i);
});

test("steps that may be in the file already go on it without a clash, and lose no block of ours", () => {
  const block = (id: string, x: number) => ({
    id,
    type: "constant",
    params: { value: x },
    pos: [0, 0] as [number, number],
  });
  const doc = (nodes: ReturnType<typeof block>[], edges: GraphEdge[] = []): LiveDocument => ({
    flow: { nodes, edges },
  });
  const values = (d: LiveDocument) => Object.fromEntries(d.flow.nodes.map((n) => [n.id, n.params!.value]));
  const wire: GraphEdge = { from: ["a", "y"], to: ["b", "u"] };
  const base = doc([block("a", 1), block("b", 2), block("c", 3)], [wire]);
  // the file has our step (its answer was lost), and another's change of a different block on top
  for (const [name, ours] of [
    ["a block deleted", doc([block("a", 1), block("b", 2)], [wire])],
    ["a block added", doc([...base.flow.nodes, block("d", 4)] as ReturnType<typeof block>[], [wire])],
    ["a block changed", doc([block("a", 1), block("b", 7), block("c", 3)], [wire])],
  ] as const) {
    const theirs = structuredClone(ours);
    theirs.flow.nodes[0]!.params = { value: 9 };
    assert.deepEqual(carry([{ before: base, after: ours }], theirs), theirs, name);
  }
  // another took out a block we changed: ours is there again, with its wire; one we didn't change stays out
  const changed = doc([block("a", 5), block("b", 2), block("c", 3)], [wire]);
  const gone = carry([{ before: base, after: changed }], doc([block("c", 3)]));
  assert.deepEqual(values(gone), { c: 3, a: 5 });
  assert.deepEqual(gone.flow.edges, []);
  const back = carry([{ before: base, after: changed }], doc([block("b", 2), block("c", 3)]));
  assert.deepEqual(values(back), { b: 2, c: 3, a: 5 });
  assert.deepEqual(back.flow.edges, [wire]);
  // a wire of ours to a block that was taken out brings it back
  const other: GraphEdge = { from: ["c", "y"], to: ["b", "w"] };
  const wired = doc(base.flow.nodes as ReturnType<typeof block>[], [wire, other]);
  const rewired = carry([{ before: base, after: wired }], doc([block("a", 1), block("b", 2)], [wire]));
  assert.deepEqual(values(rewired), { a: 1, b: 2, c: 3 });
  assert.deepEqual(rewired.flow.edges, [wire, other]);
});

test("a step in the file already brings no second variable, group or card, and keeps another's beside ours", () => {
  const nodes = [{ id: "a", type: "constant" }];
  const empty: LiveDocument = { flow: { nodes, edges: [] }, variables: [] };
  const gain = { name: "k", type: "number" as const, value: 1 },
    theirGain = { name: "m", type: "number" as const, value: 2 };
  const added: LiveDocument = { ...empty, variables: [gain] };
  const file: LiveDocument = { ...empty, variables: [gain, theirGain] };
  assert.deepEqual(carry([{ before: empty, after: added }], file), file);
  assert.deepEqual(carry([{ before: empty, after: added }], { ...empty, variables: [theirGain] }), {
    ...empty,
    variables: [theirGain, gain],
  });
  const named: LiveDocument = { ...added, variables: [{ ...gain, name: "gain" }] };
  assert.deepEqual(carry([{ before: added, after: named }], named), named);
  const framed: LiveDocument = {
    ...added,
    flow: { nodes, edges: [], groups: [{ id: "f", kind: "story", nodes: ["a"] }] },
  };
  assert.deepEqual(carry([{ before: added, after: framed }], framed), framed);
  const card = { columns: 6, instruments: [{ block: "a", at: [0, 0] as [number, number] }] };
  assert.deepEqual(carry([{ before: added, after: { ...added, board: card } }], { ...added, board: card }), {
    ...added,
    board: card,
  });
});

test("two windows that saw a linked file change write its new source without a clash", () => {
  const link = (sum: string): LiveDocument => ({
    flow: {
      nodes: [],
      edges: [],
      groups: [{ id: "c", kind: "subsystem", nodes: [], source: { path: "c.pss", sha256: sum } }],
    },
  });
  const step = { before: link("old"), after: link("new") };
  assert.deepEqual(applyEdit(step, link("new")), link("new"), "the other's came first");
  assert.throws(() => applyEdit(step, link("other")), /changed the same/, "two files seen are still two edits");
});
