# Write a station in Julia

Use this when your blocks are easiest to write in Julia.

1. Run `paperboat new demo --julia`.
2. Write a struct in `station.jl`.
3. Register it with a type name and a definition.
4. Use that type in `descriptor.toml`.
5. Add the packages you need: `paperboat package add julia ControlSystems`.
6. Run `paperboat run demo`.

The block is in the palette, and the Console shows what your code logs.

## A block

```julia
struct Scale
    gain::Float64
end
Scale(; gain = 2.0) = Scale(gain)
step(b::Scale, ctx, inputs) = Dict("y" => b.gain * get(inputs, "u", 0.0))

PaperboatRuntime.register("scale", Scale; definition = Dict(
    "label" => "Scale", "inputs" => ["u"], "outputs" => ["y"], "params" => [("gain", 2.0)]))
```

Stopping the station ends its runtime, so the next start loads edited code.

## Variations

- The file `include`s the station's other files.
- The code runs in a `julia@1.11` runtime, in a container (Podman, then Docker) with no network and a read-only root. With no container backend it runs as a process on your computer.
- On a Mac the code runs in containers. Podman and Colima are tested. Docker Desktop is not.

## If it doesn't work

- An error in your code fails the run with its message and the block's id. The traceback is in the station's output, and the station keeps going.
- `print` goes to the runtime's log: `paperboat runtime logs <instance>`.
- On a Mac, if no container starts, run `paperboat runtime machine init`.

## See also

- [[reference/python-julia-api]]
- [[reference/station-files]]
- [[guides/stations/check-a-station]]
