// The files a station's meshes are in, over its WebSocket, a piece at a time (protocol/README.md, Files): the only way
// to them that a guest of a shared hub has too. One reader for each connection, so a station that starts again has its
// files read again.
import { MESH_LIMITS, meshFiles, type MeshFiles } from "@paperboatlab/ui/stage";
import type { ClientMsg, ServerMsg } from "./protocol.ts";

type FileMsg = Extract<ServerMsg, { type: "file" }>;
export type FilePiece = FileMsg & { bytes?: Uint8Array<ArrayBuffer> };

/** A binary message: the length of its `file` message as JSON (four bytes, the lowest first), that, then the bytes. */
export function filePiece(data: ArrayBuffer): FilePiece {
  const head = new DataView(data).getUint32(0, true);
  const msg = JSON.parse(new TextDecoder().decode(new Uint8Array(data, 4, head))) as FileMsg;
  return { ...msg, bytes: new Uint8Array(data, 4 + head) };
}

export type StationFiles = {
  /** A file whole, by its name in the station's folder. Fails with why the page can't have it, to follow "can't be opened: ". */
  bring: (name: string) => Promise<Blob>;
  /** The station's answer. */
  heard: (piece: FilePiece) => void;
  /** The connection has gone, and what was asked for with it. */
  close: () => void;
};

/** The files of the station at the other end of `send`; `answers`: its hello says it sends them. */
export function stationFiles(send: (m: ClientMsg) => void, answers: boolean): StationFiles {
  const waiting = new Map<string, (piece: FilePiece) => void>();
  const coming = new Map<string, Promise<Blob>>();
  let gone = false;
  const ask = (name: string, at: number) =>
    new Promise<FilePiece>((done) => {
      if (gone) return done({ type: "file", name, error: "the station has stopped" });
      waiting.set(name, done);
      send({ type: "file.get", name, at });
    });
  const whole = async (name: string) => {
    if (!answers) throw new Error("the Paperboat that runs this station is too old to send it");
    const pieces: Uint8Array<ArrayBuffer>[] = [];
    let at = 0;
    let first: number | undefined;
    do {
      const { error, size = 0, bytes } = await ask(name, at);
      if (error !== undefined) throw new Error(error);
      if (size > MESH_LIMITS.bytes)
        throw new Error(`it is ${Math.ceil(size / 1e6)} MB, and the limit is ${MESH_LIMITS.bytes / 1e6} MB`);
      first ??= size;
      if (size !== first || (!bytes?.length && at < size)) throw new Error("it was written while it was read");
      if (bytes) pieces.push(bytes);
      at += bytes?.length ?? 0;
    } while (at < first);
    return new Blob(pieces);
  };
  return {
    bring(name) {
      let blob = coming.get(name);
      if (!blob) coming.set(name, (blob = whole(name).finally(() => coming.delete(name))));
      return blob;
    },
    heard(piece) {
      const done = waiting.get(piece.name);
      waiting.delete(piece.name);
      done?.(piece);
    },
    close() {
      gone = true;
      for (const [name, done] of waiting) done({ type: "file", name, error: "the station has stopped" });
      waiting.clear();
    },
  };
}

/** The kit's message about `name`, with the path as the station gives it rather than the file's own name alone: one way
 *  for every line about a mesh. */
const byPath = (name: string, message: string) => {
  const file = name.slice(Math.max(name.lastIndexOf("/"), name.lastIndexOf("\\")) + 1);
  return message.startsWith(file) ? name + message.slice(file.length) : message;
};

/** The kit's reader over them. `say`: once for each file, that it can't be shown, or what it is shown without. */
export function stationMeshes(files: StationFiles, say: (level: "warn" | "error", text: string) => void): MeshFiles {
  const reader = meshFiles({ bring: files.bring });
  const told = new Set<string>();
  return {
    ...reader,
    hold(name) {
      const held = reader.hold(name);
      if (!told.has(name)) {
        told.add(name);
        void held.ready.then(() => {
          const { file, error } = held.now;
          if (error) say("error", byPath(name, error.message));
          else if (file?.missing.length) say("warn", `${name} is shown without ${file.missing.join(", ")}`);
        });
      }
      return held;
    },
  };
}
