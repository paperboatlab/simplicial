// A run for harness.test.ts to kill: a test that holds a browser whose page is busy, and a station and a page server
// where there is an engine build. It writes its own process, the browser's folder and the two others' processes into the
// file `HELD` names.
import fs from "node:fs";
import { test } from "node:test";
import {
  connect,
  exited,
  missing,
  port,
  removeTemp,
  spawnBrowser,
  spawnServer,
  spawnStation,
  stopAll,
  tempDir,
  testEnv,
  waitForServer,
} from "./harness.ts";

test("holds a browser, a station and a page server", async () => {
  const tmp = tempDir("held-browser");
  const child = spawnBrowser(tmp);
  const page = await connect(child);
  await page.run("void setTimeout(() => { for (;;); }, 50)");
  const others = [];
  if (!missing) {
    const env = testEnv(tmp);
    const web = await port();
    others.push(spawnStation(await port(), tmp, env), spawnServer(web, tmp, env));
    await waitForServer(web);
  }
  // written beside it and renamed: the test reads the file as soon as it is there
  fs.writeFileSync(
    `${process.env.HELD}.new`,
    JSON.stringify({ pid: process.pid, dir: tmp, others: others.map((k) => k.pid) }),
  );
  fs.renameSync(`${process.env.HELD}.new`, process.env.HELD!);
  // ends by itself, should the run that would kill it be killed first
  await exited(child, 60_000);
  await stopAll([child, ...others], page);
  removeTemp(tmp);
});
