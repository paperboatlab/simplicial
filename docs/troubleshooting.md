# Troubleshooting

Find the symptom. Every message Simplicial shows is in [[reference/messages|Messages]].

## Simplicial stopped

**Cause:** The window's server or its station's server is gone, or another session took its place.

**Fix:** The window never carries on with another session's station. Press **Reload**. If the port is taken by another station, choose your station again.

## The station does not start

**Cause:** Its build or its start failed.

**Fix:** Press **Show log** on the wait screen, fix the cause and press **Retry**, or **Open without a station**.

## This station waits for you to start it

**Cause:** A source station changed since you last started it, or runs natively.

**Fix:** Press **Start station**, or {kbd}`Ctrl R`. See [[concepts/trust-and-starting-stations]].

## Python or Julia station does not start on a Mac

**Cause:** No container machine is running.

**Fix:** Start Podman or Colima, or run `paperboat runtime machine init`.

## A C++ station will not build

**Cause:** Podman or Docker is missing, or Paperboat is too old for this Simplicial.

**Fix:** Install and start Podman or Docker, or update Paperboat.

## A C++ station made with 0.x will not build

**Symptom:** `cmake configure failed:` or `cmake build failed:`, then this:

```text
CMake Error at CMakeLists.txt:13 (find_package):
  Could not find a configuration file for package "Paperboat" that is
  compatible with requested version "0.1".
```

**Cause:** The station's `CMakeLists.txt` asks for a 0.x engine SDK, and a 1.x SDK does not answer to that. The line number is your file's.

**Fix:** Change its line to `find_package(Paperboat 1.0 CONFIG REQUIRED)`, or export the station again from Articula. Then run `paperboat build <station> --clean`: the old build folder keeps the failed answer.

## A station with an FMU does not start

**Cause:** An FMU is native code, which a station's module cannot load.

**Fix:** Export it again: `articula export --from-pst <file>.pst`.

## A block is missing or shown as lost

**Cause:** The toolkit that has it is not installed, or too old.

**Fix:** [[guides/run/install-toolkits|Install the toolkit]] and restart the station.

## A toolkit fails to install

**Cause:** CMake or a C++ compiler is missing.

**Fix:** Run the command the message gives, then install again.

## A file setting is refused in the scratchpad

**Cause:** A WebAssembly toolkit's block reads only the open folder.

**Fix:** Open the folder that holds the file.

## A run is refused

**Cause:** A run setting is out of range, or the run has more than 10 million steps or output points.

**Fix:** Check [[reference/run-settings]].

## A run fails naming a loop

**Cause:** A loop of continuous blocks has no state in it.

**Fix:** Put a block with a state in the loop, such as an Integrator or a Unit delay.

## The Scope is empty

**Cause:** The run did not reach it, or nothing is wired.

**Fix:** Check the wire and run again.

## Save results is greyed

**Cause:** A run is going, nothing was run, or no folder is open.

**Fix:** Wait, run the flow, or open a folder.

## Save is refused

**Cause:** The file lies outside the open folder or hub.

**Fix:** Open that folder or hub first.

## The 3D view is blank

**Cause:** The browser or computer gives no hardware acceleration.

**Fix:** Turn on hardware acceleration or update the graphics driver. The Flow, the Board and runs still work.

## Make a package is greyed

**Cause:** No file is chosen in Show files.

**Fix:** Choose `.pss` files with {kbd}`Ctrl` or {kbd}`Shift` click.

## See also

- [[reference/messages]]
- [Messages of the Launcher](pb:paperboat/reference/messages/launcher)
