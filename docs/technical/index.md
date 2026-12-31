# Inside Simplicial

How Simplicial is built, for people who work on it or write toolkits for it.

Simplicial has two halves. The *engine*, in C++, loads stations, computes runs and writes results. The *page*, in TypeScript, draws the canvas, the Board and the scene. They talk over a WebSocket in messages that one schema defines, and a small server gives the page its files. Start with the architecture, then read the page about the part you change.

```toctree hidden
[[technical/architecture]]
[[technical/station-modules]]
[[technical/toolkit-plugins]]
[[technical/boards]]
[[technical/results-and-servers]]
[[technical/page-server]]
[[technical/development]]
```

- [[technical/architecture|Architecture]]: what runs where, and why
- [[technical/station-modules|Station modules]]: how a C++ station becomes a WebAssembly module
- [[technical/toolkit-plugins|Toolkit plugins]]: how the blocks of a toolkit reach a station, and one plugin for every system
- [[technical/boards|Add a board]]: what a board's package holds, and how to test it
- [[technical/results-and-servers|Results, servers and help ids]]: how results are written, and how F1 finds a page
- [[technical/page-server|Page server]]: what the page may ask of its server
- [[technical/development|Work on the code]]: build, test and send a change

## Related information

- [[reference/cpp-api|C++ API]]: what a station's code sees of the engine
- [Develop for Paperboat](pb:paperboat/develop/index): packages, results and the parts all apps share
