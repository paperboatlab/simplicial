// Hub-wide presence for Simplicial (#632): polls the page server for visible participants and groups
// windows by stable actor identity through @paperboatlab/collab/presence so one person with several
// windows collapses to one entry while different people with the same display name stay distinct.
import { people as groupPeople, type Participant } from "@paperboatlab/collab/presence";
import type { FilePerson } from "@paperboatlab/ui/files";
import { filePeople, newId, peopleRows, type PeopleMenuRow } from "@paperboatlab/ui";
import { useCallback, useEffect, useState } from "react";
import { postPresence } from "./hubs.ts";

/** One stable window identifier per browser tab, shared by hub presence and live flow editing. */
export const WINDOW_ID = newId();

export type ServerParticipant = {
  actor: string;
  name: string;
  color: number;
  documents: (string | null)[];
  online: boolean;
  lostAt: number;
};

/** Where the flow this window has open went, when it isn't in its place any more: the trash entry that has it, its new
 *  path (it came back from there under another name), or nowhere the server knows. */
export type Away = { trash?: string; moved?: string; lost?: true };

export type PresenceResponse = {
  self: { actor: string; name: string; color: number };
  participants: ServerParticipant[];
  away?: Away;
  /** The host's window while the hub is shared: the open flow is live at the share, where its windows join it. */
  shared?: boolean;
  /** A stamp of the hub's names: another once a file or folder came or went. */
  files?: number;
};

export type HubPresence = {
  actor: string;
  name: string;
  color: number;
  state: "here" | "away" | "lost";
  flow?: string;
  since?: number;
};

/** Group server-filtered participants by stable actor identity and attach each actor's color. */
export function buildPresence(
  selfActor: string,
  currentFlow: string | null,
  participants: readonly ServerParticipant[],
): HubPresence[] {
  const colors = new Map<string, number>();
  for (const p of participants) {
    if (!colors.has(p.actor)) colors.set(p.actor, p.color);
  }
  const input: Participant[] = participants.map((p) => ({
    actor: p.actor,
    name: p.name,
    documents: p.documents,
    online: p.online,
    lostAt: p.lostAt,
  }));
  return groupPeople({ actor: selfActor, document: currentFlow }, input, () => true).map(({ document, ...p }) => ({
    ...p,
    color: colors.get(p.actor) ?? 1,
    ...(document ? { flow: document } : {}),
  }));
}

/** The flow a person has open, as the kit's rows have it: the file they are in. */
const inFiles = (people: readonly HubPresence[]) => people.map(({ flow, ...p }) => ({ ...p, path: flow }));

/** The rows of the People menu: who, where, and since when somebody is gone. */
export const peopleMenuRows = (people: readonly HubPresence[]): PeopleMenuRow[] => peopleRows(inFiles(people));

/** Who has each file open, by its path in the hub: the discs in Files. */
export const filePeopleMap = (people: readonly HubPresence[]): Readonly<Record<string, readonly FilePerson[]>> =>
  filePeople(inFiles(people));

/** Poll hub-wide presence while a hub workspace is open, and send clean leave on pagehide: who is here, where the open
 *  flow went when it isn't in its place, and whether it is live at a share of the hub (`setShared`: a live request was
 *  told otherwise before the next poll). */
export function useHubPresence({
  hub,
  flow,
  intervalMs = 1000,
}: {
  hub: string | undefined;
  flow: string | null;
  intervalMs?: number;
}): {
  people: HubPresence[];
  away: Away | undefined;
  shared: boolean;
  setShared: (shared: boolean) => void;
  /** The last `files` told: it outlives a lost line, so one that is back says whether anything came or went. */
  files: number;
} {
  const [snapshot, setSnapshot] = useState<{ hub: string; flow: string | null; data: PresenceResponse }>();
  const [files, setFiles] = useState(0);
  useEffect(() => {
    if (!hub) return;
    let alive = true;
    let timer: number;
    const run = async () => {
      try {
        const data = await postPresence(hub, { window: WINDOW_ID, flow, action: "heartbeat" });
        // asked every second: the same answer changes nothing, so that an idle window draws nothing again
        const next = data ? { hub, flow, data } : undefined;
        if (alive) setSnapshot((was) => (JSON.stringify(was) === JSON.stringify(next) ? was : next));
        if (alive && data?.files !== undefined) setFiles(data.files);
      } catch {
        if (alive) setSnapshot(undefined);
      } finally {
        if (alive) timer = window.setTimeout(run, intervalMs);
      }
    };
    void run();
    return () => {
      alive = false;
      window.clearTimeout(timer);
    };
  }, [hub, flow, intervalMs]);
  useEffect(() => {
    if (!hub) return;
    const onHide = (e: PageTransitionEvent) => {
      if (!e.persisted) void postPresence(hub, { window: WINDOW_ID, action: "leave" }, true).catch(() => {});
    };
    window.addEventListener("pagehide", onHide);
    return () => window.removeEventListener("pagehide", onHide);
  }, [hub]);
  const setShared = useCallback(
    (shared: boolean) => setSnapshot((s) => s && { ...s, data: { ...s.data, shared } }),
    [],
  );
  if (!snapshot || snapshot.hub !== hub) return { people: [], away: undefined, shared: false, setShared, files };
  const { self, participants, away, shared } = snapshot.data;
  return {
    people: buildPresence(self.actor, flow, participants),
    away: snapshot.flow === flow ? away : undefined,
    shared: snapshot.flow === flow && !!shared,
    setShared,
    files,
  };
}
