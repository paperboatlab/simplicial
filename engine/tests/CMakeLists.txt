# The tests run Values blocks on purpose (deprecated, removed at 1.0, #258): no deprecation warning for them.
add_compile_definitions(PAPERBOAT_ALLOW_VALUES_BLOCKS)

# The run core's tests (#255): the test files that need only paperboat::run (the run, its blocks, the solvers),
# with no host, process, socket or thread. Natively they are a ctest each; a WebAssembly build (PAPERBOAT_CORE_ONLY
# with PAPERBOAT_BUILD_TESTS, CMakePresets.json's "wasm-tests") runs the same binary under Wasmtime
# (CMAKE_CROSSCOMPILING_EMULATOR), the test data mapped in at its own path.
if(NOT WIN32)  # Windows builds its own few below
add_executable(paperboat_core_tests
  solve_test.cpp
  limited_integrator_test.cpp
  interactive_test.cpp
  continuous_solver_test.cpp
  sample_once_test.cpp
  sample_offset_test.cpp
  late_run_test.cpp
  forward_integrator_test.cpp
  step_test.cpp
  station_test.cpp
  moved_blocks_test.cpp
  events_test.cpp
  chatter_test.cpp
  monitor_test.cpp
  variables_test.cpp
  connection_test.cpp
  block_wires_test.cpp
  toolkit_phase1_test.cpp
  math_signal_test.cpp
  matrix_test.cpp
  vector_test.cpp
  vector_states_test.cpp
  run_steps_test.cpp
  step_end_test.cpp
  model_outputs_test.cpp
  list_test.cpp
  letters_test.cpp
  nan_test.cpp
  sample_test.cpp
  speaker_test.cpp
  system_test.cpp
  run_data_test.cpp
  series_shared_test.cpp
  from_series_test.cpp
  outputs_shape_test.cpp
  numeric_block_test.cpp
  numeric_model_test.cpp
  number_input_test.cpp
  every_block_test.cpp
  pid_flows_test.cpp
  pid_external_gains_test.cpp
  station_pins_test.cpp
)
target_link_libraries(paperboat_core_tests PRIVATE paperboat::run Catch2::Catch2WithMain paperboat_warnings)
target_compile_definitions(paperboat_core_tests PRIVATE PAPERBOAT_TEST_DATA="${CMAKE_CURRENT_SOURCE_DIR}/data" BOOST_MATH_STANDALONE=1)
# math_signal_test holds the math blocks to what Boost.Math gives in double
target_include_directories(paperboat_core_tests SYSTEM PRIVATE ${boost_math_SOURCE_DIR}/include)
if(CMAKE_SYSTEM_NAME STREQUAL "WASI")  # Catch2's main(argc, argv) is __main_argc_argv there, in an archive nothing pulls
  target_link_options(paperboat_core_tests PRIVATE -Wl,--undefined=__main_argc_argv)
endif()
# The toolkit plugin ABI's module side (simplicial#412), with the test toolkit as its plugin; here and as WebAssembly.
# The module side is compiled in with its imports as function pointers (PB_PLUGIN_TEST_HOST), so the test is their host.
add_executable(paperboat_plugin_module_tests plugin_module_test.cpp plugins/abi.cpp ../toolkit/src/plugin_module.cpp)
target_compile_definitions(paperboat_plugin_module_tests PRIVATE PB_PLUGIN_TEST_HOST=1)
target_link_libraries(paperboat_plugin_module_tests PRIVATE paperboat::toolkit Catch2::Catch2WithMain paperboat_warnings)
if(CMAKE_SYSTEM_NAME STREQUAL "WASI")
  target_link_options(paperboat_plugin_module_tests PRIVATE -Wl,--undefined=__main_argc_argv)
  # the test toolkit as a plugin module, abitest.plugin.wasm: Wasmtime instantiates it (its paperboat_plugin imports
  # trap, unused here) and calls its ABI's version and its catalog, which answer 1 and PB_PLUGIN_OK
  paperboat_add_toolkit_plugin(paperboat_abitest_plugin NAME abitest SOURCES plugins/abi.cpp)
  list(GET CMAKE_CROSSCOMPILING_EMULATOR 0 _pb_wasmtime)
  foreach(_call abi:1 catalog:0)
    string(REPLACE ":" ";" _call "${_call}")
    list(GET _call 0 _fn)
    list(GET _call 1 _answer)
    add_test(NAME abitest_plugin_wasm_${_fn}
             COMMAND "${_pb_wasmtime}" run -W exceptions=y -W unknown-imports-trap=y --invoke pb_plugin_${_fn}
                     $<TARGET_FILE:paperboat_abitest_plugin>)
    set_tests_properties(abitest_plugin_wasm_${_fn} PROPERTIES PASS_REGULAR_EXPRESSION "(^|\n)${_answer}\n")  # after Wasmtime's --invoke warning
  endforeach()
endif()
# A flow written as a program (codegen/codegen.hpp), built with this computer's compiler and run: not in a WASI build.
if(NOT CMAKE_SYSTEM_NAME STREQUAL "WASI")
  add_executable(paperboat_codegen_tests codegen_test.cpp)
  target_link_libraries(paperboat_codegen_tests PRIVATE paperboat::codegen Catch2::Catch2WithMain paperboat_warnings)
  target_compile_definitions(paperboat_codegen_tests
    PRIVATE PAPERBOAT_CXX="${CMAKE_CXX_COMPILER}" PAPERBOAT_CODEGEN_DIR="${CMAKE_CURRENT_SOURCE_DIR}/codegen"
            PAPERBOAT_PROGRAM_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../codegen/program")
  # The pin blocks: on their stand-ins, and written and built for a board's package (PAPERBOAT_TEST_BOARD, or the made-up
  # board in boards/rover; docs/technical/boards.md). Its programs are built and run by POSIX's shell.
  if(TARGET paperboat_boards)
    add_executable(paperboat_pins_tests pins_blocks_test.cpp $<$<NOT:$<BOOL:${WIN32}>>:pins_code_test.cpp>)
    target_link_libraries(paperboat_pins_tests
      PRIVATE paperboat::codegen paperboat::boards Catch2::Catch2WithMain paperboat_warnings)
    target_compile_definitions(paperboat_pins_tests
      PRIVATE PAPERBOAT_CXX="${CMAKE_CXX_COMPILER}" PAPERBOAT_AR="${CMAKE_AR}" PINS_TESTS_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
              PAPERBOAT_PROGRAM_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../codegen/program")
  endif()
endif()
# The programs without sandbox_guard.cpp give a run made directly folders of its own. WebAssembly's reach no host.
if(NOT CMAKE_SYSTEM_NAME STREQUAL "WASI")
  foreach(program paperboat_core_tests paperboat_codegen_tests paperboat_pins_tests paperboat_plugin_module_tests)
    if(TARGET ${program})
      target_sources(${program} PRIVATE own_folders.cpp)
    endif()
  endforeach()
endif()
if(PAPERBOAT_CORE_ONLY)
  if(TARGET paperboat_codegen_tests)
    add_test(NAME paperboat_codegen_tests COMMAND paperboat_codegen_tests --reporter compact)
  endif()
  add_test(NAME paperboat_plugin_module_tests COMMAND paperboat_plugin_module_tests --reporter compact)
  # One ctest for the whole binary: discovering the cases would run the emulator at build time. The compact
  # reporter names a failed case on one line, readable in CI's log at a glance.
  add_test(NAME paperboat_core_tests COMMAND paperboat_core_tests --reporter compact)
  return()
endif()
include(Catch)
catch_discover_tests(paperboat_core_tests)
catch_discover_tests(paperboat_codegen_tests)
if(TARGET paperboat_pins_tests)
  catch_discover_tests(paperboat_pins_tests)
endif()
catch_discover_tests(paperboat_plugin_module_tests)
endif()

# An install tree carries no optional toolkit (pb#297): the release guard, runnable with ctest.
# scripts/check_bundle.py reads TOML with tomllib, which Python has from 3.11 (a Mac's python3 can be 3.9): look for one
# that is new enough, and say so when none is there.
if(NOT PAPERBOAT_TEST_PYTHON)
  find_package(Python3 3.11 QUIET COMPONENTS Interpreter)
  if(Python3_FOUND)
    set(PAPERBOAT_TEST_PYTHON "${Python3_EXECUTABLE}")
  endif()
endif()
if(PAPERBOAT_TEST_PYTHON)
  add_test(NAME bundle_no_optional_toolkits
    COMMAND ${CMAKE_COMMAND}
      -DBUILD_DIR=${CMAKE_BINARY_DIR}
      -DROOT=${CMAKE_CURRENT_SOURCE_DIR}/../..
      -DPYTHON=${PAPERBOAT_TEST_PYTHON}
      -DCONFIG=$<CONFIG>
      -P ${CMAKE_CURRENT_SOURCE_DIR}/bundle_test.cmake)
  set_tests_properties(bundle_no_optional_toolkits PROPERTIES LABELS bundle)
else()
  message(STATUS "no Python 3.11 or newer (tomllib): the install-tree bundle check is off")
endif()

# The run core reaches no host header (#255): paperboat_run's, paperboat_toolkit's and paperboat_solvers' sources
# and the run's headers, and the same of paperboat_codegen, which needs no host either.
file(GLOB core_boundary_files "${CMAKE_CURRENT_SOURCE_DIR}/../toolkit/include/paperboat/toolkit/*.hpp")
list(FILTER core_boundary_files EXCLUDE REGEX "/(installer|platform|self|update|plugin)\\.hpp$")
# Keep in step with paperboat_run's headers and scripts/nan_lint.py's CORE_RUN_HEADERS.
foreach(header IN ITEMS run graph executor station cache sample system)
  list(APPEND core_boundary_files "${CMAKE_CURRENT_SOURCE_DIR}/../core/include/paperboat/core/${header}.hpp")
endforeach()
list(APPEND core_boundary_files "${CMAKE_CURRENT_SOURCE_DIR}/../core/include/paperboat/system.h")  # the station ABI
list(APPEND core_boundary_files "${CMAKE_CURRENT_SOURCE_DIR}/../codegen/include/paperboat/codegen/codegen.hpp")
list(APPEND core_boundary_files "${CMAKE_CURRENT_SOURCE_DIR}/../core/src/station_module.cpp")  # a module's entry (WASI only)
foreach(target IN ITEMS paperboat_run paperboat_codegen paperboat_toolkit paperboat_solvers)
  get_target_property(target_sources ${target} SOURCES)
  get_target_property(target_dir ${target} SOURCE_DIR)
  foreach(source IN LISTS target_sources)
    cmake_path(ABSOLUTE_PATH source BASE_DIRECTORY "${target_dir}")
    list(APPEND core_boundary_files "${source}")
  endforeach()
endforeach()
list(JOIN core_boundary_files "|" core_boundary_files)
add_test(NAME run_core_reaches_no_host
  COMMAND ${CMAKE_COMMAND} "-DFILES=${core_boundary_files}" -P ${CMAKE_CURRENT_SOURCE_DIR}/core_boundary_test.cmake)

# The release tarball's folder (scripts/pack.sh) opens a flow on its scratchpad (#92).
if(UNIX)
  # scripts/build_wasm.sh with an absolute BUILD_DIR, and a relative one (#305): a stand-in cmake, nothing built
  add_test(NAME build_wasm_takes_any_build_dir COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/build_wasm_dir_test.sh)
  # the pinned toolchain's scripts, after an unpack that was cut off: stand-in curl and tar, nothing downloaded
  add_test(NAME toolchain_unpacks_again COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/toolchain_unpack_test.sh)
  add_test(NAME release_opens_on_scratchpad COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/release_test.sh ${CMAKE_BINARY_DIR})
endif()

# Windows builds only the process-layer and solver tests; the rest of the suite uses POSIX (setenv, sh, /tmp).
if(WIN32)
  add_executable(paperboat_process_tests process_test.cpp)
  target_link_libraries(paperboat_process_tests PRIVATE paperboat::core Catch2::Catch2WithMain paperboat_warnings)
  add_executable(paperboat_solve_tests solve_test.cpp)  # MSVC with SUNDIALS' cvode and ida too
  target_link_libraries(paperboat_solve_tests PRIVATE paperboat::toolkit Catch2::Catch2WithMain paperboat_warnings)
  include(Catch)
  catch_discover_tests(paperboat_process_tests)
  catch_discover_tests(paperboat_solve_tests)
  return()
endif()

add_executable(paperboat_tests
  sandbox_guard.cpp
  descriptor_test.cpp
  toolkit_install_test.cpp
  core_test.cpp
  analysis_test.cpp
  pid_tuning_test.cpp
  measuring_test.cpp
  page_test.cpp
  record_test.cpp
  results_test.cpp
  to_series_test.cpp
  cache_test.cpp
  speed_test.cpp
  flow_type_test.cpp
  cli_test.cpp
  update_test.cpp
  self_test.cpp
  process_test.cpp
  hubs_test.cpp
  by_itself_test.cpp
  workspace_test.cpp
  examples_test.cpp
  remote_test.cpp
  server_test.cpp
  mesh_files_test.cpp
  shared_station_test.cpp
  shared_runs_test.cpp
  streamed_answer_test.cpp
  local_only_test.cpp
  shared_guest_test.cpp
  subsystems_test.cpp
  target_test.cpp
  board_build_test.cpp
  board_access_test.cpp
  board_link_test.cpp
  board_session_test.cpp
)
target_link_libraries(paperboat_tests
  PRIVATE paperboat::toolkit paperboat::core paperboat::board_run paperboat::pbr nlohmann_json::nlohmann_json
          tomlplusplus::tomlplusplus Catch2::Catch2WithMain paperboat_warnings)
# server_test's sockets: ixwebsocket's headers only, its code is core's (linking it again doubled its globals)
target_include_directories(paperboat_tests PRIVATE $<TARGET_PROPERTY:ixwebsocket,INTERFACE_INCLUDE_DIRECTORIES>)
target_link_libraries(paperboat_tests PRIVATE paperboat::session)  # what_runs.hpp
# The scratchpad is a standalone-engine target (engine/CMakeLists.txt); test it where it exists.
if(TARGET paperboat_scratchpad)
  target_sources(paperboat_tests PRIVATE scratchpad_test.cpp)
  target_link_libraries(paperboat_tests PRIVATE paperboat_scratchpad)
endif()
if(TARGET paperboat_toolkit_optimization)
  target_sources(paperboat_tests PRIVATE optimization_test.cpp)
  target_link_libraries(paperboat_tests PRIVATE paperboat::toolkit_optimization)
  target_compile_definitions(paperboat_tests PRIVATE PAPERBOAT_HAS_OPTIMIZATION)
endif()
if(TARGET paperboat_toolkit_opencv)
  target_sources(paperboat_tests PRIVATE opencv_test.cpp)
  target_link_libraries(paperboat_tests PRIVATE paperboat::toolkit_opencv)
  target_compile_definitions(paperboat_tests PRIVATE PAPERBOAT_HAS_OPENCV)
endif()
target_compile_definitions(paperboat_tests
  PRIVATE PAPERBOAT_TEST_DATA="${CMAKE_CURRENT_SOURCE_DIR}/data" PAPERBOAT_BENCH_RESULTS="${CMAKE_CURRENT_SOURCE_DIR}/../bench/results"
          SIMPLICIAL_SANDBOX="${CMAKE_CURRENT_SOURCE_DIR}/../../scripts/sandbox.sh"
          PAPERBOAT_STAND_IN_STATION="${CMAKE_CURRENT_SOURCE_DIR}/stand_in_station.py")
# The e2e tests' solver station (web/e2e): a spring Model on a Scope, the rig's.
add_executable(paperboat_solver_station solver-station/main.cpp)
target_link_libraries(paperboat_solver_station PRIVATE paperboat::toolkit paperboat::core paperboat_warnings)
target_include_directories(paperboat_solver_station PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(paperboat_solver_station
  PRIVATE PAPERBOAT_DESCRIPTOR="${CMAKE_CURRENT_SOURCE_DIR}/solver-station/descriptor.toml" PAPERBOAT_TEST_DATA="${CMAKE_CURRENT_SOURCE_DIR}/data")
# The station module's test station (#256), here as the native program its source also is: its starter runs headless.
# Its C file is C, not C++ (#346): the module compiles it as C, and so does this.
enable_language(C)
add_executable(paperboat_module_station
  module-station/main.cpp
  module-station/domain/probe.cpp
  module-station/domain/tank.cpp
  module-station/domain/feedthrough.c
)
target_link_libraries(paperboat_module_station PRIVATE paperboat::core paperboat_warnings)
target_include_directories(paperboat_module_station PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/module-station)
target_compile_definitions(paperboat_module_station PRIVATE PAPERBOAT_DESCRIPTOR="${CMAKE_CURRENT_SOURCE_DIR}/module-station/descriptor.toml")
add_test(NAME module_station_runs_natively COMMAND paperboat_module_station --run)
# A station whose object prints to stdout while it runs, as an FMU's runtime does (#254).
add_executable(paperboat_chatty_station chatty-station/main.cpp)
target_link_libraries(paperboat_chatty_station PRIVATE paperboat::toolkit paperboat::core paperboat_warnings)
add_dependencies(paperboat_tests paperboat_chatty_station)
# shared_station_test runs the solver station as a shared hub's: a process of its own.
add_dependencies(paperboat_tests paperboat_solver_station)
target_compile_definitions(paperboat_tests PRIVATE PAPERBOAT_SOLVER_STATION="$<TARGET_FILE:paperboat_solver_station>")
target_compile_definitions(paperboat_tests PRIVATE PAPERBOAT_TEST_CHATTY_STATION="$<TARGET_FILE:paperboat_chatty_station>")
# The desktop package-replacement e2e's station (web/e2e/desktopPackageReplacement.test.ts): x' = u - k x, run as the station
# host of a .pst (--module, --descriptor, --port), so the e2e starts a package through the real `start` with a station built here.
add_executable(paperboat_replacement_station replacement-station/main.cpp)
target_link_libraries(paperboat_replacement_station PRIVATE paperboat::toolkit paperboat::core paperboat_warnings)
target_compile_definitions(paperboat_replacement_station
  PRIVATE PAPERBOAT_DESCRIPTOR="${CMAKE_CURRENT_SOURCE_DIR}/replacement-station/descriptor.toml")
# Toolkit plugins (pb#352): two tiny ones, one built for another paperboat.
if(PAPERBOAT_SHARED_LIBS)
  foreach(plugin good bad)
    set(plugin_name plugintest)
    if(plugin STREQUAL "bad")
      set(plugin_name badabi)
    endif()
    add_library(paperboat_plugin_${plugin_name} SHARED plugins/${plugin}.cpp)
    target_link_libraries(paperboat_plugin_${plugin_name} PRIVATE paperboat::toolkit)
    set_target_properties(paperboat_plugin_${plugin_name} PROPERTIES
      LIBRARY_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/plugins/${plugin}"
      RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/plugins/${plugin}")
    add_dependencies(paperboat_tests paperboat_plugin_${plugin_name})
  endforeach()
  # the scratchpad e2e's installed toolkit (web/e2e/solver.test.ts: PAPERBOAT_TOOLKIT_PATH), kept out of plugins/ (plugin_test counts those)
  add_library(paperboat_plugin_continuoustest SHARED plugins/continuous.cpp)
  target_link_libraries(paperboat_plugin_continuoustest PRIVATE paperboat::toolkit)
  set_target_properties(paperboat_plugin_continuoustest PROPERTIES
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/e2e-toolkits/continuoustest"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/e2e-toolkits/continuoustest")
  add_dependencies(paperboat_tests paperboat_plugin_continuoustest)
  target_sources(paperboat_tests PRIVATE plugin_test.cpp)
  target_compile_definitions(paperboat_tests PRIVATE PAPERBOAT_TEST_PLUGINS="${CMAKE_CURRENT_BINARY_DIR}/plugins")
endif()
# `paperboat new` (tools/new_station.cpp): only when the tools are built.
if(TARGET simplicial_new)
  target_sources(paperboat_tests PRIVATE new_test.cpp)
  target_link_libraries(paperboat_tests PRIVATE simplicial_new)
endif()
if(TARGET simplicial-engine)
  target_compile_definitions(paperboat_tests PRIVATE PAPERBOAT_TEST_CLI="$<TARGET_FILE:simplicial-engine>")
endif()

# local_only_test loads it into the page server it stops: a signal handler that allocates ends the server (#190)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  add_library(paperboat_signal_guard SHARED signal_guard.c)
  target_link_libraries(paperboat_signal_guard PRIVATE ${CMAKE_DL_LIBS})
  add_dependencies(paperboat_tests paperboat_signal_guard)
  target_compile_definitions(paperboat_tests PRIVATE PAPERBOAT_SIGNAL_GUARD="$<TARGET_FILE:paperboat_signal_guard>")
endif()

# the signal test's own process: signals sent across the start of the paperboat it asks (paperboat#256)
add_executable(toolkit_signal_probe toolkit_signal_probe.cpp)
target_link_libraries(toolkit_signal_probe PRIVATE paperboat::toolkit_host paperboat_warnings)
target_compile_definitions(paperboat_tests PRIVATE PAPERBOAT_TEST_SIGNAL_PROBE="$<TARGET_FILE:toolkit_signal_probe>")
add_dependencies(paperboat_tests toolkit_signal_probe)

include(Catch)
catch_discover_tests(paperboat_tests)

# Whose connection a server here has: the two programs of the engine's that serve, asked by a second user.
if(TARGET simplicial-engine AND TARGET paperboat-scratchpad)
  add_executable(paperboat_user_tests sandbox_guard.cpp own_user_test.cpp)
  target_link_libraries(paperboat_user_tests PRIVATE Catch2::Catch2WithMain paperboat_warnings)
  target_compile_definitions(paperboat_user_tests
    PRIVATE SIMPLICIAL_SANDBOX="${CMAKE_CURRENT_SOURCE_DIR}/../../scripts/sandbox.sh"
            PAPERBOAT_TEST_CLI="$<TARGET_FILE:simplicial-engine>" PAPERBOAT_TEST_STATION="$<TARGET_FILE:paperboat-scratchpad>")
  add_dependencies(paperboat_user_tests simplicial-engine paperboat-scratchpad)
  catch_discover_tests(paperboat_user_tests PROPERTIES LABELS second-user)
endif()

# WebAssembly toolkit plugins loaded and run by the engine (simplicial#412): the test toolkit as abitest.plugin.wasm
# (the WebAssembly build's, in PAPERBOAT_TEST_WASM_PLUGINS), against the same toolkit compiled in natively under another
# name. Its cases skip without Wasmtime (PAPERBOAT_WASMTIME) or without the module (scripts/test_wasm_plugins.sh has both).
set(PAPERBOAT_TEST_WASM_PLUGINS "" CACHE PATH "A folder with abitest.plugin.wasm, for paperboat_wasm_plugin_tests")
add_executable(paperboat_wasm_plugin_tests wasm_plugin_test.cpp plugins/abi_native.cpp own_folders.cpp)
target_compile_definitions(paperboat_wasm_plugin_tests PRIVATE PAPERBOAT_TEST_WASM_PLUGINS="${PAPERBOAT_TEST_WASM_PLUGINS}")
target_link_libraries(paperboat_wasm_plugin_tests PRIVATE paperboat::core paperboat::codegen paperboat::pbr tomlplusplus::tomlplusplus Catch2::Catch2WithMain paperboat_warnings)
if(PAPERBOAT_WASMTIME)  # the hostile modules' cases build their WAT with Wasmtime's wat2wasm
  target_compile_definitions(paperboat_wasm_plugin_tests PRIVATE PAPERBOAT_HAS_WASMTIME)
  target_include_directories(paperboat_wasm_plugin_tests SYSTEM PRIVATE "${PAPERBOAT_WASMTIME}/include")
endif()
catch_discover_tests(paperboat_wasm_plugin_tests)

# The installed SDK's version rule: a 0.1 station configures against a newer 0.x SDK (sdk_version_test.cmake).
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/../CMakeLists.txt" _pb_version_rule REGEX "PaperboatConfigVersion.cmake COMPATIBILITY")
string(REGEX REPLACE ".*COMPATIBILITY ([A-Za-z]+).*" "\\1" _pb_version_rule "${_pb_version_rule}")
add_test(NAME sdk_version_accepts_older_0x
  COMMAND ${CMAKE_COMMAND} "-DCOMPATIBILITY=${_pb_version_rule}" "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/sdk-version-test"
          -P ${CMAKE_CURRENT_SOURCE_DIR}/sdk_version_test.cmake)

# A program built against the installed SDK gets the SDK's own IXWebSocket, headers and library, with its patch.
add_test(NAME sdk_websocket
  COMMAND ${CMAKE_COMMAND} -DBUILD_DIR=${CMAKE_BINARY_DIR} -DSOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}/sdk-websocket
          -DCXX=${CMAKE_CXX_COMPILER} "-DGENERATOR=${CMAKE_GENERATOR}" -DMAKE_PROGRAM=${CMAKE_MAKE_PROGRAM} -DCONFIG=$<CONFIG>
          -P ${CMAKE_CURRENT_SOURCE_DIR}/sdk_websocket_test.cmake)

# A new station builds against an SDK that says 1.0.0, and one made before 1.0 is told what to change (#811).
if(TARGET simplicial-engine)
  add_test(NAME sdk_new_station
    COMMAND ${CMAKE_COMMAND} -DBUILD_DIR=${CMAKE_BINARY_DIR} -DCXX=${CMAKE_CXX_COMPILER} -DMAJOR=${PROJECT_VERSION_MAJOR}
            -DCOMPATIBILITY=${_pb_version_rule} -DENGINE=$<TARGET_FILE_NAME:simplicial-engine> -DCONFIG=$<CONFIG>
            -P ${CMAKE_CURRENT_SOURCE_DIR}/sdk_new_station_test.cmake)
endif()

# The Values deprecation reaches a station built against the installed SDK (#329): its warning is at the station's line.
add_test(NAME sdk_station_values_deprecation
  COMMAND ${CMAKE_COMMAND} -DBUILD_DIR=${CMAKE_BINARY_DIR} -DSOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}/deprecation-station
          -DCXX=${CMAKE_CXX_COMPILER} "-DGENERATOR=${CMAKE_GENERATOR}" -DMAKE_PROGRAM=${CMAKE_MAKE_PROGRAM} -DCONFIG=$<CONFIG>
          -P ${CMAKE_CURRENT_SOURCE_DIR}/sdk_deprecation_test.cmake)

# The tests that run a station are no Catch2 program, so nothing of theirs can move folders: ctest gives them their own,
# or a run outside a sandbox would use yours. The runtime folder is a short one: a socket's path has about 100 characters.
string(MD5 _pb_own "${CMAKE_BINARY_DIR}")
string(SUBSTRING "${_pb_own}" 0 8 _pb_own)
set(_pb_home "${CMAKE_CURRENT_BINARY_DIR}/own-folders")
foreach(test IN ITEMS module_station_runs_natively sdk_new_station)
  if(TEST ${test})
    set_tests_properties(${test} PROPERTIES ENVIRONMENT
      "HOME=${_pb_home}/home;PAPERBOAT_HOME=${_pb_home}/paperboat;PAPERBOAT_RUNTIME_DIR=/tmp/pb-ctest-${_pb_own}/paperboat;XDG_RUNTIME_DIR=/tmp/pb-ctest-${_pb_own}")
  endif()
endforeach()

