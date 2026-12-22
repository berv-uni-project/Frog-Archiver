option(FROG_BUILD_TESTS "Build and register the Frog Archiver unit and property tests" OFF)

if(NOT FROG_BUILD_TESTS)
    return()
endif()

enable_testing()

find_package(Qt6 REQUIRED COMPONENTS Core Test)

include(FetchContent)
set(RC_ENABLE_QTTEST OFF CACHE BOOL "" FORCE)
set(RC_ENABLE_TESTS OFF CACHE BOOL "" FORCE)
set(RC_ENABLE_EXAMPLES OFF CACHE BOOL "" FORCE)
FetchContent_Declare(
    rapidcheck
    GIT_REPOSITORY https://github.com/emil-e/rapidcheck.git
    GIT_TAG 2c3c4365aca21ef4e612768fdc95b1ce8b39a651
)
FetchContent_MakeAvailable(rapidcheck)

set(CMAKE_AUTOMOC ON)

# Default RapidCheck iterations per property. Override by setting RC_PARAMS in the environment.
set(FROG_RC_PARAMS "max_success=100")

# frog_add_test(<name>)
# Builds tests/<name>.cpp against the core library, Qt Test and RapidCheck,
# then registers it with CTest using the offscreen Qt platform plugin.
function(frog_add_test name)
    add_executable(${name} ${name}.cpp)
    target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_compile_features(${name} PRIVATE cxx_std_17)
    target_link_libraries(${name} PRIVATE frogarchiver_core Qt::Core Qt::Test rapidcheck)
    add_test(NAME ${name} COMMAND ${name})
    set_tests_properties(${name} PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;RC_PARAMS=${FROG_RC_PARAMS}"
    )
endfunction()

# Register every tests/tst_*.cpp.
file(GLOB FROG_TEST_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/tst_*.cpp)
foreach(test_source ${FROG_TEST_SOURCES})
    get_filename_component(test_name ${test_source} NAME_WE)
    frog_add_test(${test_name})
endforeach()
