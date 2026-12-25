// The docs built beside the page, into web/dist/docs: what F1 opens, with no connection (paperboat-ui docs/export.md).
// docs/ exported by the released Malachite that malachite.json names, fetched once into the user's cache and checked
// against its sha256; MALACHITE=<a built checkout or an unpacked release> uses that one instead. The export's check
// names a page that is wrong and stops the build. Where Malachite can't be fetched the build goes on without docs,
// except on CI and in a release (CI=true): those never ship without them.
import { execFileSync, spawnSync } from "node:child_process";
import { createHash } from "node:crypto";
import fs from "node:fs";
import os from "node:os";
import path from "node:path";

/** A download that isn't the pinned file: it stops the build wherever it runs. */
class NotThePin extends Error {}

/** The pinned Malachite's folder, fetched the first time. */
async function pinned(): Promise<string> {
  const { version, sha256 } = JSON.parse(fs.readFileSync(path.join(import.meta.dirname, "malachite.json"), "utf8")) as {
    version: string;
    sha256: string;
  };
  const cache = path.join(process.env.XDG_CACHE_HOME || path.join(os.homedir(), ".cache"), "paperboat-docs");
  const dir = path.join(cache, `malachite-${version}-${sha256.slice(0, 16)}`);
  if (fs.existsSync(dir)) return dir;
  const url = `https://github.com/paperboatlab/malachite/releases/download/v${version}/malachite-${version}.tar.gz`;
  let bytes: Buffer | undefined;
  for (let tries = 1; !bytes; tries++) {
    try {
      const res = await fetch(url, { signal: AbortSignal.timeout(180_000) });
      if (!res.ok) throw new Error(`it answered ${res.status}`);
      bytes = Buffer.from(await res.arrayBuffer());
    } catch (e) {
      if (tries === 3) throw new Error(`can't fetch ${url}: ${(e as Error).message}`);
    }
  }
  const got = createHash("sha256").update(bytes).digest("hex");
  if (got !== sha256) throw new NotThePin(`${url} is not the pinned file: its sha256 is ${got}, not ${sha256}`);
  fs.mkdirSync(cache, { recursive: true });
  const unpack = fs.mkdtempSync(path.join(cache, "unpack-"));
  try {
    execFileSync("tar", ["-xzf", "-", "-C", unpack], { input: bytes });
    fs.renameSync(path.join(unpack, `malachite-${version}`), dir);
  } catch (e) {
    if (!fs.existsSync(dir)) throw e; // else another build put it there first
  } finally {
    fs.rmSync(unpack, { recursive: true, force: true });
  }
  return dir;
}

/** Exports the hub `docs` into the folder `to`, as the docs of `version`. */
export async function docsSite(docs: string, to: string, version: string) {
  let malachite = process.env.MALACHITE;
  if (!malachite) {
    try {
      malachite = await pinned();
    } catch (e) {
      if (e instanceof NotThePin || process.env.CI) throw e;
      console.warn(`This build has no docs (${(e as Error).message}). Build again with a connection to get them.`);
      return;
    }
  }
  const cli = path.join(path.resolve(malachite), "server/cli.ts");
  const args = [cli, "hub", "site", docs, to, "--check", "--version", version];
  if (spawnSync(process.execPath, args, { stdio: "inherit" }).status !== 0) {
    console.error("docs/ doesn't export: what is wrong is above");
    process.exit(1);
  }
}
