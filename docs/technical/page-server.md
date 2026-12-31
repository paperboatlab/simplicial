# Page server

The window of Simplicial is a web page, and a page can't read your files or start a station. It asks a small server on the same computer to do that: the *page server*, which `paperboat open simplicial` starts. The server also delivers the page itself. This page lists what it answers, for people who change the window or the engine.

## Ask it yourself

Every answer is plain HTTP, mostly with JSON, so you can look at it in a terminal while Simplicial is open. The port stands in the address of the window:

```text
$ curl http://localhost:30471/__paperboat/stations
[{"domain":"tank","engine":"tank","name":"tank","port":51303,"url":"ws://localhost:51303"}]
```

A run doesn't go through this server. For that, the page talks to the station directly, over a [[technical/architecture#what-happens-when-you-open-a-flow|WebSocket on the station's own port]].

## Rules for a request

| Rule | Status when it is broken |
| --- | --- |
| The connection comes from a program of the user that the server runs as: [whose connection it is](#whose-connection-it-is) | 403 |
| A request comes from this computer: the headers `Host` and, if there is one, `Origin` say `localhost`, `127.0.0.1` or `[::1]` | 403 |
| A request that changes something is a `POST` with the header `X-Paperboat-Page`. A form on another web site can't send this header | 405 |
| A route that works on files says where: `?hub=<id>` for a hub, or `?folder=<path>` with the whole path of a folder | 404 |
| A path stays inside that place, also when a link in it is followed | 400 or 404 |
| `hub/file` writes only into the hub or the folder that the window has open, and never into an example | 403 |

A refusal has its words in the body and the id of the message in the header `X-Paperboat-Msg`. [[technical/results-and-servers#help-ids-and-messages|Help ids and messages]] explains both, and the section before it the header `X-Paperboat-Server`.

## Whose connection it is

The page server answers the programs of the user it runs as, on Linux those of root too (macOS doesn't show them), and nobody else on the same computer. It asks the system whose program is at the other end of each connection, before it answers a request or opens a socket. Another user gets one sentence, *This Simplicial belongs to another user of this computer.* When the system doesn't say whose a connection is, the server refuses it too, and its log says why.

A [[concepts/flows-and-stations|station's]] own server does the same. A station that was started with `sudo` also answers the user who called `sudo`. A page server started with `sudo` answers root's programs only.

Two cases ask nothing: a page server started with another `--host`, which is meant to be reached from elsewhere, and both servers on Windows.

## The routes

All addresses begin with `/__paperboat/`. A route is asked with `GET` unless its row says `POST`. Many of them run the `paperboat` command and pass on its answer.

### Folders and files

| Route | What it does |
| --- | --- |
| `workspace` | Says which folder or hub is open. `POST` opens another one: `{"folder": …}`, `{"hub": …}`, `{"file": …}`, or `{}` for none |
| `hubs` | Lists the hubs of this computer |
| `hub/files` | Lists the files of a hub or folder. A flow comes with the station that it names and the path where this station was found, a package with the name and version of its station |
| `hub/file` | Reads a `.psf` or `.pss` file. `POST` writes one, or a screenshot into `screenshots/`. With `create=1` it never replaces a file, and with `compare=1` never one that [[technical/page-server#save-a-flow\|has changed]] since the window read it |
| `hub/trash` | Lists what is in [[technical/page-server#delete-a-file\|the trash]]. `POST` moves a file or a folder there. `hub/trash/restore`, `hub/trash/delete` and `hub/trash/empty` do the rest |
| `hub/preview` | Gives the bytes of a file for its preview, 20 MiB at most |
| `pbr/…` | Passes a request about a results file on to Paperboat's [[technical/results-and-servers#the-page-and-results-files\|results service]] |
| `recent`, `settings` | The list of recent files and the settings, which all apps share. `POST` clears the list, or changes the settings that it names |
| `hub/live`, `hub/presence` | `POST` for windows that [[technical/page-server#edit-a-flow-together\|edit a flow together]] |
| `hub/apps`, `hub/sessions` | Lists the installed apps with the files that they open, and the apps that are running |
| `app/open`, `hub/open` | `POST` starts another app, if it isn't running, and answers with its address: `app/open` for what this window has open, `hub/open` at a file |

### Stations

| Route | What it does |
| --- | --- |
| `station/find` | Says where the station of a flow is |
| `station/start` | `POST` starts a station in the background and answers with its port |
| `station/install` | `POST` installs the toolkits that a failed start was missing, and starts the station again |
| `station/log` | Gives what the start of a station has written so far |
| `stations`, `status` | Lists the stations that are running. `status` has those that are starting too, with how far they are |
| `variables.remote` | The variables that Julix shares. Julix sends them to `share`, the only WebSocket of this server |

### Examples, packages and toolkits

| Route | What it does |
| --- | --- |
| `examples` | Lists Paperboat's examples for Simplicial |
| `example/open`, `example/copy` | `POST` opens an example where it is, or copies it to a folder and opens the copy |
| `list` | Lists what Paperboat has and could install, for the search |
| `package/check` | `POST` says which toolkits and packages of a list are there |
| `package/plan` | `POST` says what installing a package would add |
| `package/install` | `POST` installs a package in the background. `GET` says how far it is |
| `package/make`, `package/pack` | `POST` makes a package from files of the hub, and packs it into a `.pbpkg` file. The answer of `package/make` has `needs`, the toolkits that the subsystems among the files name |
| `subsystems` | Lists the subsystem files of installed packages, with what they contain |
| `toolkits` | Lists the [[technical/toolkit-plugins#an-instrument-of-its-own\|web parts of the toolkits]]. The files are at `toolkits/<name>/index.js` and `index.css` |
| `launcher` | `POST` opens the Launcher on its page Runtimes, or with `page=packages` on Packages |

Any other address gives a file of the page.

## Start a station

Opening a flow takes three of these routes. First the page asks where the station of the flow is:

```text
$ curl "http://localhost:30471/__paperboat/station/find?hub=h_4f1c&path=flows/fill.psf"
{"found":{"name":"tank","path":"stations/tank.pst","version":"0.1.0","where":"path", …}}
```

`where` says how it was found: by the `path` in the flow, by its name in the hub (`workspace`), among the `installed` stations, or because it is `running`. If the station is nowhere, the answer has `missing` with its name, and `looked` with the places.

Then the page starts it with a `POST` to `station/start?hub=h_4f1c&path=stations/tank.pst`:

| Answer | What it means |
| --- | --- |
| `{"port": 51303, "url": "ws://localhost:51303"}` | The station is starting on this port. A package that is running already keeps its port |
| `{"waits": true, "changed": […]}` | The station is code that [[concepts/trust-and-starting-stations\|waits for you]]. `changed` names the files that are different since you last started it. When you press **Start**, the page sends the request again with `asked=1` |

Starting can take a while. The page asks `status` until the state of the station is `running` or `failed`. A failure has its reason in `error`, and the names of toolkits that weren't there in `missing`. For these, `station/install?port=51303` installs them and starts the station again on the same port.

## Install a package

An installation may take minutes, so the `POST` to `package/install?package=control&version=0.4.0` answers at once with the status 202 and an `id`. `GET package/install?id=1` then says how it goes:

```json
{"package": "control", "version": "0.4.0", "state": "working", "line": "…", "error": ""}
```

`line` is the latest line of `paperboat package install`, and the state ends as `done` or `failed`. While a package is being installed, asking for it again gives the same `id`. An installation that takes longer than 30 minutes is stopped.

The window can also install or pack a package that it has made. `install?from=<folder>` and `pack` accept only folders that `package/make` of this server has written.

## Save a flow

Other programs write into flows too: a text editor, a script, or the second page server of a shared hub. A save doesn't undo their work. The window sends the flow as it was when it read the file, `before`, together with the new `text`, and has `compare=1` in the address:

```json
{"before": {"paperboat": 1, "flow": {…}, …}, "text": "{\n  \"paperboat\": 1, …"}
```

If the file no longer has what `before` says, nothing is written. The answer is 409, with the message *This flow changed on disk. Save a copy or reopen it.* This is so in a hub, in a folder and for a file that is opened alone. A file that somebody has deleted meanwhile is written again.

While a flow is edited live, the live session writes its file. A save from any other window gets a 409 with *This flow is being edited live. Save a copy, or open it again without saving and choose Edit live.*

A new text never goes into the file piece by piece. The server writes a hidden file beside it and then puts that in the place of the old one, so a program that syncs the folder never sees half a flow. For this last step it *holds* the file: while `.fill.psf.writing` lies beside `fill.psf`, every other program of Paperboat that wants to write the flow waits.

## Delete a file

A file that you delete in **Show files** goes into a trash: `.paperboat/trash` in a hub, which every app uses, and `.simplicial/trash` in any other folder. The server answers for the folder that the window has open, and for no other.

| Request | Body | Answer |
| --- | --- | --- |
| `GET hub/trash` | | `list` with the newest first, and `keep`, how many milliseconds a file stays. It is `null` in a hub that keeps everything |
| `POST hub/trash` | `{"path": "flows/fill.psf"}` | The `id` of the entry, with its `path` and its `kind`, `file` or `folder` |
| `POST hub/trash/restore` | `{"id": …}`, and `to` for another place | The `path` where it is now. If the old name is taken, this is a new name beside it |
| `POST hub/trash/delete` | `{"id": …}` | `{}`. The entry is gone for good |
| `POST hub/trash/empty` | `{}` | `{}` |

A step that can't be done changes nothing. The status says why:

| Status | Cause |
| --- | --- |
| 403 | The path leaves the folder, leads through a link or into a hidden folder. For a guest: it belongs to a package of the hub, or to a hub inside it |
| 404 | No file is at this path |
| 409 | Something else is in the way |
| 410 | The entry isn't in the trash any more |

The code for the trash itself comes from Paperboat, so all apps write it in the same form: `<trash>/<id>/<path>`, with a file `trashed.json` beside it that says where the file was, when it was deleted and by whom.

## Edit a flow together

When several windows [[guides/share/edit-a-flow-together|edit a flow together]], the server writes the file for them. Each window sends its changes to `hub/live`, with its own id in `window` and one of these words in `route`:

| `route` | What it does |
| --- | --- |
| `join` | Opens the flow for this window. The answer has the `session`, the `version` and the text of the flow |
| `steps` | Sends changes, each with the flow before and after it, and the version that they start from. The server checks them, writes the file and raises the version |
| `here` | Says that the window is still there. The answer has the version, so that the window sees whether others changed something |
| `canvas` | Sends where a guest's pointer is and what is selected. The answer has the same of the others |
| `save` | Answers that the file is up to date, because every step is written at once |
| `leave` | Takes the window out of the session |

A window whose version is too old gets the status 409 and the steps that it lacks. It applies them and sends its own again. The server keeps the last 64 steps. For a window that lacks more, the answer has the whole flow.

What another program writes into the file meanwhile counts as one more step, and all windows get it. The session ends with the status 412 only if the file isn't a flow any more, or if its station or its run settings are different: each window has those from the time it opened the flow.

While the file is in the trash, the server answers a step with the status 410 and writes nothing. The windows keep their changes, and send them when the file is back.

`hub/presence` tells who is in the hub and which flow each person has open. A person who isn't heard of for 15 s counts as away, and is taken off the list after two minutes. If the flow of the window that asks has left its place, the answer has `away` too: `{"trash": <id>}` for a flow in the trash, `{"moved": <path>}` for one that came back under another name, and `{"lost": true}` if nobody knows. `files` is a stamp of the names of the hub's files and folders, another once one comes or goes and the same after a save: a window lists its **Files** again when it changes, so what a run or another program writes there shows by itself.

### Guests

`paperboat share` starts a second page server, for the guests of the hub, and a gateway in front of it. The gateway adds a secret and the name of the guest to each request, and this server refuses every request without the secret.

A guest may use only the routes that are marked for guests in the code. With them, guests read, write and delete the files of the hub, copy examples into it and make packages. They see no hidden files, and can't change the packages of the hub, or a hub that lies inside it. Every other route answers *not available in a shared hub*, with the status 403.

## Add a route

The routes are a table, `hub_routes()` in `engine/core/src/web/hub_routes.cpp`. A new row has the path, a guard, the function that answers, and whether guests may use it. The guard is checked before your function is called:

| Guard | What it checks |
| --- | --- |
| `page` | The headers name this computer |
| `here` | The request also comes from an address of this computer |
| `in_root` | It also names a hub or a folder that exists. Your function gets it as `ask.root` |

The rest is up to your function:

- **It changes something:** begin with `if (!posted(ask.request)) return not_from_page();`.
- **It takes a path:** turn it into a file with `hubs::inside(ask.root, path)`, which answers nothing for a path that leads out. For guests, ask `guest_path_allowed()` too.
- **It refuses:** name a message of the catalogue, as in `refuse(404, say("simplicial.msg.not-found"))`, so that the window can offer **Learn more**.
- **It takes longer than a moment:** answer with 202 and let the page ask again. A request that waits holds one of the few threads of the server.

## Where it is in the code

| File in `engine/core/src/web/` | What it holds |
| --- | --- |
| `page_server.cpp` | The start of the server, the files of the page, the lists of stations and toolkits |
| `hub_routes.cpp` | The table of routes, hubs, files and examples |
| `pbr_routes.cpp` | Requests about results files, passed on to the results service |
| `workspace_routes.cpp`, `station_routes.cpp`, `package_routes.cpp` | The open folder and the settings, stations, packages |
| `live_flow.cpp` | Editing together |
| `trash_routes.cpp` | The trash |
| `page_state.cpp`, `http.cpp` | The guards, the paths of guests, the checks of the headers |

## See also

- **Topics:** [[guides/organise/manage-files|Manage files]], [[guides/share/work-in-a-shared-hub|Work in a shared hub]]
- **Reference:** [[reference/messages|Messages]], [[reference/commands|Commands]]
- **For developers:** [[technical/architecture|Architecture]], [[technical/results-and-servers|Results, servers and help ids]]
- **Paperboat:** [Sessions](pb:paperboat/concepts/sessions), [Commands](pb:paperboat/reference/commands)
