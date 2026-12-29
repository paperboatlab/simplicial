// The examples Simplicial lists, and the offer of the package one needs: the kit asks, installs with one toast and
// opens it (useExampleOffer); the calls and the words are Simplicial's.
import { type Example, useExampleOffer as useOffer, type useToasts } from "@paperboatlab/ui";
import { useState } from "react";
import { failed as failure, toast } from "./docs.ts";
import { installPackage, listExamples, openExample, packagePlan } from "./hubs.ts";
import type { MessageId, Values } from "./messages.ts";

/** from: the folder an example opens beside; notes: the window toasts; failed: say an error there. */
export function useExampleOffer(
  from: string | undefined,
  notes: ReturnType<typeof useToasts>,
  failed: (id: MessageId, err: unknown, params?: Values) => void,
) {
  const [examples, setExamples] = useState<Example[]>([]);
  const offers = useOffer({
    examples,
    open: (id) => openExample(id, from),
    plan: packagePlan,
    install: async (o, line) => {
      await installPackage(o.pkg, o.version ?? "", line);
      setExamples(await listExamples());
    },
    show: notes.show,
    said: {
      installing: (o, line) =>
        toast("simplicial.msg.package-installing", { package: o.pkg, line: line ?? "for the example " + o.name }),
      installed: (o) =>
        toast("simplicial.msg.package-installed", {
          package: o.pkg,
          version: o.version ? " " + o.version : "",
          example: o.name,
        }),
      notInstalled: (o, e) => failure("simplicial.msg.package-not-installed", e, { package: o.pkg }),
    },
    failed: (e) => failed("simplicial.msg.example-not-opened", e),
  });
  return {
    examples,
    /** Read the examples again. */
    loadExamples: () => void listExamples().then(setExamples),
    offer: offers.offer,
    closeOffer: offers.closeOffer,
    offerExample: offers.offerExample,
    openAnExample: offers.openExample,
    exampleOfferAdapter: offers.adapter,
  };
}
