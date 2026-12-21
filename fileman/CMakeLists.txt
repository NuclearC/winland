file(GLOB_RECURSE SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_LIST_DIR}/source/*.cpp)

add_executable(fileman ${SOURCES})
target_link_libraries(fileman PRIVATE wlapp)
target_include_directories(fileman PRIVATE ${CMAKE_CURRENT_LIST_DIR}/source)
