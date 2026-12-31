// The two choices the run controls open for a flow with pins on its station (behindPins.ts): where it runs, and what is
// behind its pins.
import type { RefObject } from "react";
import { Popover, Segmented } from "@paperboatlab/ui";
import { placeOf, places, realPinsNeed, runsOn } from "./behindPins.ts";
import type { RunSettings, TargetDef } from "./protocol.ts";

export type PinChoice = {
  targets: TargetDef[];
  value: RunSettings;
  /** Why neither can be changed now, or "". */
  locked: string;
  onChange: (change: RunSettings) => void;
};

export function BehindPins({
  anchor,
  onClose,
  targets,
  value,
  locked,
  onChange,
}: PinChoice & { anchor: RefObject<HTMLElement | null>; onClose: () => void }) {
  const place = placeOf(value);
  // why the real pins can't be taken here, or nothing
  const noRealPins = !value.on
    ? `Needs ${realPinsNeed(targets)}`
    : value.emulated
      ? "An emulated board has no real pins"
      : undefined;
  return (
    <Popover
      anchor={anchor}
      label="Target"
      role="dialog"
      side="above"
      align="center"
      gap={12}
      className="run-target-pop"
      onClose={onClose}
    >
      <span>Runs on</span>
      <Segmented
        label="Runs on"
        disabled={!!locked}
        options={[{ value: "", label: "This computer" }, ...places(targets, value, (t) => t.short)]}
        value={place}
        onChange={(next) => {
          if (next !== place) onChange(runsOn(next));
        }}
      />
      <span>Behind the pins</span>
      <Segmented
        label="Behind the pins"
        disabled={!!locked}
        options={[
          { value: "model", label: "Model" },
          { value: "real", label: "Real pins", disabled: !!noRealPins, hint: noRealPins },
        ]}
        value={value.behind ?? "model"}
        onChange={(behind) => onChange({ behind: behind === "real" ? "real" : undefined })}
      />
      {locked && <small>{locked}</small>}
    </Popover>
  );
}
