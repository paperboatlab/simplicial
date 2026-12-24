# A program outside the tree that uses the installed SDK's IXWebSocket, as paperboat's station host does: built and run by
# sdk_websocket (sdk_websocket_test.cmake).
cmake_minimum_required(VERSION 3.25)
project(paperboat_sdk_websocket LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Paperboat 0.1 CONFIG REQUIRED)
add_executable(sdk_websocket main.cpp)
target_link_libraries(sdk_websocket PRIVATE paperboat::core ixwebsocket::ixwebsocket)
