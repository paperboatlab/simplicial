# Make a station from a Modelica model

Use this when your system is a Modelica model. Articula writes the station.

1. Open the model in Articula.
2. Export it as a **Station**: [Export a station](pb:articula/guides/share/export-a-station).
3. Open the `.pst` in Simplicial with **Open .pst…**.
4. Press {kbd}`Ctrl R`.

The model's parameters are properties of the station's object.

## Variations

- `articula export --from-pst old.pst` exports an old station again from the Modelica inside it.
- What a station cannot take is listed in [Station export](pb:articula/reference/export-station).

## If it doesn't work

- Building needs Podman or Docker.
- An FMU does not run as a station: export it again on the equations path.

## See also

- [[with-other-apps]]
- [[guides/share/pack-a-station]]
