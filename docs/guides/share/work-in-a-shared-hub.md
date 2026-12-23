# Work in a shared hub

Use this when a hub is shared and several people use it.

> [!note] Picture: simplicial-work-in-a-shared-hub-run
> **Shows:** the run controls while somebody else's run goes.
> **State:** the hub **Furuta Lab**, shared; a guest called Mei started a run of `motor-speed.psf` with a length of 60 s and the speed 1×; the host's window, the pointer on the run controls.
> **Labels:** 1 who started the run, 2 the speed, which only they can change
> **Crop:** the run controls.
> **Alt:** The run controls with the disc of Mei beside the time of the run.
> **Caption:** Everyone who has the flow open watches the same run. The disc says whose it is.

1. The host shares the hub with `paperboat share`.
2. The others open the address the host gives. From another computer they first forward the share's port over SSH ([Share a hub](pb:paperboat/guides/hubs/share)).
3. Open a saved flow.
4. Edit and run it.

The bar shows who is there. A saved flow that can be shared joins the live document by itself.

## Variations

- On a shared station, a run asked for while another is going is queued.
- Guests can save results.

## If it doesn't work

- *Only the host can install or remove toolkits*.
- *is not started. Only the host can start it.*: ask the host. A shared hub starts station packages only.
- A guest cannot write into package folders that the hub's `hub.toml` names.
- A station opens only the hub's files.

## See also

- [[guides/share/edit-a-flow-together]]
- [Share a hub (Paperboat)](pb:paperboat/guides/hubs/share)
- [[concepts/trust-and-starting-stations]]
