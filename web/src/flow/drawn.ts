// Two things every drawing of a block shares: on the canvas, in the Library and quick add, and on the docs' pages.

import { isRef } from "@paperboatlab/ui/canvas";
import type { BlockNode } from "./flowModel.ts";

/** The type of a Note, drawn as its text. */
export const NOTE = "comment";

/** Drawn as its text: a Note the station knows. One whose text a variable gives keeps its card, which shows which. */
export const isNote = ({ def, params, missing }: BlockNode["data"]) =>
  def.type === NOTE && !missing && !isRef(params.text);

/** The latest value (`{live}`, a Display's) of a block drawn off the canvas, where no run gives it one. */
export const SAMPLE_VALUE = 0.42;
