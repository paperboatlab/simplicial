# Pack a station

A packed station is one file that ends in `.pst`. Whoever has Simplicial opens it like a document, and needs neither your folder nor a compiler. Pack a station to give it to somebody, to keep a version of it, or to put it into a shared hub.

The example is the tank of [[guides/stations/write-a-python-station|Write a station in Python]].

## Give it a version

A package carries the name and the version of the station. Both stand in `station.toml`:

```toml
name = "tank"
version = "0.1.0"
```

Raise the version when you pass on a new state of the station. A flow remembers the version it was made with. In a terminal, the name alone means the newest: `paperboat run tank` says *tank 0.2.0; 0.1.0 is here too*.

Whoever opens your newer `.pst` loses the folders that Simplicial unpacked from older versions of it. A folder that they changed or saved something in stays, and so does one that a running station uses.

## Pack it

[[guides/stations/check-a-station|Check the station]] first. Then type this in the folder that holds it:

```text
$ paperboat pack tank
==> Packing station tank…
[ok] package created: tank-0.1.0.pst (6 files, 4.5 KB)
     sha256: ae4d071ceeaf331467f19db1bccd26e97ea77126afac148a69de8490d5a0ec28
```

The file is in the folder where you typed the command. `--out tank-for-lab.pst` gives it another name or place. The line with `sha256` is a fingerprint of the file: somebody who gets it can compare it with yours.

A C++ station is compiled as it is packed, which needs Podman or Docker. The people who open it need neither.

## Choose what goes in

Everything in the station's folder goes in, also your flows and the [[guides/stations/draw-a-cad-part|CAD files]] of its 3D view. Left out are compiled files, caches, virtual environments, `.git` and other packages. To leave out more, name it in a file called `.paperboatignore` in the station's folder, one name or pattern a line:

```text
# not for others
measured/
draft*.psf
```

Packages that you added to Python or Julia aren't in the file either. Say in a README which ones the station needs.

## Give it away

Give the `.pst` file, and with it a flow that uses the station. A flow finds a package that lies in the same folder.

The other person opens the package with {menu}`File > Open file…`. A Python or Julia station then waits: *tank-0.1.0 is not started*. It is somebody else's program, so it starts only when they press **Start station**. A C++ station starts at once, because its compiled form reaches nothing outside its own folder. [[concepts/trust-and-starting-stations|Trust and starting stations]] explains the difference.

**New flow** then gives them the flow that the station begins with.

From then on the station is installed on their computer. The Launcher lists it on its Stations page, under Installed, and removes it with **Uninstall…**.

## Tips

- In a shared hub, guests can start a station that is written in C++ or exported from Articula, once its `.pst` file is in the hub. [[guides/share/work-in-a-shared-hub|Work in a shared hub]] says more.
- To pass on several stations, subsystems and examples together, with updates, [[guides/share/make-a-package|make a package]].

## Troubleshooting

| Problem | Cause and fix |
| --- | --- |
| *cannot pack: station verification failed* | The line below it says why, such as a file that is missing. |
| Packing a C++ station stops | Paperboat needs Podman or Docker to compile it. The terminal says what is missing. |
| On the other computer: *No module named 'numpy'* | The package isn't there. Add it with `paperboat addon add python-package numpy`. |
| `paperboat run tank` runs old code | From another folder, the name means the package that you opened once. Type the path of your folder, or uninstall the package in the Launcher. |

## See also

- **Topics:** [[guides/stations/check-a-station|Check a station]], [[guides/share/make-a-package|Make a package]]
- **Concepts:** [[concepts/trust-and-starting-stations|Trust and starting stations]]
- **Reference:** [[reference/formats|File formats]], [[reference/commands|Commands]]
