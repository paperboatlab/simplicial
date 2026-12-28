// A run for harness.test.ts to kill: a test that holds a browser whose page is busy. It writes its own process and the
// browser's folder into the file `HELD` names.
import fs from "node:fs";
import { test } from "node:test";
import { connect, exited, removeTemp, spawnBrowser, stopAll, tempDir } from "./harness.ts";

test("holds a browser", async () => {
  const tmp = tempDir("held-browser");
  const child = spawnBrowser(tmp);
  const page = await connect(child);
  await page.run("void setTimeout(() => { for (;;); }, 50)");
  // written beside it and renamed: the test reads the file as soon as it is there
  fs.writeFileSync(`${process.env.HELD}.new`, JSON.stringify({ pid: process.pid, dir: tmp }));
  fs.renameSync(`${process.env.HELD}.new`, process.env.HELD!);
  // ends by itself, should the run that would kill it be killed first
  await exited(child, 60_000);
  await stopAll([child], page);
  removeTemp(tmp);
});
