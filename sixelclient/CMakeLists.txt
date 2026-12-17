

find_package(PkgConfig REQUIRED)
pkg_check_modules(SIXEL REQUIRED IMPORTED_TARGET libsixel)


add_executable(sixelclient
    sixelclient.cpp
    gfx.cpp
    sixel_resource.cpp)

target_link_libraries(sixelclient PRIVATE PkgConfig::SIXEL)
target_link_libraries(sixelclient PRIVATE gorilla)




