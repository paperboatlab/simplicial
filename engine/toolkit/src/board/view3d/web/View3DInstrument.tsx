import { Instrument } from "@paperboatlab/ui/plot";
import { SceneView } from "@paperboatlab/ui/stage";
import type { InstrumentProps } from "@paperboat/host";

/** The Board's 3D view: the Station's scene itself, on the kit's stage, to keep it in view while the Flow and Board run. It has no wire of its own. Its `grid` setting off hides the floor grid; on, there is one unless the Station's own view has none. While a run goes the arrow keys are its Key blocks', not the view's. */
export function View3DInstrument({ name, state, scene, params }: InstrumentProps) {
  const count = Object.keys(state.entities).length;
  const wanted = params?.grid !== false && params?.grid !== 0;
  return (
    <Instrument
      name={name}
      detail="3D view"
      value={count === 1 ? "1 object" : `${count} objects`}
      idle={!count}
      hint={count ? undefined : "Add an object or a mesh on the Station"}
      className="view3d"
    >
      {count > 0 && (
        <SceneView
          key={JSON.stringify(state.view)}
          view={state.view}
          grid={wanted && (state.view.mode !== "3d" || state.view.grid !== false)}
          entities={scene}
          meshes={state.meshes}
          cube="compact"
          keys={state.run?.status !== "running"}
        />
      )}
    </Instrument>
  );
}
