// node scripts/docs-offline.ts <export>: the docs export Simplicial ships, which F1 opens in the docs window, reads with
// no connection. The kit's check (`@paperboatlab/ui/docs-offline`), with Simplicial's pages.
import { docsOffline } from "@paperboatlab/ui/docs-offline";

await docsOffline(process.argv[2], {
  contents: { rows: "Getting started", page: "getting-started.html" },
  search: { words: "subsystem files", page: "reference/formats.html" },
  link: {
    on: "guides/write/open-an-example.html",
    name: "Tutorials and examples",
    to: "tutorials/index.html#examples",
  },
  help: {
    "simplicial.panel.flow": "reference/interface.html#flow",
    "simplicial.block.state-space": "reference/blocks/continuous/state_space.html",
  },
  messages: "simplicial",
});
