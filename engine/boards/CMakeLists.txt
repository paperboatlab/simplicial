# engine/boards: the computer's end of a board. The commands of a package's target run over a folder of files, the
# program they make sent over the serial line, the board followed and heard. It knows no flow, and neither core nor the
# run core links it (cmake/direction.cmake).
# The line's protocol, which a board's library includes as simplicial_protocol.h: embedded, so that it is given to
# every build beside the library.
file(READ include/paperboat/boards/board_protocol.h PAPERBOAT_BOARD_PROTOCOL)
configure_file(src/board_protocol_h.cpp.in ${CMAKE_CURRENT_BINARY_DIR}/board_protocol_h.cpp @ONLY)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS include/paperboat/boards/board_protocol.h)

add_library(paperboat_boards ${PAPERBOAT_LIB_TYPE} src/board_build.cpp src/board_link.cpp src/serial_port.cpp
            src/find_boards.cpp src/board_access.cpp ${CMAKE_CURRENT_BINARY_DIR}/board_protocol_h.cpp)
add_library(paperboat::boards ALIAS paperboat_boards)
target_include_directories(paperboat_boards
  PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include> $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
  PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../core/include)  # process.hpp: the runner is the toolkit host's
set_target_properties(paperboat_boards PROPERTIES EXPORT_NAME boards)
target_link_libraries(paperboat_boards
  PUBLIC paperboat::toolkit
  PRIVATE paperboat::toolkit_host paperboat_files paperboat_warnings)
if(APPLE)
  target_link_libraries(paperboat_boards PRIVATE "-framework CoreFoundation" "-framework IOKit")  # find_boards
endif()
