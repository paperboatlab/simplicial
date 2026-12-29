// Upload, for a flow with a control of the Board: what each one keeps on the board, confirmed first. A value changed here
// counts for this Upload only and doesn't change the flow.
import { composing, Dialog, Key, NumberField, Select, SettingRow, SettingsSection, Switch } from "@paperboatlab/ui";
import { useState } from "react";
import { HELP } from "./docs.ts";
import { type Control, held } from "./uploadControls.ts";

export function UploadDialog({
  board,
  controls,
  onUpload,
  onClose,
}: {
  /** The board's short name. */
  board: string;
  controls: Control[];
  /** With what each control keeps, by block; one whose value the page can't tell is left to the flow. */
  onUpload: (values: Record<string, number>) => void;
  onClose: () => void;
}) {
  const [values, setValues] = useState(() =>
    Object.fromEntries(controls.flatMap((c) => (c.value === undefined ? [] : [[c.name, c.value]]))),
  );
  const set = (name: string, value: number) => setValues((all) => ({ ...all, [name]: value }));
  const upload = () => onUpload(values);
  return (
    <Dialog
      help={HELP.upload}
      title="Upload"
      tags={[board]}
      className="upload"
      focus=".dialog-actions .key.primary"
      onClose={onClose}
      actions={
        <>
          <span className="grow" />
          <Key kind="primary" onClick={upload}>
            Upload
          </Key>
          <Key onClick={onClose}>Cancel</Key>
        </>
      }
    >
      <p className="settings-note">These stay on the board until the next Upload.</p>
      {/* biome-ignore lint/a11y/noStaticElementInteractions: Enter in a field uploads, as on the key that has the focus */}
      <div
        onKeyDown={(e) => {
          if (e.key !== "Enter" || composing(e) || !(e.target instanceof HTMLInputElement)) return;
          e.preventDefault(); // the focus goes back to the Upload key, which this Enter would press next
          upload();
        }}
      >
        <SettingsSection title="Controls">
          {controls.map((c) => {
            const value = values[c.name];
            return (
              <SettingRow key={c.name} label={c.name}>
                {value === undefined ? (
                  <small className="unit">as the flow has it</small>
                ) : c.kind === "switch" ? (
                  <Switch label={c.name} checked={!!value} onChange={(on) => set(c.name, Number(on))} />
                ) : c.kind === "choice" ? (
                  <Select
                    label={c.name}
                    value={value}
                    onChange={(v) => set(c.name, v)}
                    options={c.options.map((label, value) => ({ value, label }))}
                  />
                ) : (
                  <>
                    <NumberField
                      className="well"
                      aria-label={c.name}
                      value={value}
                      onChange={(v) => set(c.name, held(v, c.from, c.to, c.step))}
                    />
                    <small className="unit">{c.unit}</small>
                  </>
                )}
              </SettingRow>
            );
          })}
        </SettingsSection>
      </div>
    </Dialog>
  );
}
