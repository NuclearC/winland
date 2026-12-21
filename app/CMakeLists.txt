# wlapp: what programs for winland have in common (see app/application.h).
file(GLOB_RECURSE SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_LIST_DIR}/source/*.cpp)

set(PROTOCOLS) # not the server's
generate_protocol(winland-theme-v1 client PROTOCOLS)
generate_protocol(winland-shell-v1 client PROTOCOLS)
add_library(wlapp STATIC ${SOURCES} ${PROTOCOLS})
target_link_libraries(wlapp PUBLIC wldraw SDL3::SDL3 PRIVATE PkgConfig::WAYLAND_CLIENT)
target_include_directories(wlapp
    PUBLIC ${PROJECT_SOURCE_DIR}/source ${CMAKE_CURRENT_LIST_DIR}/source
    PRIVATE ${CMAKE_CURRENT_BINARY_DIR})
