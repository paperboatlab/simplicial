// Make a package from these… (paperboat#259, P7, #282): Simplicial's words for the kit's MakePackage (#340), which has
// the flow and the words every app shares (what takes each file, what it becomes, the name taken, Add files…): the lead,
// the licence's hint and the menu item's why. Pure; MakePackage.tsx gives them.
import { MAKE_LABEL, makeItem as kitMakeItem } from "@paperboatlab/ui/packages";
import type { MenuItem } from "@paperboatlab/ui";

/** Over the dialog's fields. */
export const MAKE_LEAD = "From Simplicial: the subsystems you selected. Add files of other kinds if you like.";

/** Beside the licence: a subsystems package alone is CC-BY-4.0; another mix, the kit's own words. */
export const makeLicenceHint = (kinds: string[]) =>
  kinds.length === 1 && kinds[0] === "subsystem-library" ? "subsystems: CC-BY-4.0; free, always" : undefined;

export { MAKE_LABEL };
export const MAKE_WHY = "choose files in Show files first: Shift or Ctrl click";

/** The files menu's item (and the palette's): how many files, or why it can't yet (the kit's, with Simplicial's why). */
export const makeItem = (files: readonly string[], run: () => void): MenuItem => kitMakeItem(files, run, MAKE_WHY);
