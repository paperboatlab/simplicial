# `simplicial new --cpp` and `simplicial build` as a person has them, with an installed SDK that says 1.0.0. A new station
# asks for its engine's major version and builds; one that asks for 0.1, as stations made before 1.0 do, is told which
# line to change, and builds once that is done. ctest installs this build into a prefix of its own outside the checkout,
# so the installed program takes the installed SDK and not this tree's sources.
foreach(var BUILD_DIR CXX MAJOR COMPATIBILITY ENGINE)
  if(NOT DEFINED ${var})
    message(FATAL_ERROR "sdk_new_station_test.cmake needs BUILD_DIR, CXX, MAJOR, COMPATIBILITY and ENGINE")
  endif()
endforeach()

set(tmp "$ENV{TMPDIR}")
if(tmp STREQUAL "")
  set(tmp /tmp)
endif()
string(RANDOM LENGTH 8 id)
set(dir "${tmp}/sdk-new-station-${id}")
set(config_args)
if(DEFINED CONFIG AND NOT CONFIG STREQUAL "")
  list(APPEND config_args --config "${CONFIG}")
endif()

function(fail why)
  file(REMOVE_RECURSE "${dir}")
  message(FATAL_ERROR "${why}")
endfunction()

execute_process(COMMAND "${CMAKE_COMMAND}" --install "${BUILD_DIR}" --prefix "${dir}/sdk" ${config_args}
  RESULT_VARIABLE code OUTPUT_QUIET ERROR_VARIABLE err)
if(NOT code EQUAL 0)
  fail("cmake --install failed (${code}):\n${err}")
endif()
file(GLOB_RECURSE config "${dir}/sdk/PaperboatConfig.cmake")
if(NOT config)
  fail("no PaperboatConfig.cmake under ${dir}/sdk")
endif()
get_filename_component(package "${config}" DIRECTORY)
include(CMakePackageConfigHelpers)
write_basic_package_version_file("${package}/PaperboatConfigVersion.cmake" VERSION 1.0.0 COMPATIBILITY ${COMPATIBILITY})

unset(ENV{PAPERBOAT_ROOT})  # it would name a checkout
set(ENV{PAPERBOAT_HOME} "${dir}/home")  # where the station's build goes
set(ENV{CXX} "${CXX}")
set(engine "${dir}/sdk/bin/${ENGINE}")
execute_process(COMMAND "${engine}" new tank --cpp --dir "${dir}/tank" RESULT_VARIABLE code OUTPUT_VARIABLE out ERROR_VARIABLE err)
if(NOT code EQUAL 0)
  fail("simplicial new failed (${code}):\n${out}\n${err}")
endif()
set(lists "${dir}/tank/CMakeLists.txt")
file(READ "${lists}" written)
set(asks "find_package(Paperboat ${MAJOR}.0 CONFIG REQUIRED)")
string(FIND "${written}" "${asks}" at)
if(at EQUAL -1)
  fail("the new station doesn't ask for its engine's major version (${asks}):\n${written}")
endif()

# build(<code variable> <output variable>)
macro(build code_var out_var)
  execute_process(COMMAND "${engine}" build "${dir}/tank" RESULT_VARIABLE ${code_var} OUTPUT_VARIABLE ${out_var}
    ERROR_VARIABLE build_err)
  string(APPEND ${out_var} "${build_err}")
endmacro()

string(REPLACE "${asks}" "find_package(Paperboat 0.1 CONFIG REQUIRED)" old "${written}")
file(WRITE "${lists}" "${old}")
build(code out)
string(FIND "${out}" "CMakeLists.txt:13 asks for find_package(Paperboat 0.1), and this SDK is 1.0.0: change 0.1 to 1.0 there" at)
if(code EQUAL 0 OR at EQUAL -1)
  fail("a station that asks for 0.1 wasn't told what to change (${code}):\n${out}")
endif()

# as a 1.0.0 engine writes it, and as the message says: without --clean, after a configure that failed
string(REPLACE "${asks}" "find_package(Paperboat 1.0 CONFIG REQUIRED)" new "${written}")
file(WRITE "${lists}" "${new}")
build(code out)
if(NOT code EQUAL 0)
  fail("the station doesn't build against a 1.0.0 SDK (${code}):\n${out}")
endif()
file(REMOVE_RECURSE "${dir}")
