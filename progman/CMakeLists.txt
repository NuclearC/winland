file(GLOB_RECURSE SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_LIST_DIR}/source/*.cpp)

add_executable(progman ${SOURCES})
target_link_libraries(progman PRIVATE wlapp)
target_include_directories(progman PRIVATE ${CMAKE_CURRENT_LIST_DIR}/source)
