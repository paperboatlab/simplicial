# paperboat_add_station_module(<target> SOURCES <file>... [INCLUDE_DIRS <dir>...] [TOOLKITS <library>...])
#
# A station module (#256): the station's own C++ (its main.cpp and domain code, unchanged) linked with the run
# core, the built-in toolkits, any TOOLKITS (static WebAssembly libraries) and the module's entry, as a WASI
# reactor named station.wasm that exports the station ABI (paperboat/system.h) and imports only WASI and
# paperboat_host.input. A WebAssembly build only (the engine's WASI build defines this function).
function(paperboat_add_station_module target)
  cmake_parse_arguments(PARSE_ARGV 1 arg "" "" "SOURCES;INCLUDE_DIRS;TOOLKITS")
  if(NOT arg_SOURCES)
    message(FATAL_ERROR "paperboat_add_station_module(${target}): no SOURCES")
  endif()
  add_executable(${target} ${arg_SOURCES} $<TARGET_OBJECTS:paperboat_station_entry>)
  target_include_directories(${target} PRIVATE ${arg_INCLUDE_DIRS})
  # A station's main() names its descriptor; in a module the host hands its text in instead (pb_open).
  target_compile_definitions(${target} PRIVATE PAPERBOAT_DESCRIPTOR="descriptor.toml" PAPERBOAT_STATION_MODULE=1)
  target_link_libraries(${target} PRIVATE paperboat::run paperboat_wasm_options ${arg_TOOLKITS})
  # A reactor: no _start, the host calls _initialize, then the ABI. pb_abi pulls the ABI's object in; no debug
  # sections (a .pst carries the module).
  target_link_options(${target} PRIVATE -mexec-model=reactor -Wl,--undefined=pb_abi -Wl,--strip-debug)
  set_target_properties(${target} PROPERTIES OUTPUT_NAME station SUFFIX .wasm)
endfunction()
