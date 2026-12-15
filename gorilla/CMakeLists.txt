

add_library(gorilla STATIC game.cpp private.cpp)

target_include_directories(gorilla PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)

