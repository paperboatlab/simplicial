// The questions the page asks before a flow opens on a station that isn't this window's (projectSession.ts's Notice,
// shown by ProjectNotice.tsx): E1 Can't find, E5 Open it on its station, #263 a started station with another name,
// Find the station…'s other station, and a .pst picked while the window works on another. Each answer is the page's
// (App.tsx), handed in. Pure, so it is tested.
import type { Notice } from "./projectSession.ts";
import type { StationRef } from "./protocol.ts";
import { say } from "./messages.ts";
import { named, startedNote } from "./stationLink.ts";

/** E1: no station found anywhere it looked (`looked`). `find`: Find the station… (only in a hub). */
export const cantFindNotice = (
  made: StationRef,
  file: string,
  looked: [string, string][] | undefined,
  act: { find?: () => void; without: () => void },
): Notice => ({
  title: `Can't find ${named(made)}`,
  text: [
    `${file} is a flow on ${made.name}${made.path ? `, and points to ${made.path}, which isn't there` : ""}. No station called ${made.name} is anywhere else Simplicial looked:`,
  ],
  looked,
  actions: [
    ...(act.find ? [{ label: "Find the station…", primary: true, run: act.find }] : []),
    { label: "Open without a station", run: act.without },
    { label: "Cancel" },
  ],
});

/** In E1's place in a shared hub, for a flow whose station is unpackaged (stationLink.unpackagedStation): the host's
 *  alone, whether it runs for them or not. `command`: what the host runs to share it (stationLink.packCommand). */
export const hostStationNotice = (made: StationRef, command: string | undefined, without: () => void): Notice => {
  const only = say("simplicial.msg.host-only", { what: "use it" }).title;
  return {
    title: `${made.name} is an unpackaged station`,
    text: [command ? `${only} To share it, the host runs:` : only],
    ...(command ? { command } : {}),
    actions: [{ label: "Open without a station", run: without }, { label: "Cancel" }],
  };
};

/** In E1's place for a flow on the scratchpad, when another Simplicial's is on its port (#574). */
export const otherScratchpadNotice = (file: string, port: number, without: () => void): Notice => {
  const { title, detail } = say("simplicial.msg.other-scratchpad", { port, file });
  return {
    title,
    text: [detail ?? ""],
    actions: [{ label: "Open without a station", run: without }, { label: "Cancel" }],
  };
};

/** The title of both dialogs that offer to switch the window's station: what is at hand, never a question. */
const OTHER_STATION = "Another station";

/** A station as these sentences and their keys say it: the scratchpad is "the scratchpad". */
const theStation = (told: string) => (/^scratchpad($| )/.test(told) ? `the ${told}` : told);

/** E5: the flow `file`'s station (`to`) isn't this window's (`mine`), both as stationLink's toldApart says them.
 *  `act.here`, when the flow may be taken onto this window's station: open it on that one, as it is. */
export const otherStationNotice = (
  file: string,
  mine: string,
  to: string,
  act: { switch: () => void; newWindow: () => void; here?: () => void },
): Notice => {
  const [theirs, ours] = [theStation(to), theStation(mine)];
  const other = act.here ? `the flow on ${ours}` : `${file} in a new window and keep ${ours} here`;
  return {
    title: OTHER_STATION,
    text: [
      `${file} is a flow on ${theirs}, and this window works on ${ours}. Switch it to ${theirs}, or open ${other}.`,
    ],
    actions: [
      { label: "Switch", primary: true, run: act.switch },
      ...(act.here ? [{ label: `Open on ${ours}`, run: act.here }] : []),
      { label: "New window", run: act.newWindow },
      { label: "Cancel" },
    ],
  };
};

/** #263: the station this window started for the flow calls itself another name than the flow's. */
export const startedOtherNotice = (file: string, flow: string, engine: string, open: () => void): Notice => ({
  ...startedNote(file, flow, engine),
  actions: [{ label: "Open on this station", primary: true, run: open }, { label: "Cancel" }],
});

/** Find the station… picked another station (`st`) than the flow's (`made`). */
export const notThisNotice = (
  file: string,
  st: { name: string; version?: string },
  made: StationRef,
  use: () => void,
): Notice => ({
  title: `This is ${st.name}, not ${made.name}`,
  text: [`Open ${file} on ${named(st)}? Its changes that don't fit ${st.name} are kept in the file.`],
  actions: [{ label: "Use it", primary: true, run: use }, { label: "Cancel" }],
});

/** A .pst picked (its station `to`) while the window works on another (`mine`), both as toldApart says them. */
export const openStationNotice = (
  mine: string,
  to: string,
  act: { switch: () => void; newWindow: () => void },
): Notice => ({
  title: OTHER_STATION,
  text: [`This window works on ${mine}. Switch it to ${to} to see its page, or open it in a new window.`],
  actions: [
    { label: "Switch", primary: true, run: act.switch },
    { label: "New window", run: act.newWindow },
    { label: "Cancel" },
  ],
});
