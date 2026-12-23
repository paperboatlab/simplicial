# Work in a shared hub

Use this when a hub is shared and several people use it.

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
