
cmake_minimum_required(VERSION 3.15)
project(Winland)


find_package(PkgConfig REQUIRED)

pkg_check_modules(WLROOTS REQUIRED IMPORTED_TARGET wlroots-0.20)
pkg_check_modules(WAYLAND REQUIRED IMPORTED_TARGET wayland-server)
# For X11 clients: wlroots has to be built with Xwayland support.
pkg_check_modules(XCB REQUIRED IMPORTED_TARGET xcb xcb-ewmh xcb-icccm)
pkg_check_modules(PIXMAN REQUIRED IMPORTED_TARGET pixman-1)
pkg_check_modules(XKBCOMMON REQUIRED IMPORTED_TARGET xkbcommon)
pkg_check_modules(FREETYPE REQUIRED IMPORTED_TARGET freetype2)
pkg_check_modules(PNG REQUIRED IMPORTED_TARGET libpng)

set(CMAKE_CXX_STANDARD 26)
file(GLOB_RECURSE SOURCES CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/source/*.cpp ${PROJECT_SOURCE_DIR}/source/*.c)

file(GLOB_RECURSE UI_LIB_SOURCES CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/source/draw/*.cpp)
list(APPEND UI_LIB_SOURCES ${PROJECT_SOURCE_DIR}/source/util/resources.cpp)

include_directories(${PROJECT_SOURCE_DIR}/source /usr/include/drm/ /usr/include/wlroots-0.20/ /usr/include/pixman-1/)

# Makes the C code for one of our own protocols (protocol/<name>.xml) in the
# current binary directory: what both sides need, and the header for `side`
# (server or client). Adds the files to `out`.
find_program(WAYLAND_SCANNER wayland-scanner REQUIRED)
function(generate_protocol name side out)
    set(xml ${PROJECT_SOURCE_DIR}/protocol/${name}.xml)
    set(header ${CMAKE_CURRENT_BINARY_DIR}/${name}-${side}-protocol.h)
    set(code ${CMAKE_CURRENT_BINARY_DIR}/${name}-protocol.c)
    add_custom_command(OUTPUT ${header}
        COMMAND ${WAYLAND_SCANNER} ${side}-header ${xml} ${header}
        DEPENDS ${xml} VERBATIM)
    add_custom_command(OUTPUT ${code}
        COMMAND ${WAYLAND_SCANNER} private-code ${xml} ${code}
        DEPENDS ${xml} VERBATIM)
    set(${out} ${${out}} ${header} ${code} PARENT_SCOPE)
endfunction()

generate_protocol(winland-theme-v1 server PROTOCOLS)
generate_protocol(winland-shell-v1 server PROTOCOLS)
add_executable(winland ${SOURCES} ${PROTOCOLS})
target_include_directories(winland PRIVATE ${CMAKE_CURRENT_BINARY_DIR})
add_library(wldraw ${UI_LIB_SOURCES})
target_link_libraries(wldraw PUBLIC PkgConfig::FREETYPE PkgConfig::PIXMAN PkgConfig::PNG PkgConfig::XKBCOMMON)

target_compile_definitions(winland PRIVATE WLR_USE_UNSTABLE)
target_link_libraries(winland PRIVATE
    PkgConfig::WLROOTS
    PkgConfig::WAYLAND
    PkgConfig::XCB
    PkgConfig::PIXMAN
    PkgConfig::XKBCOMMON
    PkgConfig::FREETYPE
    PkgConfig::PNG
    m
)

# For the programs. Found here, as targets only show in directories further in.
find_package(SDL3 REQUIRED CONFIG)
pkg_check_modules(WAYLAND_CLIENT REQUIRED IMPORTED_TARGET wayland-client)

add_subdirectory(${PROJECT_SOURCE_DIR}/app/)
add_subdirectory(${PROJECT_SOURCE_DIR}/progman/)
add_subdirectory(${PROJECT_SOURCE_DIR}/fileman/)

