cmake_minimum_required (VERSION 3.18)

# Version used when git tags are unavailable (no git, no repository, no tag).
set(FROG_FALLBACK_VERSION 1.0.0)
include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/Version.cmake)
frog_resolve_version(${FROG_FALLBACK_VERSION} ${CMAKE_CURRENT_SOURCE_DIR})

project(frog-archiver LANGUAGES CXX VERSION ${FROG_VERSION_NUMERIC} DESCRIPTION "Compression tools for any files you have")

add_subdirectory(src)
add_subdirectory(tests)
if(FROG_BUILD_TESTS)
    enable_testing() # must be called in the root so ctest finds tests from the build root
endif()
