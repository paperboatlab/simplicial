# engine/boards: the computer's end of a board. The commands of a package's target run over a folder of files, the
# program they make sent over the serial line, the board followed and heard. It knows no flow, and neither core nor the
# run core links it (cmake/direction.cmake).
add_library(paperboat_boards ${PAPERBOAT_LIB_TYPE} src/board_build.cpp src/board_link.cpp src/serial_port.cpp
            src/find_boards.cpp src/board_access.cpp)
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
