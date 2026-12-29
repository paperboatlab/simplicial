# engine/board_run: a page's target.*. The flow is written as a program (codegen/) and given to
# boards/: the only place where the two meet. A program that serves pages links it and calls use_boards().

add_library(paperboat_board_run ${PAPERBOAT_LIB_TYPE} src/board_session.cpp)
add_library(paperboat::board_run ALIAS paperboat_board_run)
target_include_directories(paperboat_board_run
  PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include> $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
set_target_properties(paperboat_board_run PROPERTIES EXPORT_NAME board_run)
target_link_libraries(paperboat_board_run
  PUBLIC paperboat::core paperboat::boards
  PRIVATE paperboat::codegen paperboat_warnings)
