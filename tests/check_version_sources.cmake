# Smoke checks for the version single source of truth (Requirements 2.1, 2.2, 2.5, 2.9, 2.10).
# Run with: cmake -DSOURCE_DIR=... -DGENERATED_DIR=... -DBUILD_DIR=...
#                 -DFROG_VERSION=... -DFROG_VERSION_NUMERIC=... -P check_version_sources.cmake

foreach(var SOURCE_DIR GENERATED_DIR BUILD_DIR FROG_VERSION FROG_VERSION_NUMERIC)
    if(NOT DEFINED ${var} OR "${${var}}" STREQUAL "")
        message(FATAL_ERROR "Missing -D${var}")
    endif()
endforeach()

set(failures "")

# about.ui has no digit-based version text.
file(READ "${SOURCE_DIR}/src/about.ui" about_ui)
if(about_ui MATCHES "[Vv]ersion[ \t]*:?[ \t]*v?[0-9]+(\\.[0-9]+)+")
    string(APPEND failures "about.ui contains a hard-coded version\n")
endif()

# FrogArchiver.pro has no VERSION assignment.
file(STRINGS "${SOURCE_DIR}/src/FrogArchiver.pro" pro_lines)
foreach(line IN LISTS pro_lines)
    if(line MATCHES "^[ \t]*VERSION[ \t]*[-+*~]?=")
        string(APPEND failures "FrogArchiver.pro has a VERSION line: ${line}\n")
    endif()
endforeach()

# Generated files contain the resolved version.
file(READ "${GENERATED_DIR}/version.h" version_h)
string(FIND "${version_h}" "#define FROG_ARCHIVER_VERSION \"${FROG_VERSION}\"" pos)
if(pos EQUAL -1)
    string(APPEND failures "version.h does not define FROG_ARCHIVER_VERSION as ${FROG_VERSION}\n")
endif()
foreach(name config.xml packages.xml)
    file(READ "${GENERATED_DIR}/${name}" content)
    string(FIND "${content}" "<Version>${FROG_VERSION_NUMERIC}</Version>" pos)
    if(pos EQUAL -1)
        string(APPEND failures "${name} lacks <Version>${FROG_VERSION_NUMERIC}</Version>\n")
    endif()
endforeach()

# version.h is generated in the build tree, not the source tree.
get_filename_component(real_gen "${GENERATED_DIR}" REALPATH)
get_filename_component(real_build "${BUILD_DIR}" REALPATH)
get_filename_component(real_src "${SOURCE_DIR}" REALPATH)
string(FIND "${real_gen}/" "${real_build}/" in_build)
if(NOT in_build EQUAL 0)
    string(APPEND failures "Generated dir ${real_gen} is not under build dir ${real_build}\n")
endif()
if(EXISTS "${SOURCE_DIR}/src/version.h")
    string(APPEND failures "Stray version.h in source tree\n")
endif()
file(GLOB_RECURSE stray "${SOURCE_DIR}/src/*/version.h")
if(stray)
    string(APPEND failures "Stray version.h in source tree: ${stray}\n")
endif()

if(failures)
    message(FATAL_ERROR "Version smoke checks failed:\n${failures}")
endif()
message(STATUS "Version smoke checks passed (${FROG_VERSION})")
