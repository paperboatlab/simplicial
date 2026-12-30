// A stand-in board (protocol/README.md "Boards"): the engine doesn't act on the target messages yet, so this sits
// between the page and a real station and says what a station with a board would. It adds the board to the catalog,
// keeps what the page asks about it from the station, and answers as the test has it stand.
import type { Page, WebSocketRoute } from "playwright-core";
import type { BlockDef, ClientMsg, ObjectDef, ServerMsg, TargetDef } from "../src/protocol.ts";
import type { TargetState } from "../src/target.ts";

/** The made-up Rover Mk2 (engine/tests/boards/rover), with only the pins that these tests need. */
export const ROVER: TargetDef = {
  id: "rover/mk2",
  name: "Rover Mk2",
  short: "Mk2",
  usb: ["1209:0001"],
  flash: 262144,
  ram: 32768,
  mhz: 48,
  signals: 16,
  step: { min: 0.001, max: 60, unit: 0.001, run_max: 0.5 },
  pins: {
    analog: ["IN1", "IN2"],
    digital: ["D2", "D3"],
    pwm: ["D3"],
    interrupt: ["D7", "D8"],
    taken: [],
  },
};

/** A board that is plugged in, beside an adapter that says nothing of itself. */
export const PLUGGED: Omit<TargetState, "type" | "on"> = {
  state: "ready",
  plugged: true,
  port: "/dev/ttyACM0",
  ports: [
    { port: "/dev/ttyACM0", name: "Rover Mk2", board: true },
    { port: "/dev/ttyUSB0", name: "USB serial", board: false },
  ],
};

type Asked = Extract<ClientMsg, { type: `target.${string}` | "run.cancel" }>;

/** Puts the boards `targets` between `page` and the station on `station`, and the blocks `more` and the station objects
 *  `objects` into its catalog. Call before the page is opened. */
export async function standInBoard(
  page: Page,
  station: number,
  targets: TargetDef[] = [ROVER],
  more: BlockDef[] = [],
  objects: ObjectDef[] = [],
) {
  /** What the page asked about a board, in order, and each Stop. */
  const asked: Asked[] = [];
  /** Each flow the page had this computer run. */
  const here: Extract<ClientMsg, { type: "graph.run" }>[] = [];
  let at: WebSocketRoute | undefined;
  let watched = "";
  let stands = PLUGGED;
  const say = () => {
    if (watched) at?.send(JSON.stringify({ type: "target.state", on: watched, ...stands } satisfies ServerMsg));
  };
  await page.routeWebSocket(new RegExp(`localhost:${station}`), (socket) => {
    at = socket;
    const server = socket.connectToServer();
    socket.onMessage((m) => {
      const message = typeof m === "string" ? (JSON.parse(m) as ClientMsg) : null;
      // a Stop goes on to the station too, which has nothing under way
      if (message?.type === "run.cancel") asked.push(message);
      if (message?.type === "graph.run") here.push(message);
      if (!message?.type.startsWith("target.")) return server.send(m);
      asked.push(message as Asked);
      if (message.type === "target.watch") {
        watched = message.on;
        say();
      }
    });
    server.onMessage((m) => {
      if (typeof m !== "string" || (!targets.length && !more.length)) return socket.send(m);
      const message = JSON.parse(m) as ServerMsg;
      socket.send(
        message.type === "catalog"
          ? JSON.stringify({
              ...message,
              targets,
              blocks: [...message.blocks, ...more],
              objects: [...(message.objects ?? []), ...objects],
            })
          : m,
      );
    });
  });
  return {
    asked,
    here,
    /** Says anything else a station would, such as a run of the board's. */
    send: (message: ServerMsg) => at?.send(JSON.stringify(message)),
    /** Says how the board stands from now on, as a station does by itself when something changes. */
    now(change: Partial<typeof PLUGGED>) {
      stands = { ...stands, ...change };
      say();
    },
  };
}
