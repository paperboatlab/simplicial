# engine/boards: the computer's end of a board. The commands of a package's target run over a folder of files, the
# program they make sent over the serial line (line/, a library of its own), the board followed and heard. It knows no
# flow, and neither core nor the run core links it (cmake/direction.cmake).
add_subdirectory(line)

# The line's protocol, which a board's library includes as simplicial_protocol.h: embedded, so that it is given to
# every build beside the library.
file(READ include/paperboat/boards/board_protocol.h PAPERBOAT_BOARD_PROTOCOL)
configure_file(src/board_protocol_h.cpp.in ${CMAKE_CURRENT_BINARY_DIR}/board_protocol_h.cpp @ONLY)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS include/paperboat/boards/board_protocol.h)

# The file that stands in a board's program for the board's pins, when a model is behind them: embedded as well.
file(READ program/simplicial_pins_line.cpp PAPERBOAT_PINS_LINE)
configure_file(src/pins_line_cpp.cpp.in ${CMAKE_CURRENT_BINARY_DIR}/pins_line_cpp.cpp @ONLY)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS program/simplicial_pins_line.cpp)

add_library(paperboat_boards ${PAPERBOAT_LIB_TYPE} src/board_build.cpp src/board_access.cpp
            ${CMAKE_CURRENT_BINARY_DIR}/board_protocol_h.cpp ${CMAKE_CURRENT_BINARY_DIR}/pins_line_cpp.cpp)
add_library(paperboat::boards ALIAS paperboat_boards)
target_include_directories(paperboat_boards
  PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include> $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
  PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../core/include)  # process.hpp: the runner is the toolkit host's
set_target_properties(paperboat_boards PROPERTIES EXPORT_NAME boards)
target_link_libraries(paperboat_boards
  PUBLIC paperboat::toolkit paperboat::board_line
  PRIVATE paperboat::toolkit_host paperboat_files paperboat_warnings)
