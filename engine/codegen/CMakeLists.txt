# engine/codegen: a flow written as a program that a board's compiler takes. codegen.hpp is all that is asked of it.
# It reads a flow as the run core does; core and the run core don't link it (engine/cmake/direction.cmake): board_run does.

# What a board's program includes of Simplicial's, embedded so that it can be written beside the program.
file(READ program/simplicial_math.h PAPERBOAT_SIMPLICIAL_MATH)
configure_file(src/simplicial_math_h.cpp.in ${CMAKE_CURRENT_BINARY_DIR}/simplicial_math_h.cpp @ONLY)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS program/simplicial_math.h)

add_library(paperboat_codegen ${PAPERBOAT_LIB_TYPE} src/codegen.cpp ${CMAKE_CURRENT_BINARY_DIR}/simplicial_math_h.cpp)
add_library(paperboat::codegen ALIAS paperboat_codegen)
target_include_directories(paperboat_codegen
  PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include> $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
set_target_properties(paperboat_codegen PROPERTIES EXPORT_NAME codegen)
target_link_libraries(paperboat_codegen
  PUBLIC paperboat::run
  PRIVATE paperboat_warnings)
