// The examples Simplicial lists, and the offer of the package one needs: the kit asks, installs with one toast and
// opens it (useExampleOffer); the calls and the words are Simplicial's.
import { type Example, kitToast, useExampleOffer as useOffer, type useToasts } from "@paperboatlab/ui";
import { useState } from "react";
import { APP, failed as failure, toast } from "./docs.ts";
import {
  GUEST,
  installPackage,
  listExamples,
  openApps,
  openExample,
  packagePlan,
  planAppReopen,
  runAppReopen,
} from "./hubs.ts";
import type { MessageId, Values } from "./messages.ts";

/** from: the folder an example opens beside; notes: the window toasts; failed: say an error there; working: whether
 *  something is still running here (said before closing to update). */
export function useExampleOffer(
  from: string | undefined,
  notes: ReturnType<typeof useToasts>,
  failed: (id: MessageId, err: unknown, params?: Values) => void,
  working?: () => boolean,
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
    app: {
      guest: GUEST,
      open: () =>
        void openApps().catch((e) => notes.show(kitToast("kit.msg.launcher-not-opened", { error: e.message }))),
      ...(GUEST
        ? {}
        : {
            reopen: {
              app: APP,
              plan: (needs) => planAppReopen(needs.action, needs.app),
              run: (needs, example) => runAppReopen(needs.action, needs.app, example),
              ...(working && { working }),
            },
          }),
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
    offerExample: offers.offerExample,
    openAnExample: offers.openExample,
  };
}
