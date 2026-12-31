// A block on the Flow canvas, drawn with the kit's faces (@paperboatlab/ui/canvas): everything it shows comes
// from the station's BlockDef. A block with a plate (`view.compact` or an icon) draws as the plate; double-click
// floats its card over it, and the card's unfold key puts the card on the canvas instead (`unfolded`, saved),
// making room for it. Other blocks are always their card. In and Out blocks are the pills of a group's ports, and a
// Note is its text (Note.tsx).
import {
  BlockCard,
  CardSign,
  CompactBlock,
  type IconDef,
  MatrixCells,
  ParamRow,
  PortHandle,
  iconValid,
  rotateIcon,
  signOf,
  usePortLayout,
  usePortsMeasured,
} from "@paperboatlab/ui/canvas";
import { Position, useReactFlow, useStore, type NodeProps } from "@xyflow/react";
import { Fragment, useContext, useLayoutEffect, useRef, useState } from "react";
import { runWord } from "../engine.ts";
import { STATION_WAITS } from "../locks.ts";
import type { ParamDef, ParamValue } from "../protocol.ts";
import { useBinding, useRound } from "./Binding.tsx";
import { hasOwnParams, raggedRow, toForm } from "./forms.ts";
import {
  BoardLive,
  ConnectorsContext,
  Latest,
  Lock,
  OnBlocks,
  Pins,
  RunStates,
  SavedAt,
  Tune,
  Vars,
} from "./flowContexts.ts";
import { isPinParam, pinNote, pinOptions } from "./pins.ts";
import { makeRoom, type Rect } from "./flowLayout.ts";
import { hasPlate, hasStepPorts, inForm, type BlockNode, type Wire } from "./flowModel.ts";
import { isNote } from "./drawn.ts";
import { Note } from "./Note.tsx";
import { isPortType, OUTER, PORT_IN, portBlocksOf } from "./portBlocks.ts";
import { useSeriesFile, useSeriesGlyph } from "./seriesFile.ts";
import { SeriesParams } from "./SeriesParams.tsx";
import { isPid } from "./tune.ts";
import { composing } from "@paperboatlab/ui";

/** A card's head: what it sits above its port body, so a plate's ports line up with the card's. */
const HEAD = 28;
const nodeEl = (id: string) => document.querySelector<HTMLElement>(`.react-flow__node[data-id="${CSS.escape(id)}"]`);

/** Whether the block's drawing says its latest value: a Display's `{live}`. */
const saysLatest = (icon: IconDef | undefined) =>
  iconValid(icon) && icon.g.some((shape) => shape.t === "text" && shape.s.includes("{live}"));

export function Block(props: NodeProps<BlockNode>) {
  const { data } = props;
  if (isPortType(data.def.type)) return <PortPill {...props} />;
  if (isNote(data)) return <Note {...props} />;
  return saysLatest(data.def.view?.icon) ? <LiveFace {...props} /> : <BlockFace {...props} />;
}

/** A block that says its latest value: it alone is drawn again with every value of a run. */
function LiveFace(props: NodeProps<BlockNode>) {
  return <BlockFace {...props} latest={{ value: useContext(Latest)(props.id) }} />;
}

/** A setting that takes a number only: no variable is offered while its field sends to a board. */
const NO_VARS: never[] = [];

function BlockFace({ id, data, selected, parentId, latest }: NodeProps<BlockNode> & { latest?: { value: unknown } }) {
  const { updateNodeData, setNodes, getNode } = useReactFlow<BlockNode, Wire>();
  const states = useContext(RunStates);
  const lock = useContext(Lock);
  const boardLive = useContext(BoardLive);
  const vars = useContext(Vars);
  const { params, missing, commented, commentMode, comment, unfolded } = data;
  const def = inForm(data.def, params);
  const word = runWord(states, id);
  const connectors = useContext(ConnectorsContext);
  const on = useContext(OnBlocks).has(id);
  const live = latest ? latest.value : on;
  const tuning = useContext(Tune);
  const pins = useContext(Pins);
  const [noteOpen, setNoteOpen] = useState(false);
  // Ports that follow a param come and go, and all of them move as the block turns or unfolds: they are measured again.
  const portKey = [...def.inputs, ...def.outputs].map((p) => p.id).join(",");
  usePortsMeasured(id, JSON.stringify([portKey, data.rotation, data.mirror, data.ports, unfolded]));
  const plated = hasPlate(def, missing);
  const gone = missing && lock !== STATION_WAITS; // said on the card: the station is here and has no such block
  const plate = plated && !unfolded;
  const ports = usePortLayout({
    id,
    def,
    sides: data.ports,
    save: (ports) => updateNodeData(id, { ports }),
    disabled: missing || !!lock,
    sign: (p, dir) => (dir === "in" ? signOf(def, params, def.inputs.indexOf(p)) : ""),
    handles: !plate, // a floating card's ports are the plate's dots under it
  });
  const setParam = (param: string, v: ParamValue) => updateNodeData(id, { params: { ...params, [param]: v } });

  // Unfold on the canvas: the card's port body takes the plate's place (its head above), then
  // what it grew over moves aside. Fold: the plate back where the card's body was.
  const moved = useRef<Rect | "fold" | null>(null);
  const move = (dx: number, dy: number, change: Partial<BlockNode["data"]> = {}) =>
    setNodes((ns) =>
      ns.map((n) =>
        n.id === id
          ? { ...n, position: { x: n.position.x + dx, y: n.position.y + dy }, data: { ...n.data, ...change } }
          : n,
      ),
    );
  const toggleUnfold = () => {
    const node = getNode(id);
    if (!node) return;
    if (unfolded) {
      moved.current = "fold";
      move(0, HEAD, { unfolded: undefined });
      return;
    }
    const p = nodeEl(id)?.querySelector<HTMLElement>(".plate");
    const was = {
      x: node.position.x + (p?.offsetLeft ?? 0),
      y: node.position.y + (p?.offsetTop ?? 0),
      w: p?.offsetWidth ?? 64,
      h: p?.offsetHeight ?? 56,
    };
    moved.current = was;
    move(was.x - node.position.x, was.y - node.position.y - HEAD, { unfolded: true });
  };
  useLayoutEffect(() => {
    const was = moved.current;
    moved.current = null;
    const el = nodeEl(id);
    if (!was || !el) return;
    if (was === "fold") {
      const off = el.querySelector<HTMLElement>(".plate")?.offsetLeft ?? 0; // a caption wider than the plate centres it
      if (off) move(-off, 0);
    } else
      setNodes(
        (ns) =>
          makeRoom(ns, id, was, { x: was.x, y: was.y - HEAD, w: el.offsetWidth, h: el.offsetHeight }) as BlockNode[],
      );
    // eslint-disable-next-line react-hooks/exhaustive-deps
  }, [unfolded]);

  // A bound param's chip: the variable's value after it; a click shows the binding (Show it, or Unbind).
  const { binding, onBound, comesTo } = useBinding({
    defs: def.params,
    valueOf: (p) => params[p],
    set: setParam,
    lock,
    parent: parentId,
    round: useRound(),
  });
  // From series: its file, read for its card and for the shape on its plate
  const place = useContext(SavedAt);
  const named = def.series_from ? params.file : undefined;
  const file = typeof named === "string" ? named : comesTo(named);
  const read = useSeriesFile(place, file);
  const shape = useSeriesGlyph(read.results, String(params.signal ?? ""));
  const under = (noteOpen || binding) && (
    <>
      {binding}
      {noteOpen && (
        <textarea
          aria-label={`Note on ${def.label}`}
          placeholder="Notes or formulas…"
          autoFocus
          value={comment ?? ""}
          readOnly={!!lock}
          title={lock || undefined}
          onChange={(e) => updateNodeData(id, { comment: e.target.value || undefined })}
        />
      )}
    </>
  );

  // The kind of value a block holds (Constant's): the other rows are that kind's own, so they change with it.
  const typed = hasOwnParams(data.def);
  const portTexts = [def.ports_from, def.inputs_from, def.outputs_from, def.series_from];
  const row = (p: ParamDef) => {
    const kind = typed && p.id === "form";
    // the value its plate shows: a text on as many lines as it needs, a matrix with its cells under its rows
    const shown = def.view?.shows === p.id;
    const note = !def.inputs.length && !def.outputs.length; // words to read, whole
    const ragged = p.type === "matrix" ? raggedRow(params[p.id]) : "";
    // a number the program on a board can take as it runs: one of its own, which a variable's isn't
    const toBoard = typeof params[p.id] === "object" ? undefined : boardLive(id, p.id);
    // a setting that names a board's pin is a list of them
    const pin = isPinParam(p) ? p : undefined;
    const set = String(params[p.id] ?? p.default);
    return (
      <Fragment key={p.id}>
        <ParamRow
          // a text that decides the block's ports is taken when it is finished: each key on the way could take a port
          // away, and its wire with it
          waits={p.type === "text" && portTexts.includes(p.id)}
          def={pin ? { ...pin, type: "enum", options: pinOptions(pin.pins, set, pins.board) } : p}
          {...(pin
            ? {
                choice: (option: string) =>
                  pinNote(option, { block: id, setting: p.id, list: pin.pins }, pins.held, pins.types, pins.board),
              }
            : {})}
          label={kind ? "type" : undefined}
          value={params[p.id]}
          disabled={missing || (!!lock && !toBoard)}
          computed={comesTo(params[p.id])}
          vars={toBoard ? NO_VARS : vars.hints}
          lines={shown || note}
          onChange={(v) => {
            if (kind) return updateNodeData(id, { params: toForm(data.def, params, String(v), vars.list) });
            // binding it to a variable is another program: it takes a new Run
            if (toBoard && typeof v !== "number") return;
            toBoard?.(v as number);
            setParam(p.id, v);
          }}
          onBound={() => onBound(p.id)}
        />
        {shown && p.type === "matrix" && (
          <MatrixCells
            label={p.id}
            value={params[p.id]}
            disabled={missing || !!lock}
            onChange={(v) => setParam(p.id, v)}
          />
        )}
        {ragged && (
          <p className="param-range" role="alert">
            {p.id}: {ragged}
          </p>
        )}
      </Fragment>
    );
  };

  // the block as it is drawn: a From series' icon is its signal's shape, and a turned block's is turned with it
  const icon = shape ?? def.view?.icon;
  const placed =
    (data.rotation || data.mirror) && icon ? rotateIcon(icon, { rotation: data.rotation, mirror: data.mirror }) : icon;
  const drawn = placed ? { ...def, view: { ...def.view, icon: placed } } : def;
  const card = (
    <BlockCard
      name={missing ? def.type : def.label}
      kind={missing && !gone ? "" : def.kind} // a waiting block's kind is not known yet
      state={gone ? "missing" : word}
      problem={pins.taken.get(id)}
      commented={commented ? (commentMode === "through" ? "through" : "out") : undefined}
      linked={def.linked}
      linkedId={def.linked ? id : undefined}
      step={hasStepPorts(def)}
      selected={!!selected && !plate}
      note={comment}
      onNote={() => setNoteOpen((o) => !o)}
      fold={plated ? (unfolded ? "fold" : "unfold") : undefined}
      onFold={toggleUnfold}
      keys={
        !missing &&
        isPid(data.def) && (
          <button
            type="button"
            className="key quiet sm block-fold nodrag"
            aria-pressed={tuning.id === id}
            title="Find its gains by how fast and how calm the loop should be"
            onClick={() => tuning.toggle(id)}
          >
            tune
          </button>
        )
      }
      under={under || undefined}
      title={
        gone
          ? `This station has no "${def.type}" block: its params and wires are kept. Replace or delete it.`
          : def.linked
            ? `Linked to station object ${id}: set its properties on the Station`
            : undefined
      }
      glyph={<CardSign def={drawn} params={params} live={live} />}
      ports={ports}
      params={
        def.params.length > 0 &&
        (def.series_from && !missing ? (
          <SeriesParams
            defs={def.params}
            params={params}
            place={place}
            file={file}
            disabled={!!lock}
            set={(patch) => updateNodeData(id, { params: { ...params, ...patch } })}
            row={row}
          />
        ) : (
          def.params.map(row)
        ))
      }
    />
  );
  if (!plate) return card;
  return (
    <CompactBlock
      id={id}
      def={drawn}
      sides={data.ports}
      params={params}
      selected={!!selected}
      commented={commented}
      word={word}
      problem={pins.taken.get(id)}
      card={card}
      connectors={connectors}
      live={live}
    />
  );
}

/**
 * An In or Out block, drawn as the pill a subsystem's port is inside it: `In 2`, its number among
 * its group's Ins top to bottom (the port it is on the group's block), then its name if it has
 * one. Double-click the pill to name it; Enter keeps, Escape cancels, empty goes back to `In 2`.
 */
function PortPill({ id, data, selected }: NodeProps<BlockNode>) {
  const { updateNodeData } = useReactFlow<BlockNode, Wire>();
  const lock = useContext(Lock);
  const into = data.def.type === PORT_IN;
  const name = String(data.params.name ?? "").trim();
  // Its number among the In (or Out) blocks beside it: re-read only when that number changes.
  const index = useStore((s) => {
    const me = s.nodeLookup.get(id);
    const kin = [...s.nodeLookup.values()].filter(
      (n) => n.parentId === me?.parentId && (n.data as BlockNode["data"]).def?.type === data.def.type,
    );
    return portBlocksOf(kin).find((p) => p.node.id === id)?.index ?? 1;
  });
  const [editing, setEditing] = useState(false);
  const cancel = useRef(false);
  const tag = `${into ? "In" : "Out"} ${index}`;
  return (
    <div
      className={`port-pill ${into ? "in" : "out"}${selected ? " selected" : ""}`}
      title={`${into ? "Input" : "Output"} ${index} of the group${name ? `: ${name}` : ""}. ${lock || "Double-click to name it"}`}
      onDoubleClick={(e) => (e.stopPropagation(), !lock && setEditing(true))}
    >
      {/* The port facing outside the group is the group's own: there, not drawn here. */}
      <PortHandle
        type={into ? "target" : "source"}
        position={into ? Position.Left : Position.Right}
        id={OUTER}
        className="outer"
      />
      {!into && <PortHandle type="target" position={Position.Left} id="u" />}
      <span className="port-pill-tag">{tag}</span>
      {editing ? (
        <input
          className="port-pill-name nodrag"
          autoFocus
          defaultValue={name}
          placeholder="name"
          aria-label={`Name of ${tag}`}
          size={Math.max(4, name.length)}
          onFocus={(e) => e.currentTarget.select()}
          onKeyDown={(e) => {
            if (composing(e)) return;
            if (e.key === "Enter") e.currentTarget.blur();
            if (e.key === "Escape") (cancel.current = true), e.currentTarget.blur();
          }}
          onBlur={(e) => {
            setEditing(false);
            if (!cancel.current) updateNodeData(id, { params: { ...data.params, name: e.currentTarget.value.trim() } });
            cancel.current = false;
          }}
        />
      ) : (
        name && <span className="port-pill-name">{name}</span>
      )}
      {into && <PortHandle type="source" position={Position.Right} id="y" />}
    </div>
  );
}
