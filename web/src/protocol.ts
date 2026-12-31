// Generated from protocol/schema/paperboat-0.schema.json by protocol/gen_ts.py.
// Do not edit: change the schema and run `python3 protocol/gen_ts.py`.

export type VectorComponent = {
  /** The component's label, in vector order. */
  id: string;
  /** The component's unit (m, rad…). */
  unit?: string;
};

export type PortDef = {
  id: string;
  /** signal (a value, the default), step (control in a Step flow), a value's shape (image, points, vector…), or any (any value but a step). A wire joins ports of one type; vector and legacy numbers are compatible. */
  type: string;
  /** Its unit (N, m, rad, m/s…). A wire between two ports with units joins the same unit; a port without one takes any (#4). */
  unit?: string;
  /** A vector's fixed number of values. Absent: any length. */
  dimension?: number;
  /** A vector's ordered component labels and optional per-component units; its length fixes the dimension. */
  components?: VectorComponent[];
  /** A signal port of an elementwise block: it also joins a vector port (the block runs element by element). Absent: false. */
  broadcast?: boolean;
  /** Param id (a boolean); the port exists while it is on. Absent: always. */
  if?: string;
  /** A signal port that carries a matrix. It doesn't join a number's input. Absent: false. */
  matrix?: boolean;
  /** A station's port that is a pin of its board, the port's id the pin (D9): what the pin does. An input the board drives: pwm_out (a share, 0 to 1) or digital_out (on above a half). An output the board reads: analog_in (0 to 1), digital_in (0 or 1) or pullup_in (with the pull-up: the model gives the level, and the flow 1 where the pin is low). Absent: no pin. */
  pin?: "pwm_out" | "digital_out" | "analog_in" | "digital_in" | "pullup_in";
  /** A port that counts only in a simulation; a block with one is a block for hardware. An input takes what stands in for the pin on this computer (a model's signal): on a board it takes nothing, and blocks that only feed it are left out of the program. An output gives a model what goes to the pin. Absent: false. */
  stand_in?: boolean;
};

/** A setting on a block, or a property of a station object. number and boolean reach the block as numbers (boolean: a checkbox, 1 or 0); text, key (a KeyboardEvent.code, picked by pressing it) and file (a path, relative to the descriptor) as text; enum (one of options, a dropdown) as its name (and to an expression, its index). */
export type ParamDef = {
  id: string;
  /** Param id (a boolean); the setting is on the card while it is on, and keeps its value while it is off. Absent: always. */
  if?: string;
  type: "number";
  default: number;
  /** Its unit (kg, N/rad…), shown next to the field; a variable bound to it must be in the same unit. */
  unit?: string;
} | {
  id: string;
  /** Param id (a boolean); the setting is on the card while it is on, and keeps its value while it is off. Absent: always. */
  if?: string;
  type: "boolean";
  default: boolean;
} | {
  id: string;
  /** Param id (a boolean); the setting is on the card while it is on, and keeps its value while it is off. Absent: always. */
  if?: string;
  type: "text" | "key" | "file" | "variable" | "matrix";
  default: string;
  /** A text that names a pin of a board: the list of TargetDef.pins that holds the ones to offer. Absent: no pin. */
  pins?: "analog" | "digital" | "pwm" | "interrupt";
} | {
  id: string;
  /** Param id (a boolean); the setting is on the card while it is on, and keeps its value while it is off. Absent: always. */
  if?: string;
  type: "enum";
  default: string;
  options: string[];
};

/** ink = --text, muted = --line-strong, signal = --signal (live state only). */
export type Stroke = "ink" | "muted" | "signal" | "electrical" | "translational" | "thermal" | "fluid" | "magnetic" | "rotational";

/** 1, 1.5 or 2 px. */
export type Weight = "thin" | "normal" | "wire";

/** Never red: dashed red means missing only. */
export type Dash = "solid" | "axis" | "dash" | "dot" | "dashdot";

/** none, --text, --surface-raised, --surface-sunken, --signal, or --surface-screen (the black of a display, the same in light and dark). */
export type Fill = "none" | "ink" | "raised" | "sunken" | "signal" | "screen" | "electrical" | "translational" | "thermal" | "fluid" | "magnetic" | "rotational";

/** md = 5px. */
export type Corner = "0" | "sm" | "md";

/** A point in the icon's 0..100 box, multiples of 5. */
export type Pt = [number, number];

/** One icon primitive (§3). Attribute values are tokens, never colours or paths. */
export type Prim = {
  t: "line";
  p: Pt[];
  stroke?: Stroke;
  weight?: Weight;
  dash?: Dash;
  fill?: Fill;
  when?: When;
} | {
  t: "poly";
  p: Pt[];
  stroke?: Stroke;
  weight?: Weight;
  dash?: Dash;
  fill?: Fill;
  when?: When;
} | {
  t: "rect";
  x: number;
  y: number;
  w: number;
  h: number;
  corner?: Corner;
  stroke?: Stroke;
  weight?: Weight;
  dash?: Dash;
  fill?: Fill;
  when?: When;
} | {
  t: "ellipse";
  x: number;
  y: number;
  w: number;
  h: number;
  stroke?: Stroke;
  weight?: Weight;
  dash?: Dash;
  fill?: Fill;
  when?: When;
} | {
  t: "arc";
  x: number;
  y: number;
  w: number;
  h: number;
  a0: number;
  a1: number;
  stroke?: Stroke;
  weight?: Weight;
  dash?: Dash;
  fill?: Fill;
  when?: When;
} | {
  t: "text";
  x: number;
  y: number;
  /** May hold {param}, filled like the caption value, and {live}: the block's latest value in a run. */
  s: string;
  font?: "sans" | "mono";
  size?: 12 | 12.5 | 13 | 15 | 30;
  stroke?: Stroke;
  weight?: Weight;
  dash?: Dash;
  fill?: Fill;
  when?: When;
};

export type IconPort = {
  id: string;
  /** Key into the catalog's connectors. */
  class: string;
  side: "left" | "right" | "top" | "bottom";
  /** 0..100 along the edge, a multiple of 5. */
  at: number;
  /** a/b or p/n side, never state. */
  variant?: "hollow" | "filled";
  /** Param id holding n (the vector port model). */
  array?: string;
  /** Param id; the port exists while it is truthy. */
  if?: string;
};

/** A block's custom look in grid cells (64x56 each; at least 1x1). */
export type IconDef = {
  w?: number;
  /** Param id (a boolean); the plate is 2 cells wide while it is on: room for the ports it adds. */
  wide_if?: string;
  h?: number;
  /** Each port on the left and right says its name inside the plate; the plate grows to fit them. */
  names?: boolean;
  g: Prim[];
  ports?: IconPort[];
};

export type ConnectorDef = {
  /** expandable is reserved, not drawn yet. */
  kind: "acausal" | "input" | "output" | "expandable";
  handle: "square" | "diamond" | "ring2" | "triangle" | "circle";
  /** The look the variant swaps to. */
  alt?: "hollow" | "filled";
  size: 8 | 10 | 12;
  weight: 1.2 | 1.8 | 2;
  /** Thermal wires are dashed grey, not red. */
  dash?: "solid" | "dashed";
  /** The connector's own fill, when a user-defined class gives one (#43). */
  color?: string;
  potential?: {
    id: string;
    unit: string;
  }[];
  flow?: {
    id: string;
    unit: string;
  }[];
  stream?: {
    id: string;
    unit: string;
  }[];
};

/** Connector classes the blocks' icon ports refer to (§4), by Modelica class short name. */
export type Connectors = Record<string, ConnectorDef>;

/** What a sheet is (#9): a Signal flow (values flow one way), a Step flow (control passes along step wires), a State flow (transitions between states) or a Model flow (acausal physical connections). */
export type FlowType = "signal" | "step" | "state" | "model";

/** A board a flow can be built for, as a package declares it (targets/<name>.toml). */
export type TargetDef = {
  /** "<package>/<name>": run.on takes it. */
  id: string;
  /** What it is called (Rover Mk2). */
  name: string;
  /** In a few letters (Mk2). */
  short: string;
  /** The USB ids of the board itself, "1209:0001". */
  usb: string[];
  /** Room for a program, bytes. */
  flash: number;
  /** Memory, bytes. */
  ram: number;
  /** Its clock rate, MHz. Absent: not said. */
  mhz?: number;
  /** The most signals a program sends back: what a Scope can show of it. */
  signals: number;
  /** The steps it can take, s. A step is a whole number of `unit`. */
  step: {
    min: number;
    max: number;
    unit: number;
    /** A step of a run the station follows has to be shorter than this; the same as max: a run takes every step the board does. */
    run_max: number;
  };
  /** What a pin setting may name: a setting's `pins` says which list. */
  pins: {
    analog: string[];
    digital: string[];
    pwm: string[];
    interrupt: string[];
    /** Pins that can't be had, whatever the lists say. */
    taken: ({
      pins: string[];
      /** Why, in a few words, for the person. */
      why: string;
      /** Only that list loses them. Absent: every one. */
      of?: "analog" | "digital" | "pwm" | "interrupt";
      /** Only while the flow has a block of this type. Absent: always. */
      by?: string;
    })[];
  };
  picture?: TargetPicture;
  /** The board's file names an emulator of its chip: a run may have it in the board's place (RunSettings.emulated). */
  emulator?: boolean;
};

/** A board as the page draws it (targets/<name>.toml [picture]), in the page's own colours: x to the right and y down, from the board's top left corner. Absent from a target: it has no picture. */
export type TargetPicture = {
  /** The board's width and height; five units to a millimetre keep the words readable. */
  size: [number, number];
  /** Its power light, lit while the board is plugged in. Absent: none. */
  light?: [number, number];
  /** The board and its parts, drawn in this order. */
  shapes: TargetShape[];
  /** The middle of each pin's pad; a name may be on the board more than once (GND). */
  pins: {
    pin: string;
    /** What the board prints at the pad. Absent: the pin's name. */
    text?: string;
    /** x and y. */
    at: [number, number];
  }[];
};

/** A path, a rectangle or a text of a board's picture; `look` says which of the page's colours and letters. */
export type TargetShape = {
  /** An SVG path: commands and numbers only. */
  path: string;
  look: "board" | "metal" | "dark" | "chip" | "header";
} | {
  /** x, y, width, height. */
  rect: [number, number, number, number];
  round?: number;
  look: "board" | "metal" | "dark" | "chip" | "header";
} | {
  text: string;
  /** Where it starts, or its middle or end (align). */
  at: [number, number];
  look: "name" | "part" | "small";
  align?: "middle" | "end";
};

export type BlockDef = {
  type: string;
  label: string;
  /** source pushes into the domain, probe reads it, function computes, monitor shows a value on the Board. */
  kind: "source" | "probe" | "function" | "monitor";
  inputs: PortDef[];
  outputs: PortDef[];
  params: ParamDef[];
  /** Palette group: the domain for its own blocks, else the toolkit package. */
  group?: string;
  /** Spawned by a station object (same id): not in the palette, no params, removed with it. */
  linked?: boolean;
  /** A monitor's instrument on the Board: graph (default), display (the latest value) or image. */
  instrument?: string;
  /** How the UI draws the block: a hint, so a UI without it (or a block without it) draws the normal card. */
  view?: BlockView;
  /** A magic block's forms; its inputs and outputs are the first's, and its form param (an enum) picks one. */
  forms?: Form[];
  /** The blocks that became a form of this one. Constant's: Boolean, Text and Matrix. */
  replaces?: Replaced[];
  /** Settings the block had once and has no more. A flow saved with one is read without it. */
  gone_params?: string[];
  /** The id of a text param that decides the inputs: one per sign character in it (+ adds, - or − subtracts; at most 26; none reads as ++), ids a, b, c… of the first input's type. Sum's signs. A param called names gives one input per name instead (Mux), see outputs_from. */
  ports_from?: string;
  /** The id of a text param whose expression's free names are the inputs: one per identifier in it (other than pi, e and built-in functions, in order of first appearance), of the first input's type. f(t)'s f. */
  inputs_from?: string;
  /** The id of a text param of names (split on spaces and commas: "x v theta") that are the outputs, ids in that order; the first vector input gets one component per name, units by position from a `units` param. Demux's names. (ports_from "names" does the same for the inputs: Mux.) */
  outputs_from?: string;
  /** The id of a text param naming a series' elements ("x v a"; a matrix's rows split by ";") that shapes the outputs, in the unit of the `unit` param: a form with no output gets one port per element; else the first output is a number, a vector with those components, or a matrix. From series' columns. */
  series_from?: string;
  /** The id of a matrix param with a row for each number of the first output: with one row the output is as the block declares it, with several it is a list of numbers. State space's C. */
  rows_from?: string;
  /** The id of a text param whose text is the unit of the outputs. A Slider's unit. */
  unit_from?: string;
  /** It works element by element: its signal ports take vectors too (they are marked broadcast), scalars broadcast, and with any vector in, its outputs are vectors of that length, one instance per element. Absent: false. */
  elementwise?: boolean;
  /** false: its outputs this step don't depend on its inputs this step (an integrator, a delay), so a feedback loop may pass through it. Absent: true. */
  feedthrough?: boolean;
  /** One line in plain words: what it does. Shown on its card in the block browser. Optional. */
  description?: string;
  /** The flow types it works in (#9): the palette offers it only on a sheet of one of these, and the engine refuses it on another. Absent: every flow type. */
  flows?: FlowType[];
};

/** A station object type: a thing on the Station page whose props are edited only there. */
export type ObjectDef = {
  type: string;
  label: string;
  role: "body" | "joint";
  group?: string;
  props: ParamDef[];
  /** Slots naming other station objects (a spring's a and b). */
  links: string[];
  /** The linked block type it spawns on the Flow page, if any. */
  block?: string;
  /** One line in plain words: what it does. Shown on its card in the block browser. Optional. */
  description?: string;
};

/** One shape on the Station's scene. shape: box, sphere (size[0] = radius), cylinder (size[0] = radius, size[1] = length along y), line (pos to `to`), image (a size[0] x size[1] picture facing +z, from src) or mesh (triangles from vertices and indices, coloured by an optional field: values; or from the file src names). */
export type Entity = {
  id: string;
  shape: "box" | "sphere" | "cylinder" | "line" | "image" | "mesh";
  pos: Vec3;
  size?: Vec3;
  /** Radians, applied in x, y, z order. */
  rot?: Vec3;
  /** Factors on top of size. */
  scale?: Vec3;
  to?: Vec3;
  /** A CSS colour. Absent on a mesh from a file (src): the file's own. */
  color?: string;
  /** An image's picture: a URL or a data: URL. A mesh's file (STL, OBJ, PLY, GLB, glTF), from the station's folder: the page asks for it with file.get, and `scale` takes its numbers to the scene's. */
  src?: string;
  /** A mesh's vertices: x, y, z each, in the entity's own frame (pos, rot and scale place it). Shape [n, 3], f32. */
  vertices?: NumberArray;
  /** A mesh's triangles: three vertex indices each, counter-clockwise seen from the front. Shape [m, 3], u32 (or i32, u8). */
  indices?: NumberArray;
  /** A field over a mesh, one number per vertex (a pressure, a stress), that the UI colours over range. Shape [n]. */
  values?: NumberArray;
  /** Draw the mesh's edges over its faces. */
  wireframe?: boolean;
  /** The edge colour; absent: the theme's ink. */
  wireframeColor?: string;
  /** Draw through other geometry (chart axes at the origin, a coordinate cross). */
  overlay?: boolean;
  /** The values that take the low and high ends of the colour scale; absent: the field's own min and max. */
  range?: [number, number];
  /** The field's colour map: parula, viridis, jet, hot, gray, cool, spring, summer, autumn, winter, bone, copper, pink (absent: viridis). */
  colormap?: string;
};

/** Camera hint sent with a scene. 2d: orthographic, looking down -z at center, height units tall. */
export type View = {
  mode: "3d";
  /** Show the floor grid (default true). The user can switch it on or off on the Station page, and that choice wins. */
  grid?: boolean;
  /** The height (y) of the floor grid (default 0): below a model that hangs from the origin. */
  floor?: number;
  /** Where the camera opens, and where Home on the view cube returns it. Default: eye [2, 4, 8], looking at [0, 0, 0]. */
  camera?: {
    /** The camera's position. */
    eye: [number, number, number];
    /** The point it looks at and orbits (default [0, 0, 0]). */
    target?: [number, number, number];
    /** Vertical field of view in degrees (default 50). */
    fov?: number;
  };
} | {
  mode: "2d";
  center: [number, number];
  height: number;
};

export type Graph = {
  /** The sheet's flow type (#9): each block must work in it (inside a story, a Signal flow). Absent: not chosen; nothing is checked, and the UI takes a Step flow if a block has step ports, else a Signal flow. */
  flow?: FlowType;
  nodes: GraphNode[];
  edges: GraphEdge[];
  groups?: GraphGroup[];
};

export type StationObject = {
  id: string;
  type: string;
  props?: Record<string, ParamValue>;
  /** Link slot to the id of the station object filling it. */
  links?: Record<string, string>;
  /** Where it sits in the Station's graph view. */
  pos?: [number, number];
};

export type Station = {
  objects: StationObject[];
};

/** A toolkit, or a package's subsystems, that a package change installed, updated or removed (paperboat#258). */
export type ToolkitChange = {
  /** The add-on's kind: toolkit, or subsystem-library (.pss files for the block library). */
  kind: string;
  name: string;
  version: string;
};

/** One optional external toolkit, as Paperboat lists it, and its status on this machine. */
export type ToolkitStatus = {
  name: string;
  repo: string;
  description?: string;
  /** Whether engine/toolkit/<name>/toolkit.toml is installed. */
  installed: boolean;
  /** Whether the current station requires this toolkit. */
  required?: boolean;
  /** Currently installed release tag or 'dev'/'unknown'. */
  version?: string;
  /** Available release versions from the remote repository, newest first. */
  versions?: string[];
  /** Suggested default release version to install. */
  default?: string;
  /** On an installed toolkit: the host plugin the engine loads for its blocks, its WebAssembly plugin (lib/<name>.plugin.wasm) or its native library. Absent when it has neither (a checkout compiles it in). */
  plugin?: "wasm" | "native";
  /** Ships with the engine (always installed). */
  builtin?: boolean;
  /** On the built-in entry: the packages that ship with the engine, which the block library shelves as built in. */
  packages?: string[];
  /** Block types this toolkit provides (from the package index), so a flow with missing blocks can name the toolkit to install. */
  blocks?: string[];
  /** Set while an operation is running for this toolkit. */
  busy?: "installing" | "updating" | "uninstalling";
};

/** The numbers of formulas, {block: {setting: number}}, a boolean as 0 or 1. */
export type Formulas = Record<string, Record<string, number>>;

/** Somebody who watches or runs on a station: one of a shared hub's people, or the one person of a station that isn't shared (no name or colour). */
export type Person = {
  /** Who, among this station's connections (hello.person). */
  person: string;
  name?: string;
  /** Their colour in the hub, 1 to 5. */
  color?: number;
};

export type GraphNode = {
  id: string;
  type: string;
  params?: Record<string, ParamValue>;
  /** Its place on the Flow canvas; stations ignore it. */
  pos?: [number, number];
  ports?: PortSides;
  rotation?: 0 | 90 | 180 | 270;
  mirror?: boolean;
  /** Whether the block is commented out or bypassed. */
  commented?: boolean;
  /** Comment mode: out (omitted from execution) or through (bypassed). */
  comment_mode?: "out" | "through";
  /** User notes or documentation for this block. */
  comment?: string;
  /** Shown unfolded on the canvas, as its card, instead of as a plate. Stations ignore it. */
  unfolded?: boolean;
};

export type GraphEdge = {
  /** [node, port] */
  from: [string, string];
  /** [node, port] */
  to: [string, string];
  /** The wire's bends on the canvas, [x, y] each, from the source end to the target end; a wire without them is routed automatically. Saved in a flow file; stations ignore it. */
  points?: [number, number][];
};

/** How one instrument draws, kept in the Board layout (it changes during a run without a graph edit and saves with the flow file). The shape is the instrument's own, defined by the toolkit that provides it; the engine and the app only carry it. */
export type InstrumentSettings = Record<string, unknown>;

/** The Board's grid: where each monitor block's instrument sits and how big it is, plus decorations (sections, separators, labels) and tabs. A station ships one as its default (the descriptor's [board]); an instrument not listed falls in where the automatic order puts it, and a block that does not exist is ignored. Decorations and tabs belong to the layout, not the flow: the Flow canvas still decides which instruments exist. */
export type BoardLayout = {
  /** Grid columns; the UI fits fewer on a narrow screen. */
  columns?: number;
  instruments?: ({
    /** The monitor block's id. */
    block: string;
    /** compact: a readout card (1x1 cells); normal: a plot or picture to read at a glance (2x1); large: one to study (2x2); xlarge: one to fill the page with (3x3). Absent: the kind's default (display compact, graph normal, image large). */
    size?: "compact" | "normal" | "large" | "xlarge";
    /** Top-left cell: [column, row]. */
    at?: [number, number];
    /** A custom size in cells, [columns, rows], each at most the grid's columns; it overrides `size`. Only an instrument that can be resized takes one (the Scope, the Graph). */
    span?: [number, number];
    /** The tab it is on (one of `tabs`); absent: the first. */
    tab?: string;
    settings?: InstrumentSettings;
  })[];
  /** Pages of the Board, each with its own grid. A tab strip shows when there are two or more. Absent: one page. */
  tabs?: string[];
  /** Things that are not instruments. section: a titled frame round a group of cells (takes no cells; `at` and `span` [w, h]). hline / vline: a separator on a grid line, in the gap, along `span` columns (hline, from the top of `at`'s row) or rows (vline, down the left of `at`'s column); takes no cells. label: text that takes cells like an instrument (`span` [w, h], default [2, 1]); a section's title and a label's text may hold `{block}` or `{block:.2f}`, which show that monitor's latest value (`{{` and `}}` are braces). console: the Console's lines, in a frame that takes cells (`span` [w, h], default [4, 3]); it has no text. */
  decorations?: ({
    kind: "section" | "hline" | "vline" | "label" | "console";
    /** A section's title, or a label's text. `{name}` shows the monitor block's latest value (else the variable's value), `{block:.2f}` with that many decimals; `{{` and `}}` are literal braces. */
    text?: string;
    /** Top-left cell: [column, row]. */
    at: [number, number];
    /** A separator's length in cells (a whole number); a section's, label's or console's size [columns, rows]. */
    span?: number | [number, number];
    /** A label's look: heading (default) or note. */
    style?: "heading" | "note";
    /** The tab it is on (one of `tabs`); absent: the first. */
    tab?: string;
  })[];
};

/** A group of blocks. subsystem: a block you open to see its insides, like a Simulink subsystem; its ports are its inport and outport blocks (In, Out) and the wires crossing its edge. story: a subsystem that runs as one step of a Step flow (ports in -> next): its blocks once per clock step for params.seconds (0: once), fresh each time if params.reset. visual: a frame that tidies the canvas only. Groups nest (parent); the graph's wires stay flat, block to block, so stations treat a subsystem or a frame as if it weren't there. */
export type GraphGroup = {
  id: string;
  kind: "visual" | "subsystem" | "story";
  label?: string;
  /** Its blocks (not the groups in it: those name it as their parent). */
  nodes: string[];
  /** The group it is in (a subsystem, story or frame); absent: the top level. */
  parent?: string;
  collapsed?: boolean;
  /** Its top-left on the whole canvas; stations ignore it. */
  pos?: [number, number];
  params?: {
    /** How long the story runs when a path arrives (0: once). */
    seconds?: number;
    /** Its blocks start afresh each time a path arrives (a story in a loop starts over). */
    reset?: boolean;
  };
  /** Where a subsystem's or story's ports sit on its block (ids are node::port, or in and next). Stations ignore it. */
  ports?: PortSides;
  /** Ports a subsystem or story shows as a block even where no wire crosses its edge yet, in order. Stations ignore it. */
  expose?: ({
    side: "in" | "out";
    /** [node, port] inside the group: an input for side in, an output for side out. */
    to: [string, string];
  })[];
  /** Story outputs that read as unwired after its path leaves. */
  release?: [string, string][];
  /** A subsystem's or story's own parameters (its mask): the blocks inside refer to them by name, and each takes its value from values, else its default (value). Stations never see them: the page fills them in before a run. */
  mask?: Variables;
  source?: SubsystemSource;
  /** Its parameters' values, by name (a value, or a flow's or Julix's variable); one left out takes its default. Stations never see them: the page fills them in before a run. */
  values?: Record<string, ParamValue>;
};

export type Vec3 = [number, number, number];

/** A param's value: a number, true / false (a boolean param), or text (text, key and file params). Or a reference (#36): {"var": name} takes a variable's value; {"expr": formula} (number and boolean params) a formula over variables. The station resolves references before it makes blocks and objects. */
export type ParamValue = number | boolean | string | {
  /** A variable's name. */
  var: string;
} | {
  /** A formula over number and boolean variables: + - * / ^ %, comparisons, && || ?:, sqrt, sin, min, clamp… */
  expr: string;
};

export type RunStatus = "done" | "failed" | "cancelled";

/** What a run says about a block. A Step flow sends running (a path arrived) and done (it left); a run-once sends every block queued (waiting its turn in this run) before the first runs, then running and done, or cached for a block whose outputs it reused from an earlier run (never running); any run sends failed for the block at fault. */
export type NodeState = "queued" | "running" | "done" | "cached" | "failed";

/** What a monitor says about what it watches (a Lamp): ok, warn (near its limit) or trip (past it). */
export type MonitorState = "ok" | "warn" | "trip";

/** How the Station page shows the station: the built-in scene, a graph of station objects, or the station's own page (web; page is its path on the station's port). */
export type StationView = {
  view: "scene" | "graph" | "web";
  page?: string;
  /** Whether the Station page is offered (default true). False hides it in every view mode; the user can still show it from View. */
  visible?: boolean;
  /** Which 3D corner orientation widget to show on a scene station (default "cube"). */
  orientation?: "cube" | "axes";
};

/** A changed entity in scene.patch: its id and what changed. */
export type EntityPatch = {
  id: string;
  shape?: "box" | "sphere" | "cylinder" | "line" | "image" | "mesh";
  pos?: Vec3;
  size?: Vec3;
  /** Radians, applied in x, y, z order. */
  rot?: Vec3;
  /** Factors on top of size. */
  scale?: Vec3;
  to?: Vec3;
  /** A CSS colour. Absent on a mesh from a file (src): the file's own. */
  color?: string;
  /** An image's picture: a URL or a data: URL. A mesh's file (STL, OBJ, PLY, GLB, glTF), from the station's folder: the page asks for it with file.get, and `scale` takes its numbers to the scene's. */
  src?: string;
  /** A mesh's vertices: x, y, z each, in the entity's own frame (pos, rot and scale place it). Shape [n, 3], f32. */
  vertices?: NumberArray;
  /** A mesh's triangles: three vertex indices each, counter-clockwise seen from the front. Shape [m, 3], u32 (or i32, u8). */
  indices?: NumberArray;
  /** A field over a mesh, one number per vertex (a pressure, a stress), that the UI colours over range. Shape [n]. */
  values?: NumberArray;
  /** Draw the mesh's edges over its faces. */
  wireframe?: boolean;
  /** The edge colour; absent: the theme's ink. */
  wireframeColor?: string;
  /** Draw through other geometry (chart axes at the origin, a coordinate cross). */
  overlay?: boolean;
  /** The values that take the low and high ends of the colour scale; absent: the field's own min and max. */
  range?: [number, number];
  /** The field's colour map: parula, viridis, jet, hot, gray, cool, spring, summer, autumn, winter, bone, copper, pink (absent: viridis). */
  colormap?: string;
};

/** How the UI draws a block, or a form of it. */
export type BlockView = {
  /** Draw a small plate: a glyph, bare port dots (names on hover), the name and main value in a caption below. */
  compact?: boolean;
  /** The plate's glyph: a curve name (gain, plus, step, clamp, const) or a few characters drawn as text (&, ≥1, ¬). */
  glyph?: string;
  /** The caption's value, an expression of the block's params: {k}, {min}…{max}. */
  value?: string;
  /** Additive icon definition (§3); absent means plain plate. */
  icon?: IconDef;
  /** The id of a param whose value the plate draws itself, in place of a glyph or the icon (which then stands for the block where a value can't be read: a search row). The caption says the value only where the plate had to shorten it. Constant's value. */
  shows?: string;
};

/** A block that became a form of another: a flow, a subsystem or a descriptor saved with it is read as that one. */
export type Replaced = {
  /** The type it had. */
  type: string;
  /** The form it is now; empty where the block is now that block itself. */
  form: string;
  /** Its settings that have another id now, by the old one. */
  params?: Record<string, string>;
};

/** One form of a magic block: the ports it has in that form (signal: computes; step: branches on a Step flow's path). The block's form param picks one; none picked is the first. */
export type Form = {
  name: string;
  inputs: PortDef[];
  outputs: PortDef[];
  /** Settings of this form alone, after the block's own. */
  params?: ParamDef[];
  /** The look of this form: its keys over the block's. */
  view?: BlockView;
};

/** How a run goes. The station's defaults come in hello.run; graph.run may override any of them except mode. */
export type RunSettings = {
  /** clock: every step for duration (and every Step flow); once: a Signal flow evaluated a single time. */
  mode?: "clock" | "once";
  /** Run length, s (0: run indefinitely until cancelled or stopped; a Step flow: its limit). */
  duration?: number;
  /** Clock step, s. */
  dt?: number;
  /** Times real time (1: as the clock goes; 0: as fast as it can, the engine's default: the page then replays the run on a timeline). A flow with an interactive block (a Key, a Switch, a Speaker), a tunable variable, or no end (duration 0) runs at 1× when this is 0, and says so with a run.speed. */
  speed?: number;
  /** How finely a Scope or Graph logs a run on a clock (#126, Simulink's Refine): refine − 1 more points inside each major step, the continuous signals evaluated there (1: at the major steps only, the default). */
  refine?: number;
  /** With more than 0, a Scope or Graph logs a run on a clock at the multiples of this step only, s (#126, Simulink's 'produce specified output only'), the continuous signals evaluated there; refine is then unused. 0: at the major steps. */
  output_step?: number;
  /** The run's solver: what the run integrates blocks and Models with, and what a toolkit's block or a station object whose own solver is auto uses. cvode and ida (implicit, for stiff systems) need an engine built with SUNDIALS. */
  solver?: "rk4" | "rk45" | "rk2" | "euler" | "discrete" | "cvode" | "ida";
  /** The solvers this engine has (solve::names()), the default first. In hello.run only: the UI offers these and hides the rest. */
  solvers?: string[];
  /** Where the flow runs: a target's id (catalog.targets). Absent: on this computer. */
  on?: string;
  /** The board's serial port (/dev/ttyACM0, COM3), with `on`. Absent: the board that is found by itself. */
  port?: string;
  /** On a board, what a step that starts late does: count, it is counted and the run goes on (the default); stop, the board stops. */
  late?: "count" | "stop";
  /** On a board, the program that is written is also kept beside the flow file. */
  keep?: boolean;
  /** With `on`: the board's emulator runs the program in the board's place, on this computer. Nothing is sent, so there is no upload, and it has no real pins (`behind`). */
  emulated?: boolean;
  /** What is behind the pins, where a station's ports say which pins they are (D9, A0) and the flow has a pin block or the station's block: absent, the station, a model of what they are wired to (a board's program then runs with it behind its pins, which stay off); real, a board's own pins. This computer has no real pins: real is refused there. Elsewhere it is taken no notice of. */
  behind?: "real";
  /** The run's solver options (#196); each left out keeps the station's. */
  solver_options?: {
    /** Relative tolerance (rk45, cvode, ida). */
    rtol?: number;
    /** Absolute tolerance (rk45, cvode, ida). */
    atol?: number;
    /** Smallest sub-step, s, before rk45, cvode or ida gives up (0: automatic). */
    min_step?: number;
    /** Largest rk45, cvode or ida step, s (0: automatic, a fiftieth of the run). Continuous blocks (#108) run at the solver's minor steps; with nothing discrete in the flow, the run steps as its adaptive solver does, so its samples are the solver's accepted steps; discrete blocks force a step at each clock step. */
    max_step?: number;
    /** rk45, cvode or ida sub-steps in one clock step before it gives up. */
    max_steps?: number;
    /** Fixed sub-steps per clock step (rk4, rk2, euler). */
    sub_steps?: number;
  };
};

/** A named, typed value (#36), used by reference in block params and station props. Exactly one of value and expr. */
export type Variable = {
  /** Letters, digits and _; not t, pi, e or a function's name. */
  name: string;
  /** matrix: a matrix by its rows ("1 2; 3 4"), either a flow file variable or a live variable from Julix. */
  type: "number" | "boolean" | "enum" | "text" | "file" | "matrix";
  /** Of its type: a number, true / false, text (enum: one of options), or matrix rows ("1 2; 3 4"). A live matrix too large to share has none and says why in note. */
  value?: number | boolean | string;
  /** A number or boolean variable's formula over other variables, instead of a value. */
  expr?: string;
  /** A number's unit (m, N, rad…). */
  unit?: string;
  min?: number;
  max?: number;
  /** How much one nudge in the UI changes it. */
  step?: number;
  /** A whole number. */
  whole?: boolean;
  /** An enum's choices. */
  options?: string[];
  /** One line: what it's for. */
  note?: string;
  /** Where it's listed (Cart-pole, Controller…). */
  group?: string;
  /** A number or boolean (not a formula) that can change during a run: the blocks bound to it take the new value live if they can. */
  tunable?: boolean;
  /** Shown instead of the name: a subsystem file's parameter in its mask and an instance's inspector. */
  label?: string;
};

/** The variables of a station (its defaults) or the user's. */
export type Variables = Variable[];

/** Where a block's ports sit on the Flow canvas: the port ids on each side, in order. A port not listed keeps its place (inputs on the left, outputs on the right, after the listed ones). Stations ignore it. */
export type PortSides = {
  left?: string[];
  right?: string[];
  top?: string[];
  bottom?: string[];
};

/** A station flow file (#82), format 1 (plans/2026-11-26_12-55_psf_pst_rework.md): a child of one station (.pst), holding only what differs from it, as one JSON file (name.psf). It is not a protocol message; the UI writes and reads it. A block whose type the opening station lacks stays as a lost block, params and wires kept. */
export type StationFlow = {
  /** The flow file format version. Opening refuses a newer one and says so; format 0 (StationFlow0) still opens. */
  paperboat: 1;
  station: StationRef;
  overrides?: Overrides;
  /** The flow's own variables (not the station's: those it changed are in overrides). */
  variables?: Variables;
  /** The Flow canvas, groups included; every node has its place (pos). */
  flow: Graph;
  /** The user's Board arrangement, if they made one. */
  board?: BoardLayout;
  /** Only the run settings the user changed from the station's defaults. */
  run?: RunSettings;
  /** Optional UI preferences and restrictions saved with the flow file (#104). */
  ui?: {
    /** Lock down parts of the UI behind an optional passcode (#104). */
    lock?: {
      /** When true, lock the Board's Arrange button and command. */
      arrange?: boolean;
      /** Allowed page ids ('station', 'flow', 'board'). */
      pages?: string[];
      /** Allowed view mode ids ('navigator', 'commander', 'lookout'). */
      modes?: string[];
      /** Salted hash of the unlock passcode. */
      passcode?: {
        algo: string;
        salt: string;
        hash: string;
      };
    };
  };
};

/** The station a flow file is a child of: its station.toml's name and version, the .pst's sha256 (none for a station folder), and its path relative to the flow file (none for an installed station). Opening finds it by path, then by name in the workspace, installed, running. */
export type StationRef = {
  name: string;
  version?: string;
  sha256?: string;
  /** Relative to the .psf, with /, inside the same workspace. */
  path?: string;
};

/** What a flow changed of its station's starter (variables.load, station.load), keyed by name and id. A value equal to the station's is left out, and so is an empty part. Applied as the station's scene built with the overridden variables, then removed, changed, added: one variables.set and one station.set. */
export type Overrides = {
  /** Station variables by name: the new value, or an object of the fields that changed (a formula: {expr}). */
  variables?: Record<string, number | boolean | string | Record<string, unknown>>;
  /** The station's objects the flow changed, by id: their changed props and links, and pos. */
  objects?: Record<string, ObjectOverride>;
  /** Whole objects the user added. */
  added?: StationObject[];
  /** The ids of the station's objects the user deleted. */
  removed?: string[];
};

export type ObjectOverride = {
  props?: Record<string, ParamValue>;
  /** A slot to the object filling it; null: emptied. */
  links?: Record<string, string | null>;
  pos?: [number, number];
};

/** A station flow file in format 0 (#82), read and written as format 1 on the next Save: everything a user made, as one JSON file (name.psf). It is not a protocol message; the UI writes and reads it. flow, station, variables and board are the shapes the protocol already uses. A block whose type the opening station lacks stays as a lost block, params and wires kept. */
export type StationFlow0 = {
  /** The flow file format version. Opening refuses a newer one and says so. */
  paperboat: 0;
  /** The engine the flow file was made on (hello.engine). Opening it on another station warns first. */
  station: string;
  /** The Flow canvas, groups included; every node has its place (pos). */
  flow: Graph;
  station_objects?: Station;
  /** The user's variables: the list the Variables sheet shows. */
  variables?: Variables;
  /** The user's Board arrangement, if they made one. */
  board?: BoardLayout;
  /** Only the run settings the user changed from the station's defaults. */
  run?: RunSettings;
  /** Optional UI preferences and restrictions saved with the flow file (#104). */
  ui?: {
    /** Lock down parts of the UI behind an optional passcode (#104). */
    lock?: {
      /** When true, lock the Board's Arrange button and command. */
      arrange?: boolean;
      /** Allowed page ids ('station', 'flow', 'board'). */
      pages?: string[];
      /** Allowed view mode ids ('navigator', 'commander', 'lookout'). */
      modes?: string[];
      /** Salted hash of the unlock passcode. */
      passcode?: {
        algo: string;
        salt: string;
        hash: string;
      };
    };
  };
};

/** Binary frames (#18): an array's element type, little-endian. f32, f64: IEEE floats; i32, u32: 32-bit integers; u8: bytes. */
export type DType = "f32" | "f64" | "i32" | "u32" | "u8";

/** Binary frames (#18): where a message has a typed array, a client that asked for binary frames gets this in its place. The frame whose descriptor has this id came over the same WebSocket right before the message. */
export type BinaryRef = {
  /** The binary frame's id (its descriptor's id), unique on this connection. */
  binary: string;
};

/** Binary frames (#18): a typed array. JSON numbers, flat and row-major, for a client without binary frames; a BinaryRef for one with them. */
export type NumberArray = number[] | BinaryRef;

/** Binary frames (#18): the JSON descriptor inside a binary frame (protocol/README.md, Binary frames): which array it is and how to read its payload. */
export type BinaryFrameDescriptor = {
  /** What the BinaryRef in the next text message names. */
  id: string;
  dtype: DType;
  /** The array's dimensions, row-major; the payload holds their product of elements. */
  shape: number[];
  /** Where the reference sits in that message, as a JSON pointer (/entities/0/vertices); for logs and tools. */
  path?: string;
  /** How the payload is packed; absent means none, the only one in layout 1. A decoder refuses one it doesn't know. */
  compression?: "none";
};

/** An analysis a toolkit offers (pb#370): something it computes about a part of the graph on request, outside any run. */
export type AnalysisDef = {
  /** "<package>/<analysis>", e.g. "control/linear". */
  name: string;
  label: string;
  description?: string;
  /** The package (toolkit) that provides it. */
  group?: string;
};

/** A PID's loop with some gains, and how it answers from rest: its set point jumps, later a load comes. A number it doesn't have is null: a gain margin where the phase never gets to −180°, a time it doesn't take within the picture, every one of a loop that isn't stable. */
export type TunedLoop = {
  gains: {
    kp: number;
    ki: number;
    kd: number;
  };
  stable: boolean;
  /** rad/s */
  crossover: number | null;
  /** dB */
  gain_margin: number | null;
  /** degrees */
  phase_margin: number | null;
  /** From the jump to 90 % of it, s */
  rise_time: number | null;
  /** % of the jump */
  overshoot: number | null;
  /** From the jump until it stays within 2 % of it, s */
  settling_time: number | null;
  /** How far the load takes it off, in units of what is measured */
  drop: number | null;
  /** What it measures, at the answer's times `t`. It ends early where the loop runs away. */
  y: number[];
  /** What the PID gives, within its limits. */
  u: number[];
};

/** Which PID's plant to measure, and how gently. */
export type Measure = {
  /** The caller's id, echoed in the answers. */
  id: string;
  /** The PID's node id. */
  pid: string;
  /** Times the push the station chooses: a tenth of the PID's limits, or what its output and its gains suggest. Absent: 1. */
  strength?: number;
  /** How far the measured value may go to each side of where it stands, in its own units. Absent: a quarter of it, or of its set point. */
  band?: number;
};

/** num/den in descending powers of s, den's first 1, and a dead time in s: from the PID's output to what its error falls by. */
export type LoopPlant = {
  num: number[];
  den: number[];
  delay: number;
  /** A measured plant's: how fast the swing was that it was measured with, rad/s. */
  speed?: number;
  /** Where what is measured stood then, in its own units: the answers start there. Absent: 0. */
  around?: number;
  /** What the PID gave there: its limits are as far away as they were from it. Absent: 0. */
  held?: number;
};

/** Draw this primitive only while the block's latest value is on (a number above 0.5, or true), or only while it is not (off, and before any value). Absent: always. */
export type When = "on" | "off";

/** The subsystem file (.pss) a group is linked to: its path relative to the file that refers to it (with /, inside the same hub or folder), its name to find it by when moved, its version, and its sha256 when last linked or saved (a different one: the file changed). */
export type SubsystemSource = {
  path: string;
  name?: string;
  version?: string;
  sha256?: string;
};

/** A toolkit a subsystem file's blocks come from, with the versions it works with (^0.3.1: 0.3.1 or newer, below 1.0.0). */
export type ToolkitNeed = {
  name: string;
  version?: string;
};

/** A subsystem or story file (name.pss, #235): one group's inside, its exposed parameters and the toolkits its blocks need, as one JSON file. It is self-contained: a param inside refers only to the file's own params, or is a value. Not a protocol message; the UI writes and reads it. */
export type SubsystemFile = {
  /** The file format version. Opening refuses a newer one. */
  paperboat: 1;
  /** A subsystem, or a story: one step of a Step flow (ports in -> next). */
  kind: "subsystem" | "story";
  name: string;
  version?: string;
  /** One line: what it does. */
  note?: string;
  /** Its block's name on the canvas. */
  label?: string;
  /** The optional toolkits its blocks come from (built-in packages left out). */
  toolkits?: ToolkitNeed[];
  /** Its exposed parameters, in the inspector's order: value is the default; label, unit, min, max, options and group shape the field. */
  params?: Variables;
  /** The inside: its blocks (In and Out are its ports), wires and nested groups. */
  flow: Graph;
  ports?: PortSides;
  /** Ports a subsystem or story shows as a block even where no wire crosses its edge yet, in order. Stations ignore it. */
  expose?: ({
    side: "in" | "out";
    /** [node, port] inside the group: an input for side in, an output for side out. */
    to: [string, string];
  })[];
  /** Story outputs that read as unwired after its path leaves. */
  release?: [string, string][];
  /** A story: how long it runs when a path arrives (0: once). */
  seconds?: number;
  /** A story: its blocks start afresh each time a path arrives. */
  reset?: boolean;
};

/** Every message a station sends. */
export type ServerMsg =
  | {
    type: "hello";
    protocol: "paperboat/0";
    engine: string;
    /** The Paperboat build that serves this station (PAPERBOAT_VERSION). Absent: an older station. */
    version?: string;
    station?: StationView;
    run?: RunSettings;
    /** Available optional toolkits and their installed status on this machine. */
    toolkits?: ToolkitStatus[];
    /** Who this station is: an id new each time its process starts, the same after a station.restart (simplicial#395). A page keeps the first it hears; another id on its address is another station (another session's, another Paperboat home's), and the page stops and says so. Its HTTP answers carry it too (X-Paperboat-Server), and it refuses a request naming another. Absent: an older station, never taken for another. */
    server?: string;
    /** Why this C++ station runs natively rather than from its module in Paperboat's station host, for the run notch to show: an optional toolkit Paperboat's build image doesn't carry yet (named), or its station.toml's native. Absent when it runs from its module, or isn't C++. */
    native?: string;
    /** The binary frame layout this station sends to this connection (1), present only when the client asked with ?binary=1 in its WebSocket URL: typed arrays come as binary frames and BinaryRef references. Absent: every array is JSON numbers. */
    binary?: number;
    /** The flow types this station offers (#9): what a sheet may be. Absent (an older station): a Signal flow, and a Step flow if a block has step ports. */
    flows?: FlowType[];
    /** The station's WebAssembly plugins read the folder the page has open: the page sends `workspace` on connect and when it changes (the scratchpad, simplicial#412). */
    workspace?: boolean;
    /** Who this connection is among those who watch runs, as a run's by.person says it. Present: the station takes flow.watch. */
    person?: string;
    /** The station answers file.get. */
    files?: boolean;
  }
  | {
    type: "catalog";
    blocks: BlockDef[];
    objects?: ObjectDef[];
    connectors?: Connectors;
    board?: BoardLayout;
    /** What the imported toolkits can analyse outside the flows (pb#370): offered on a subsystem or a selection. */
    analyses?: AnalysisDef[];
    /** The boards a flow can be built for, from the packages this computer has: run.on takes one's id. */
    targets?: TargetDef[];
  }
  | {
    type: "scene";
    entities: Entity[];
    view?: View;
    /** The run it is of, on a run that others may watch (flow.watch). */
    run?: string;
  }
  | {
    type: "scene.patch";
    /** The run clock, s, of the state it brings (during a run). A replay puts the Station back at it. */
    t?: number;
    entities: EntityPatch[];
    /** The run it is of, on a run that others may watch (flow.watch). */
    run?: string;
  }
  | {
    type: "graph.load";
    graph: Graph;
  }
  | {
    type: "station.load";
    station: Station;
  }
  | {
    type: "variables.load";
    variables: Variables;
  }
  | {
    /** Live variables from another client (Julix), shared across the station's sessions: the last list it sent, empty once it disconnects. */
    type: "variables.remote";
    /** Who sent them ("julix"). */
    source: string;
    variables: Variables;
  }
  | {
    type: "psf.load";
    name?: string;
    psf: StationFlow | StationFlow0;
  }
  | {
    type: "variables.values";
    /** Each variable's resolved value, by name. */
    values: Record<string, number | boolean | string>;
    error?: string;
    at?: string;
    /** The run it is of, on a run that others may watch (flow.watch). */
    run?: string;
  }
  | {
    type: "variables.patch";
    /** The variables that changed, by name, with their new values. */
    values: Record<string, number | boolean | string>;
    /** The run it is of, on a run that others may watch (flow.watch). */
    run?: string;
  }
  | {
    type: "run.queued";
    run: string;
    /** The flow it is a run of, when others may watch it: as flow.watch named it. */
    flow?: string;
    /** Who started it. */
    by?: Person;
    /** Whose run is right before it in the queue (a shared hub). */
    after?: Person;
  }
  | {
    type: "run.started";
    run: string;
    /** How long it goes, in seconds of its clock; 0: until cancelled. Absent: a run-once, with no clock. */
    duration?: number;
    /** The flow it is a run of, when others may watch it: as flow.watch named it. */
    flow?: string;
    /** Who started it. */
    by?: Person;
    /** What the formulas typed into the settings of the Board's blocks came to: a page can't work a formula out. Absent with none. */
    formulas?: Formulas;
  }
  | {
    type: "run.starter";
    run: string;
    /** Present: the starter is gone, and the run stops in this many seconds unless their person shows the flow again. Absent: they are back. */
    stops_in?: number;
  }
  | {
    type: "run.progress";
    run: string;
    fraction: number;
  }
  | {
    type: "run.finished";
    run: string;
    status: RunStatus;
    /** How the run's solver took part. none: nothing followed it (no station object is a Model, no block's solver is auto, nothing in the flow is continuous: a Sine, an Integrator), so the solver settings changed nothing; only the clock step did. clock: it integrated, but its steps stopped at every clock step (a fixed-step solver, or discrete blocks), so a max step above the clock step changed nothing. solver: the run's steps were the adaptive solver's own. Absent: a run that failed before it started. */
    integrated?: "none" | "clock" | "solver";
    /** Why a failed run failed, when its host knows better than any block (paperboat#301): Paperboat's station host says so when a station's module ran out of its memory or stopped. The run notch shows it. Absent: the run's logs say why. */
    error?: string;
    /** Where the run's results are kept, every sample (simplicial#465), for Save results… (simplicial#466). Absent: they weren't kept. */
    results?: {
      /** Whose kept runs they are among, as Paperboat's results service names them: simplicial, and in a shared hub simplicial-<the share's name>. */
      spool: string;
      /** Their name there: with spool, the source of the service's subset (Save results…), and what flow.watch says is shown. */
      run: string;
      /** The run is covered by the bit-identity guarantee (a station's module, nothing live fed it). */
      guaranteed: boolean;
      /** Its tables: one per time base. */
      tables: number;
      /** Its signals: one per monitor input. */
      signals: number;
    };
    /** Whether a block of it looked at the keys held down (a Key, a Switch). false: a key pressed meanwhile had no part in its results. Absent: a run that doesn't say. */
    keys?: boolean;
    /** Who stopped a run others may watch, when somebody did. */
    stopped_by?: Person;
    /** The run had ended before this connection came to its flow (a reload, a flow opened): it is shown as the flow's last run, and is no news. */
    past?: boolean;
  }
  | {
    type: "run.sample_times";
    run: string;
    /** By node id. */
    nodes: Record<string, {
      kind: "continuous" | "discrete" | "constant";
      /** discrete: its sample period, s */
      period?: number;
      /** discrete: its first hit, s (a block's own sample_offset; absent: 0) */
      offset?: number;
    }>;
  }
  | {
    type: "run.seeds";
    run: string;
    seeds: {
      /** The block's id. */
      node: string;
      /** Its seed as used. */
      seed: number;
    }[];
  }
  | {
    type: "run.recorded";
    run: string;
    /** The block's id. */
    node: string;
    /** The signal's name in the run's results. */
    name: string;
    interpolation: "linear" | "hold";
    unit?: string;
    /** [n] for a vector, [rows, columns] for a matrix; absent for a number. */
    shape?: number[];
    /** A vector's component names. */
    labels?: string[];
    /** Written too, as a results file of its own. */
    file?: string;
  }
  | {
    type: "series.state";
    run: string;
    /** The block's id. */
    node: string;
    name: string;
    /** Samples kept so far (at most the block's limit). */
    kept: number;
    t: number;
    /** The last one's value: a number, or a vector's or matrix's elements row-major. A NaN is null. */
    v?: number | null | (number | null)[];
  }
  | {
    type: "run.speed";
    /** Times real time (1: as the clock goes; 0: as fast as it can), as RunSettings.speed. */
    speed: number;
    /** Station to UI: the run that took it. UI to station: the run to change, when this connection did not start it: its starter's alone. */
    run?: string;
  }
  | {
    type: "signal";
    node: string;
    t: number;
    /** The latest scalar or text sample, or a whole numeric vector: on a Display, and on a Graph in a clock run (one trace per component). */
    v: number | string | number[];
    /** Labels and units for a vector sample, in vector order. With a number, one entry: the monitor computed it, so its unit is this one's, or none, and not its source's. */
    components?: VectorComponent[];
    /** The monitor's input this sample came in by, for one with several (a scope's a, b…). Absent: its one input. */
    port?: string;
    /** The run it is of, on a run that others may watch (flow.watch). */
    run?: string;
  }
  | {
    type: "signals";
    list: Extract<ServerMsg, { type: "signal" }>[];
    /** The run it is of, on a run that others may watch (flow.watch). */
    run?: string;
  }
  | {
    type: "node.state";
    node: string;
    state: NodeState;
    /** The run it is of, on a run that others may watch (flow.watch). */
    run?: string;
  }
  | {
    type: "metric";
    node: string;
    /** The series' name, one of the block's own. */
    series: string;
    /** The block's x (an iteration), or the series' next index (0, 1, 2…) when it gave none. */
    x: number;
    y: number;
    /** y's unit. */
    unit?: string;
    /** The run it is of, on a run that others may watch (flow.watch). */
    run?: string;
  }
  | {
    type: "monitor.state";
    node: string;
    state: MonitorState;
    /** When it changed: the run clock (as a signal's t), for a marker on the scope. */
    t: number;
    /** The value that changed it (tripped it). */
    v?: number;
    /** The input it is about, for a monitor of several. Absent: in. */
    port?: string;
    /** The run it is of, on a run that others may watch (flow.watch). */
    run?: string;
  }
  | {
    type: "log";
    level: "info" | "warn" | "error";
    text: string;
    node?: string;
    /** The message's id in Simplicial's catalogue (web/src/messages.ts), when the engine said one of its own: the page's toast of it links its page in the docs. */
    msg?: string;
    /** The run it is of, on a run that others may watch (flow.watch). */
    run?: string;
  }
  | {
    type: "toolkits.status";
    toolkits: ToolkitStatus[];
    /** What a package change made anywhere did to the toolkits (paperboat#258: paperboatd's packages.changed, whoever ran it): sent with the statuses after it, so the page can offer a station restart or say that the station starts again by itself. Absent: an install or removal this station ran and doesn't start again for. */
    changed?: {
      /** The toolkits, and the packages' subsystems, installed or updated, each at its new version. */
      added: ToolkitChange[];
      /** The toolkits, and the packages' subsystems, removed. */
      removed: ToolkitChange[];
      /** The Paperboat package that brought the change: name, version (empty when removed), was (empty when newly installed). */
      package: {
        name: string;
        version: string;
        was: string;
      } | null;
      /** Where the change was made: launcher, terminal, an app's name. */
      from: string;
      /** The station takes a toolkit this installed or updated and starts again by itself: at once, or when no run of it goes. Absent: it doesn't. */
      restart?: "now" | "after-runs";
    };
  }
  | {
    type: "analysis.result";
    id: string;
    analysis: string;
    /** The analysis's own shape, read by its toolkit's panel. */
    result?: unknown;
    error?: string;
  }
  | {
    type: "tune.result";
    id: string;
    pid: string;
    plant?: LoopPlant;
    /** [node, port]: the output that is compared with the set point. */
    measured?: [string, string];
    kind?: "PI" | "PID" | "PD";
    /** How far the set point jumps, at 0 s: as it does in the flow when a Step or a Constant gives it, else a jump the PID's limits have room for. */
    step?: number;
    /** What comes on top of the PID's output from `load_at` on, against it. */
    load?: number;
    /** s */
    load_at?: number;
    /** The times of the loops' answers, s. */
    t?: number[];
    /** With the gains the PID has. Absent when a wire gives them and it isn't one number. */
    now?: TunedLoop;
    new?: TunedLoop;
    /** Where no plant is given: whether a run can measure it (tune.measure). */
    measurable?: boolean;
    /** Why there are no new gains, for the person who asked. */
    error?: string;
    /** The block that is the reason. */
    block?: string;
  }
  | {
    type: "tune.measuring";
    id: string;
    pid: string;
    /** [node, port]: the output that is compared with the set point. */
    measured: [string, string];
    /** Where the measured value stood, in its own units; so are band and swing. */
    around: number;
    /** The PID's output there. */
    held: number;
    /** How far the PID's output goes to each side of that. */
    push: number;
    /** How far the measured value may go to each side: the swing ends there. */
    band: number;
    /** How far it went to each side, in the last whole period. */
    swing?: number;
    /** How long that was, s. */
    period?: number;
    /** Periods that are over, */
    done: number;
    /** of so many. */
    of: number;
    /** The run's times, s, with at each */
    t: number[];
    /** what is measured */
    y: number[];
    /** and what the PID gave. */
    u: number[];
  }
  | {
    type: "tune.measured";
    id: string;
    pid: string;
    /** [node, port]: the output that is compared with the set point. */
    measured?: [string, string];
    plant?: LoopPlant;
    /** How much of the measured value's movement the plant gives back, %. */
    fit?: number;
    /** Where the measured value stood, in its own units; so are band and swing. */
    around?: number;
    /** The PID's output there. */
    held?: number;
    /** How far the PID's output goes to each side of that. */
    push?: number;
    /** How far the measured value may go to each side: the swing ends there. */
    band?: number;
    /** How far it went to each side, in the last whole period. */
    swing?: number;
    /** How long that was, s. */
    period?: number;
    /** Why there is no plant, for the person who asked. */
    error?: string;
    /** The block that is the reason. */
    block?: string;
  }
  | {
    type: "engine.event";
    /** paperboatd's event: `event` is its name (`engine.starting`, `engine.started`, `engine.start_failed`, `engine.machine_missing`, `engine.machine_made`, `runtime.pulling`, `runtime.pull_failed`, `runtime.emulated`, `packages.native_only`, `runtime.started` with a `why_native`; `list.changed`: what a search can find has changed, so the page asks for the list again), the other fields are its own (docs/control.md of Paperboat). */
    event: {
      event: string;
      /** `machine.progress`: a line the machine's making printed. */
      line?: string;
      /** `machine.done`: whether the machine was made. */
      ok?: boolean;
      /** `machine.done` with `ok` false: why, as the command said it; `engine.start_failed`: why it didn't start. */
      error?: string;
    };
  }
  | {
    type: "file";
    /** As file.get said it. */
    name: string;
    /** Where the piece begins in the file. */
    at?: number;
    /** The whole file's bytes. Another one than the piece before said: the file was written meanwhile. */
    size?: number;
    /** Why the page can't have the file, as a sentence about it ("it isn't in the station's folder"). */
    error?: string;
  }
  | {
    type: "target.state";
    /** The target's id. */
    on: string;
    /** ready: nothing under way. writing, building, sending: the program is on its way. running: the board runs it and the station follows, with run.started, signal and run.finished as for any run. */
    state: "ready" | "writing" | "building" | "sending" | "running";
    /** A board is plugged in: the port setting's, or one found by itself. */
    plugged: boolean;
    /** That board's port. */
    port?: string;
    /** This computer's serial ports, for the Port setting. */
    ports?: {
      port: string;
      /** The board's name, or its chip's. */
      name: string;
      /** Found by itself: port can be left out. */
      board: boolean;
    }[];
    /** When the station last left a program running alone on this board, Unix time, s. Absent: it has not, or has ended it since. */
    uploaded?: number;
    /** What the last program built takes, bytes (of TargetDef.flash and ram). */
    size?: {
      flash: number;
      ram: number;
    };
    /** While sending: how much of the send is done, as the sender's own output says. Absent where the target's file doesn't say how to read it. */
    sent?: number;
    /** The longest step the board took since the target.state before, µs. */
    step_us?: number;
    /** The steps of this run that started late. */
    late?: number;
    /** The settings target.set changes while this program runs. Any other change takes another target.run or target.upload. */
    live?: {
      node: string;
      setting: string;
    }[];
    /** Why what was asked wasn't done, or what was under way ended. Absent: nothing to say. */
    refused?: {
      /** block: a block can't run on a board; flow: the flow or its run settings can't: a loop, a vector, a rate, the solver, the step, too many signals or numbers; package: the target's package isn't here; tools: a tool of the package is missing; unplugged: no board is plugged in; busy: another program holds the port; rights: this account may not use the port; size: the program doesn't fit on the board; build: the build failed; the tool's lines are log messages; send: sending it failed; the tool's lines are log messages; stopped: the board stopped by itself: a step started late, with late "stop", or it started again in the middle of a run; lost: the line to the board went (the cable out); host: a shared hub's board is its host's alone. */
      why: "block" | "flow" | "package" | "tools" | "unplugged" | "busy" | "rights" | "size" | "build" | "send" | "stopped" | "lost" | "host";
      /** One sentence for the person. */
      text: string;
      /** The block it is about, when it is one block's. */
      node?: string;
      /** The command for the station's computer that clears the way, as it is typed, when one is needed. Absent: none. */
      command?: string;
    };
  };

/** Every message the UI sends. */
export type ClientMsg =
  | {
    type: "graph.run";
    /** Absolute flow path for block file parameters. Empty for an unsaved graph. Omit for the station's launch flow. */
    flow_file?: string;
    graph: Graph;
    station?: Station;
    settings?: RunSettings;
    /** The variables the graph's and station's references use; absent: the last ones set. */
    variables?: Variables;
    /** Measure a PID's plant with this run: as tune.measure, from where the run would have ended (its duration; at once without one). The run goes on until that is over, and ends. */
    measure?: Measure;
  }
  | {
    type: "station.set";
    station: Station;
  }
  | {
    type: "variables.set";
    variables: Variables;
    /** A live client's variables ("julix"; "mx" before it): the server shares them with every session (variables.remote) and they never become this session's flow file. A run and the station's show take them under the names the flow's own don't use. */
    source?: string;
  }
  | {
    type: "run.cancel";
    /** The run to stop: one this connection started, or one of the flow it shows. Absent: its own. */
    run?: string;
  }
  | {
    type: "run.speed";
    /** Times real time (1: as the clock goes; 0: as fast as it can), as RunSettings.speed. */
    speed: number;
    /** Station to UI: the run that took it. UI to station: the run to change, when this connection did not start it: its starter's alone. */
    run?: string;
  }
  | {
    type: "input";
    /** A KeyboardEvent.code, or what a block of the run's Board is called by: a Switch's id, a Choice's button ("<id>:<place>"), a Slider's or a Knob's id. */
    key: string;
    /** A key or a button went down (true) or up. */
    down?: boolean;
    /** In place of `down`: what the Slider or Knob called `key` is set to. The run takes it at its next step and holds it to the block's From, To and Step. */
    value?: number;
    /** The run it is for, when this connection shows it and did not start it: its starter's alone. */
    run?: string;
  }
  | {
    type: "flow.watch";
    /** As graph.run's flow_file says it; empty for a flow that isn't saved. */
    flow: string;
    /** The same flow by another name (Save, Save as): this connection's run goes with it. */
    renamed?: boolean;
    /** The run that the page shows of this flow, by its results' name (run.finished's results.run): they are kept as long as it says so. */
    results?: string;
  }
  | {
    type: "file.get";
    /** The file, from the station's folder, with /. */
    name: string;
    /** The first byte asked for: where the piece before ended. Absent: 0. */
    at?: number;
  }
  | {
    type: "station.restart";
  }
  | {
    type: "toolkit.install";
    name: string;
    /** Release tag (e.g. 0.1.0) or 'dev' for main branch. Absent: latest release or dev. */
    version?: string;
  }
  | {
    type: "toolkits.list";
  }
  | {
    type: "toolkit.versions";
    name: string;
  }
  | {
    type: "toolkit.uninstall";
    name: string;
  }
  | {
    type: "analysis.request";
    /** Absolute flow path for block file parameters. Empty for an unsaved graph. Omit for the station's launch flow. */
    flow_file?: string;
    /** The caller's id, echoed in the result: a newer request makes an older answer stale. */
    id: string;
    /** An AnalysisDef's name, e.g. "control/linear". */
    analysis: string;
    graph: Graph;
    /** Its inputs fed from outside it (u), as [node, port]. */
    inputs: [string, string][];
    /** Its outputs read outside it (y), as [node, port]. */
    outputs: [string, string][];
    /** The analysis's own settings, from its panel. */
    options?: Record<string, unknown>;
    /** The variables its params use; absent: the last ones set. */
    variables?: Variables;
  }
  | {
    type: "tune.request";
    /** As analysis.request's. */
    flow_file?: string;
    /** The caller's id, echoed in the result: a newer request makes an older answer stale. */
    id: string;
    /** The PID's node id. */
    pid: string;
    /** The whole flow: the loop is found in it. */
    graph: Graph;
    /** Which gains to find. Absent: those the PID has. */
    kind?: "PI" | "PID" | "PD";
    /** How fast: where the loop crosses 1, rad/s. Absent: found from the plant. */
    crossover?: number;
    /** How calm, degrees. Absent: 60. One that the PID can't reach at this crossover gives the nearest it can. */
    phase_margin?: number;
    /** The plant as it was measured (tune.measured). Absent: as the wires have it. */
    plant?: LoopPlant;
    /** The variables its params use; absent: the last ones set. */
    variables?: Variables;
  }
  | {
    type: "tune.measure";
    /** The caller's id, echoed in the answers. */
    id: string;
    /** The PID's node id. */
    pid: string;
    /** Times the push the station chooses: a tenth of the PID's limits, or what its output and its gains suggest. Absent: 1. */
    strength?: number;
    /** How far the measured value may go to each side of where it stands, in its own units. Absent: a quarter of it, or of its set point. */
    band?: number;
  }
  | {
    type: "tune.stop";
  }
  | {
    type: "workspace";
    /** The folder's absolute path on this computer; null while no folder is open: they read nothing. */
    folder: string | null;
  }
  | {
    type: "engine.machine";
  }
  | {
    type: "target.watch";
    /** The target's id. Empty: the page shows no board. */
    on: string;
    /** As RunSettings.port. */
    port?: string;
  }
  | {
    type: "target.run";
    /** As graph.run.flow_file. */
    flow_file?: string;
    graph: Graph;
    station?: Station;
    settings?: RunSettings;
    /** As graph.run.variables. */
    variables?: Variables;
  }
  | {
    type: "target.upload";
    /** As graph.run.flow_file. */
    flow_file?: string;
    graph: Graph;
    station?: Station;
    settings?: RunSettings;
    /** As graph.run.variables. */
    variables?: Variables;
    /** What the person confirmed each control of the Board is to keep: {block id: number}. A Switch's is 0 or 1, a Choice's the place of its option. One left out keeps where the flow starts it. */
    controls?: Record<string, number>;
  }
  | {
    type: "target.end";
    /** The target's id. */
    on: string;
    /** As RunSettings.port. */
    port?: string;
  }
  | {
    type: "target.set";
    /** The block's id. */
    node: string;
    /** The setting's id. */
    setting: string;
    value: number;
  };
