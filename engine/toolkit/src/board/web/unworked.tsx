// The card of a block whose range or start is a formula, before a run has said what it comes to (settings.ts unworked).
import { Instrument } from "@paperboatlab/ui/plot";

export const Unworked = ({ name, detail }: { name: string; detail?: string }) => (
  <Instrument name={name} detail={detail} value="–" idle hint="Run to work out its formula" />
);
