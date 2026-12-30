// A board that the flow names and the station hasn't, as the page says it (target.ts): in Run settings, over the flow
// and in the run controls. `changed`: what a new answer may come with, such as an install.
import { useEffect, useState } from "react";
import type { NeedCheck } from "@paperboatlab/ui/packages";
import { checkNeeds, GUEST } from "./hubs.ts";
import { missingBoard, type MissingBoard } from "./target.ts";

export function useMissingBoard(id: string | undefined, changed?: unknown): MissingBoard | null {
  const [checked, setChecked] = useState<{ id: string; need: NeedCheck | null } | null>(null);
  useEffect(() => {
    // the station's computer is the host's: what a guest's has is beside the point
    if (!id || GUEST) return;
    let gone = false;
    void checkNeeds([{ kind: "toolkit", name: id.split("/")[0], range: "" }]).then((rows) => {
      if (!gone && Array.isArray(rows)) setChecked({ id, need: rows[0] ?? null });
    });
    return () => {
      gone = true;
    };
  }, [id, changed]);
  return id ? missingBoard(id, checked?.id === id ? checked.need : null) : null;
}
