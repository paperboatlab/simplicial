# engine/board_run: a page's target.*. The flow is written as a program (codegen.cpp, in the run core) and given to
# boards/: the only place where the two meet. A program that serves pages links it and calls use_boards().

# What a board's program includes of Simplicial's, embedded so that the engine writes it beside the program.
file(READ ../core/program/simplicial_math.h PAPERBOAT_SIMPLICIAL_MATH)
configure_file(../core/src/simplicial_math_h.cpp.in ${CMAKE_CURRENT_BINARY_DIR}/simplicial_math_h.cpp @ONLY)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ../core/program/simplicial_math.h)

add_library(paperboat_board_run ${PAPERBOAT_LIB_TYPE} src/board_session.cpp
            ${CMAKE_CURRENT_BINARY_DIR}/simplicial_math_h.cpp)
add_library(paperboat::board_run ALIAS paperboat_board_run)
target_include_directories(paperboat_board_run
  PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include> $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
set_target_properties(paperboat_board_run PROPERTIES EXPORT_NAME board_run)
target_link_libraries(paperboat_board_run
  PUBLIC paperboat::core paperboat::boards
  PRIVATE paperboat_warnings)
