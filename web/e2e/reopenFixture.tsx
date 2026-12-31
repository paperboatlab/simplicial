import "@paperboatlab/ui/tokens.css";
import "@paperboatlab/ui/ui.css";
import { useRef, useState } from "react";
import { createRoot } from "react-dom/client";
import { useExampleOffer } from "../src/exampleOffer.ts";
import { useFileNeeds } from "../src/fileNeeds.tsx";
import type { BlockDef, SubsystemFile, ToolkitStatus } from "../src/protocol.ts";

const TOOLKITS: ToolkitStatus[] = [{ name: "base", repo: "", installed: true }];
const BLOCKS: BlockDef[] = [];

const PSS: SubsystemFile = {
  paperboat: 1,
  kind: "subsystem",
  name: "lift-control",
  toolkits: [{ name: "control", version: "^0.3.1" }],
  flow: {
    nodes: [
      { id: "in1", type: "inport", pos: [0, 0] },
      { id: "k", type: "lqr", pos: [120, 0] },
      { id: "out1", type: "outport", pos: [240, 0] },
    ],
    edges: [
      { from: ["in1", "y"], to: ["k", "u"] },
      { from: ["k", "y"], to: ["out1", "u"] },
    ],
  },
};

function Fixture() {
  const workingRef = useRef(document.documentElement.dataset.working === "1");
  const [failures, setFailures] = useState<string[]>([]);
  const notes = { show: () => "notice-1" };
  const failed = (id: string, err: unknown) => setFailures((old) => [...old, `${id}: ${String(err)}`]);
  const example = useExampleOffer(undefined, notes as never, failed as never, () => workingRef.current);
  const fileNeeds = useFileNeeds({
    toolkits: TOOLKITS,
    blocks: BLOCKS,
    restart: () => {},
    waits: () => false,
    working: () => workingRef.current,
    log: () => {},
    showConsole: () => {},
    launcherFailed: (e: Error) => setFailures((old) => [...old, `launcher: ${String(e)}`]),
  });

  return (
    <main>
      <button type="button" onClick={() => void example.openAnExample("Rigs/Pendulum")}>
        Open example
      </button>
      <button type="button" onClick={() => fileNeeds.check("lift-control.pss", PSS)}>
        Check file
      </button>
      {fileNeeds.notices}
      {fileNeeds.offer}
      {example.offer}
      <output data-testid="failures">{failures.join("|")}</output>
    </main>
  );
}

createRoot(document.getElementById("root")!).render(<Fixture />);
