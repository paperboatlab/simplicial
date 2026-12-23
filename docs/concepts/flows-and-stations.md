# Flows and stations

A **station** is what you simulate: its objects, its own blocks, its variables, a starting flow and a Board layout. A **flow** is what you do with it: blocks, wires, variables and run settings. A station comes as a folder of code or as one `.pst` package.

A flow file holds only what differs from its station. Change the station and every flow on it follows; a flow stays small and readable. The price is that a flow needs its station: Simplicial looks for it by path and name, and says which changes no longer fit.

Without a station you work on the **Scratchpad**: built-in and toolkit blocks, no objects.

In practice: keep a `.pst` beside the flows that use it, or install it. Simplicial never writes a `.pst`; a new version is packed.

## See also

- [[guides/organise/open-a-flow-on-its-station]]
- [[reference/formats]]
- [[guides/stations/index]]
