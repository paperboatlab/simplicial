// windowTypes.test.ts's page: every window of Simplicial's own, one a load, the one the address's # names; each holds more
// than a window of 600 has room for where it can. window.windows lists them. Tune, a floating window, is in e2e/tune.
import "@paperboatlab/ui/tokens.css";
import "@paperboatlab/ui/ui.css";
import "../src/app.css";
import { applyScale, type Scale } from "@paperboatlab/ui";
import type { ReactNode } from "react";
import { createRoot } from "react-dom/client";
import { BlockLibrary } from "../src/flow/BlockLibrary.tsx";
import type { FlowNode } from "../src/flow/flowModel.ts";
import { packageNames } from "../src/flow/librarySearch.ts";
import { MaskDialog } from "../src/flow/MaskDialog.tsx";
import { ProjectNotice } from "../src/ProjectNotice.tsx";
import type { BlockDef } from "../src/protocol.ts";
import { Review } from "../src/Review.tsx";
import { RunSettingsDialog } from "../src/RunSettingsDialog.tsx";
import { SaveResultsDialog } from "../src/SaveResultsDialog.tsx";
import { StationPicker } from "../src/StationPicker.tsx";
import { TakenOut } from "../src/TakenOut.tsx";
import { UploadDialog } from "../src/UploadDialog.tsx";

declare global {
  interface Window {
    windows: string[];
    applyScale: (scale: Scale) => void;
  }
}
document.documentElement.dataset.app = "simplicial";
window.applyScale = applyScale;

const nothing = () => {};
const never = async () => null;
const many = <T,>(n: number, make: (i: number) => T): T[] => Array.from({ length: n }, (_, i) => make(i));

const blocks: BlockDef[] = many(40, (i) => ({
  type: `gain${i}`,
  label: `Gain of channel ${i}`,
  kind: "function",
  group: i < 20 ? "math" : "signal",
  inputs: [{ id: "u", type: "signal" }],
  outputs: [{ id: "y", type: "signal" }],
  params: [{ id: "k", type: "number", default: 1 }],
}));
const nodes: FlowNode[] = [
  {
    id: "g1",
    type: "frame",
    position: { x: 0, y: 0 },
    data: {
      kind: "subsystem",
      label: "Speed controller",
      collapsed: true,
      seconds: 0,
      reset: false,
      size: { w: 400, h: 300 },
      mask: many(9, (i) => ({ name: `gain${i}`, label: `Gain ${i}`, type: "number" as const, value: i, unit: "V" })),
    },
  },
  ...many(
    6,
    (i): FlowNode => ({
      id: `b${i}`,
      type: "block",
      parentId: "g1",
      position: { x: 0, y: 0 },
      data: { def: blocks[i], params: { k: { var: `gain${i}` } } },
    }),
  ),
];

const OWN: Record<string, ReactNode> = {
  blockLibrary: (
    <BlockLibrary
      blocks={blocks}
      toolkits={[]}
      names={packageNames([], [])}
      used={{}}
      onAdd={nothing}
      onClose={nothing}
    />
  ),
  mask: <MaskDialog id="g1" nodes={nodes} known={[]} setNodes={nothing} onSave={never} lock="" onClose={nothing} />,
  noticeLooked: (
    <ProjectNotice
      notice={{
        title: "Can't find the station",
        text: [
          "motor-loop.psf is a flow on MotorStation. No station called MotorStation is anywhere Simplicial looked:",
        ],
        looked: many(12, (i): [string, string] => [`/home/ada/lab/stations/bench-${i}`, "no station.toml"]),
        actions: [
          { label: "Find the station…", primary: true },
          { label: "Open without a station" },
          { label: "Cancel" },
        ],
      }}
      onClose={nothing}
    />
  ),
  noticeSwitch: (
    <ProjectNotice
      notice={{
        title: "Open it on its station?",
        text: ["motor-loop.psf is a flow on MotorStation, which is at /home/ada/lab/stations/motor."],
        actions: [{ label: "Switch", primary: true }, { label: "New window" }, { label: "Cancel" }],
      }}
      onClose={nothing}
    />
  ),
  review: (
    <Review
      misfits={many(14, (i) => ({ key: `motor.gain${i}`, why: "MotorStation has no such property" }) as never)}
      station="MotorStation"
      file="motor-loop.psf"
      onApply={nothing}
      onClose={nothing}
    />
  ),
  runSettings: (
    <RunSettingsDialog
      name="MotorStation"
      defaults={{ mode: "clock", duration: 10, dt: 0.01 }}
      value={{}}
      onChange={nothing}
      onClose={nothing}
    />
  ),
  saveResults: (
    <SaveResultsDialog
      run={{ id: "1", progress: 1, status: "done" } as never}
      monitors={many(14, (i) => `scope${i}`)}
      flowPath="/w/motor-loop.psf"
      fidelity="RK45 · dt 0.01 s"
      ask={{ monitor: "scope1", range: [0, 5] }}
      onSave={async () => {}}
      onClose={nothing}
    />
  ),
  station: (
    <StationPicker
      current="ws://localhost:51301"
      onClose={nothing}
      onStation={nothing}
      onAddress={nothing}
      onOpenPst={nothing}
      recentPst={many(12, (i) => `/home/ada/lab/stations/bench-${i}.pst`)}
      onRecent={nothing}
    />
  ),
  takenOut: <TakenOut by="Grace" download={nothing} onClose={nothing} />,
  upload: (
    <UploadDialog
      board="Mk2"
      controls={many(10, (i) => ({ name: `setpoint${i}`, kind: "number" as const, value: i, unit: "rad/s" }))}
      onUpload={nothing}
      onClose={nothing}
    />
  ),
};

window.windows = Object.keys(OWN);
const name = location.hash.slice(1);
createRoot(document.getElementById("root")!).render(OWN[name] ?? null);
