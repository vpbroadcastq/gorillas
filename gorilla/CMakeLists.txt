

add_library(gorilla STATIC terminal.cpp game.cpp utils.cpp)

target_include_directories(gorilla PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)

