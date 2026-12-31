import assert from "node:assert/strict";
import { test } from "node:test";
import { sizeWords } from "./size.ts";

const KB = 1024;

test("a board's memory is said in kilobytes, and in megabytes from a megabyte on", () => {
  assert.equal(sizeWords(undefined, 32 * KB), "of 32 KB");
  assert.equal(sizeWords(8500, 32 * KB), "8.3 of 32 KB");
  assert.equal(sizeWords(14950, 512 * KB), "14.6 of 512 KB");
  assert.equal(sizeWords(undefined, 4096 * KB), "of 4 MB");
  assert.equal(sizeWords(14950, 4096 * KB), "15 KB of 4 MB"); // not "0.01", and two letters shorter than in kilobytes
  assert.equal(sizeWords(1_300_000, 4096 * KB), "1.24 of 4 MB");
  assert.equal(sizeWords(300 * KB, 1536 * KB), "0.29 of 1.5 MB");
});
