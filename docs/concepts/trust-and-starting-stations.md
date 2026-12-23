# Starting stations

A station folder holds code that runs on your computer. So opening a flow starts a source station only if it is unchanged since you last started it here. Otherwise the window says the station waits for you: press **Start station**, also on the run controls, or **Open without a station**. {kbd}`Ctrl R` starts it too. A station that runs natively always waits.

A `.pst` that runs from its WebAssembly module starts by itself, and so do Paperboat's examples.

In a shared hub only the host can start a station, and only packaged stations start.

In practice: after you edit a station's code, expect to start it yourself once.

## See also

- [[guides/organise/open-a-flow-on-its-station]]
- [[guides/share/work-in-a-shared-hub]]
