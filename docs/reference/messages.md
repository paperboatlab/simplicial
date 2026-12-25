# Messages

Every message that Simplicial shows, what it means, and what to do. The fastest way here is from the message itself: press **Learn more** on it.

Most messages are notifications at the lower right of the window. A notification leaves after five seconds, or after ten when something failed or when it has a button. It stays as long as the pointer is on it, and **Notifications** in the bar keeps them all, with their buttons.

What a block says during a run isn't in this list, because its words depend on the block. The [[reference/interface#console|Console]] shows it with the name of the block, and the page of the block explains it. You find that page under [[reference/blocks/index|Blocks]].

Below its words, each entry says what kind it is:

| Kind | What it says |
| --- | --- |
| Information | Something is going on. You have nothing to do |
| Done | It worked |
| Warning | It worked in part, or in another way than you may expect |
| Error | It didn't work. The entry says why, and what helps |

Names in braces, such as `{name}`, stand for what the message fills in. These are the messages behind most questions:

| About | Messages |
| --- | --- |
| The station | [It can't start](messages.md#simplicial.msg.station-not-started), [it starts with your first run](messages.md#simplicial.msg.station-waits), [the station of a folder waits](messages.md#simplicial.msg.folder-station-waits), [its files have changed](messages.md#simplicial.msg.station-changed), [it is lost](messages.md#simplicial.msg.station-lost), [another scratchpad uses its port](messages.md#simplicial.msg.other-scratchpad) |
| Opening a flow | [Its station has another version](messages.md#simplicial.msg.flow-other-version), [some of its changes don't fit](messages.md#simplicial.msg.flow-misfits), [it opened without a station](messages.md#simplicial.msg.flow-without-station) |
| Runs | [The run failed](messages.md#simplicial.msg.run-failed), [a toolkit is missing](messages.md#simplicial.msg.missing-toolkits), [the results aren't kept any more](messages.md#simplicial.msg.results-gone) |
| Subsystems | [The file isn't found](messages.md#simplicial.msg.subsystem-missing), [it was moved](messages.md#simplicial.msg.subsystem-moved), [it has changed](messages.md#simplicial.msg.subsystem-changed) |
| Saving | [The file can't be saved](messages.md#simplicial.msg.not-saved), [the flow changed on disk](messages.md#simplicial.msg.flow-changed), [it is being edited live](messages.md#simplicial.msg.flow-live), [it is in an example](messages.md#simplicial.msg.example-read-only), [the folder isn't open](messages.md#simplicial.msg.not-this-folder) |
| Packages | [It lacks a toolkit it needs](messages.md#simplicial.msg.package-lacks), [it wasn't installed](messages.md#simplicial.msg.package-not-installed) |
| Deleting and the trash | [The file can't go there](messages.md#simplicial.msg.file-refused), [it isn't there any more](messages.md#simplicial.msg.file-gone), [it has left the trash](messages.md#simplicial.msg.not-in-trash) |
| Shared hubs | [Only the host can do that](messages.md#simplicial.msg.host-only), [somebody stopped your run](messages.md#simplicial.msg.your-run-stopped), [your change counts for the next run](messages.md#simplicial.msg.next-run) |

## All messages

```reference messages
```

## See also

- **Reference:** [[troubleshooting|Troubleshooting]], [[reference/interface|Interface]], [[reference/run-settings#when-a-run-is-refused-or-gives-up|What stops a run]]
