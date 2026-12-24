# A program built against the installed SDK gets the SDK's own IXWebSocket, patched (cmake/patch-ixwebsocket.cmake): ctest
# installs this build into a scratch prefix, and configures, builds and runs tests/sdk-websocket against it, with another
# copy of the library where CMake looks first.
foreach(var BUILD_DIR SOURCE_DIR CXX GENERATOR)
  if(NOT DEFINED ${var})
    message(FATAL_ERROR "sdk_websocket_test.cmake needs BUILD_DIR, SOURCE_DIR, CXX and GENERATOR")
  endif()
endforeach()

set(dir "${BUILD_DIR}/sdk-websocket-test")
file(REMOVE_RECURSE "${dir}")
file(WRITE "${dir}/other/lib/cmake/ixwebsocket/ixwebsocket-config.cmake"
  "message(FATAL_ERROR \"another IXWebSocket than the SDK's was taken\")\n")
set(config_args)
if(DEFINED CONFIG AND NOT CONFIG STREQUAL "")
  list(APPEND config_args --config "${CONFIG}")
endif()

# run(<what fails when it does> <command>...)
function(run what)
  execute_process(COMMAND ${ARGN} RESULT_VARIABLE code OUTPUT_VARIABLE out ERROR_VARIABLE err)
  if(NOT code EQUAL 0)
    message(FATAL_ERROR "${what} (${code}):\n${out}\n${err}")
  endif()
endfunction()

run("cmake --install failed" "${CMAKE_COMMAND}" --install "${BUILD_DIR}" --prefix "${dir}/sdk" ${config_args})
file(GLOB_RECURSE config "${dir}/sdk/PaperboatConfig.cmake")
if(NOT config)
  message(FATAL_ERROR "no PaperboatConfig.cmake under ${dir}/sdk")
endif()
list(GET config 0 config)
get_filename_component(config_dir "${config}" DIRECTORY)
run("a program that uses the SDK's IXWebSocket doesn't configure"
  "${CMAKE_COMMAND}" -S "${SOURCE_DIR}" -B "${dir}/build" -G "${GENERATOR}" "-DCMAKE_MAKE_PROGRAM=${MAKE_PROGRAM}"
  -DCMAKE_BUILD_TYPE=Debug "-DCMAKE_CXX_COMPILER=${CXX}" "-DPaperboat_DIR=${config_dir}" "-DCMAKE_PREFIX_PATH=${dir}/other")
run("a program that uses the SDK's IXWebSocket doesn't build" "${CMAKE_COMMAND}" --build "${dir}/build")
run("the SDK's IXWebSocket is not the patched one" "${dir}/build/sdk_websocket")
file(REMOVE_RECURSE "${dir}")  # a second copy of the SDK
