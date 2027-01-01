# Can a level be crossed without being hit? A tool apart (M3.5, NT-36): the build of the game does not know it.
# It compiles the engine of this repository in its own build folder; see README.md.
cmake_minimum_required(VERSION 3.25)
project(MOMENTS LANGUAGES C CXX)

set(CYMATICA_BUILD_GAME OFF CACHE BOOL "" FORCE)
set(CYMATICA_BUILD_TESTS OFF CACHE BOOL "" FORCE)
get_filename_component(CYMATICA_REPO "${CMAKE_CURRENT_SOURCE_DIR}/../../../../.." ABSOLUTE)
add_subdirectory("${CYMATICA_REPO}" cymatica EXCLUDE_FROM_ALL)

add_executable(moments moments.cpp)
target_link_libraries(moments PRIVATE cymatica_session cymatica_compile_options)
target_compile_definitions(moments PRIVATE CYMATICA_SOURCE_DIR="${CYMATICA_REPO}")
target_compile_features(moments PRIVATE cxx_std_20)
target_include_directories(moments PRIVATE "${CYMATICA_REPO}/tools/escape_routes")
