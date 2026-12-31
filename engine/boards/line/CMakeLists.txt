# paperboat::board_line, the computer's end of the line to a board: the protocol over a port (board_link.hpp), the serial
# ports of Linux and macOS, and the boards plugged in. It needs nothing but the standard library and the system, so a
# package tests its library against it without the engine:
#   add_subdirectory(<a Simplicial checkout>/engine/boards/line board_line)
get_filename_component(boards ${CMAKE_CURRENT_SOURCE_DIR} DIRECTORY)
add_library(paperboat_board_line ${PAPERBOAT_LIB_TYPE} ${boards}/src/board_link.cpp ${boards}/src/serial_port.cpp
            ${boards}/src/find_boards.cpp)
add_library(paperboat::board_line ALIAS paperboat_board_line)
target_include_directories(paperboat_board_line
  PUBLIC $<BUILD_INTERFACE:${boards}/include> $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
target_compile_features(paperboat_board_line PUBLIC cxx_std_20)
set_target_properties(paperboat_board_line PROPERTIES EXPORT_NAME board_line)
if(TARGET paperboat_warnings)  # in the engine's own build
  target_link_libraries(paperboat_board_line PRIVATE paperboat_warnings)
endif()
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  target_sources(paperboat_board_line PRIVATE ${boards}/src/serial_speed_linux.cpp)
endif()
if(APPLE)
  target_link_libraries(paperboat_board_line PRIVATE "-framework CoreFoundation" "-framework IOKit")  # find_boards
endif()
