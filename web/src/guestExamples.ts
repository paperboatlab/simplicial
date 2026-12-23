// The examples for a person of a shared hub: the kit's rows, in the same groups, as what they can do here. A guest has no
// window on the host's computer to open one in, so choosing one copies it into the hub; one of a package the host doesn't
// have has no files to copy, and says so.
import { exampleCommands, type Command, type Example } from "@paperboatlab/ui";

export function guestExampleCommands(
  examples: Example[],
  copy: (id: string, name: string) => void,
  needsHost: (e: Example) => void,
): Command[] {
  const named = new Map(examples.map((e) => [e.id, e]));
  return exampleCommands(examples, (id) => copy(id, named.get(id)!.name), needsHost).map((c) => {
    const e = named.get(c.id.slice("example:".length))!;
    return {
      ...c,
      label: `Copy example: ${e.name}`,
      ...(c.group === "examples" ? {} : { meta: `needs ${e.package}` }),
    };
  });
}
