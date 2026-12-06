# paperboat_bench (#258, E1): the engine's benchmark fixtures (README.md), run through the run core alone, so the
# same program builds natively and for WebAssembly (CMakePresets.json's "wasm-tests"). scripts/bench.sh times both.
add_executable(paperboat_bench
  bench.cpp
  stations/MotorMSDLumped/domain/motor_msd_lumped.cpp
  stations/MotorMSDPID/domain/motor_msdpid.cpp)
target_include_directories(paperboat_bench PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(paperboat_bench PRIVATE paperboat::run paperboat_warnings)

# The fixtures' results, bit for bit: a change that should leave the numbers alone (the fast path, E1) keeps
# these digests; one that changes them on purpose rewrites them (paperboat_bench <dir> --write <file>) and says why.
# WebAssembly gives the same bits on every platform: identity.txt. Natively the bits depend on the platform's maths
# library and compiler until W4 (#257) pins them, so the native digests are Linux x86_64's (CI's) and checked there.
if(PAPERBOAT_BUILD_TESTS)
  if(CMAKE_SYSTEM_NAME STREQUAL "WASI")
    set(_pb_identity identity.txt)
  elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64)$")
    set(_pb_identity identity-linux-x86_64.txt)
  endif()
  if(_pb_identity)
    add_test(NAME bench_identity
      COMMAND paperboat_bench ${CMAKE_CURRENT_SOURCE_DIR} --check ${CMAKE_CURRENT_SOURCE_DIR}/${_pb_identity})
  endif()
endif()
