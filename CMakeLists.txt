CMAKE_MINIMUM_REQUIRED(VERSION 3.10)
PROJECT(gorillas VERSION 1.0 LANGUAGES CXX)
SET(CMAKE_CXX_STANDARD 23)
SET(CMAKE_CXX_STANDARD_REQUIRED ON)
SET(CMAKE_CXX_EXTENSIONS OFF)
SET(CMAKE_EXPORT_COMPILE_COMMANDS ON)


# The different game clients
add_subdirectory(exe)
add_subdirectory(sixelclient)

# The library the game itself
add_subdirectory(gorilla)


