# Version resolution for Frog Archiver.
#
# Include this file before project():
#   set(FROG_FALLBACK_VERSION 1.0.0)
#   include(cmake/Version.cmake)
#   frog_resolve_version(${FROG_FALLBACK_VERSION} ${CMAKE_CURRENT_SOURCE_DIR})
#   project(FrogArchiver VERSION ${FROG_VERSION_NUMERIC})

# Parses the output of `git describe --tags --long`, for example
# "v1.2.3-5-g1a2b3c4". Sets <prefix>_MAJOR, _MINOR, _PATCH, _COUNT and _VALID
# in the parent scope. _VALID is FALSE (and the other values are unset) when
# the string does not match.
function(frog_parse_git_describe describe prefix)
  set(_regex "^v([0-9]+)\\.([0-9]+)\\.([0-9]+)-([0-9]+)-g[0-9a-f]+$")
  if(describe MATCHES "${_regex}")
    set(${prefix}_MAJOR "${CMAKE_MATCH_1}" PARENT_SCOPE)
    set(${prefix}_MINOR "${CMAKE_MATCH_2}" PARENT_SCOPE)
    set(${prefix}_PATCH "${CMAKE_MATCH_3}" PARENT_SCOPE)
    set(${prefix}_COUNT "${CMAKE_MATCH_4}" PARENT_SCOPE)
    set(${prefix}_VALID TRUE PARENT_SCOPE)
  else()
    unset(${prefix}_MAJOR PARENT_SCOPE)
    unset(${prefix}_MINOR PARENT_SCOPE)
    unset(${prefix}_PATCH PARENT_SCOPE)
    unset(${prefix}_COUNT PARENT_SCOPE)
    set(${prefix}_VALID FALSE PARENT_SCOPE)
  endif()
endfunction()

# Formats MAJOR.MINOR.PATCH, with "-COUNT" appended only when COUNT > 0.
function(frog_format_version major minor patch count out_var)
  # Normalize so values such as "007" compare and print as integers.
  math(EXPR _major "${major}")
  math(EXPR _minor "${minor}")
  math(EXPR _patch "${patch}")
  math(EXPR _count "${count}")
  set(_version "${_major}.${_minor}.${_patch}")
  if(_count GREATER 0)
    set(_version "${_version}-${_count}")
  endif()
  set(${out_var} "${_version}" PARENT_SCOPE)
endfunction()

# Resolves the version from git tags, or uses <fallback> (M.m.p) otherwise.
# Sets FROG_VERSION_NUMERIC, FROG_VERSION, FROG_VERSION_MAJOR, _MINOR, _PATCH
# and _COUNT in the parent scope. Never fails the configure step.
function(frog_resolve_version fallback source_dir)
  set(_resolved FALSE)

  if(EXISTS "${source_dir}/.git")
    # Re-run configure when HEAD or tags change.
    foreach(_dep "${source_dir}/.git/HEAD" "${source_dir}/.git/refs/tags")
      if(EXISTS "${_dep}" AND NOT CMAKE_SCRIPT_MODE_FILE)
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_dep}")
      endif()
    endforeach()

    find_package(Git QUIET)
    if(GIT_FOUND)
      execute_process(
        COMMAND "${GIT_EXECUTABLE}" describe --tags --long
                --match "v[0-9]*.[0-9]*.[0-9]*"
        WORKING_DIRECTORY "${source_dir}"
        RESULT_VARIABLE _git_result
        OUTPUT_VARIABLE _git_output
        ERROR_QUIET
        OUTPUT_STRIP_TRAILING_WHITESPACE)
      if(_git_result EQUAL 0)
        frog_parse_git_describe("${_git_output}" _frog)
        if(_frog_VALID)
          set(_resolved TRUE)
          set(_major "${_frog_MAJOR}")
          set(_minor "${_frog_MINOR}")
          set(_patch "${_frog_PATCH}")
          set(_count "${_frog_COUNT}")
        endif()
      endif()
    endif()
  endif()

  if(NOT _resolved)
    if(fallback MATCHES "^([0-9]+)(\\.([0-9]+))?(\\.([0-9]+))?")
      set(_major "${CMAKE_MATCH_1}")
      set(_minor "${CMAKE_MATCH_3}")
      set(_patch "${CMAKE_MATCH_5}")
    else()
      set(_major 0)
    endif()
    if("${_minor}" STREQUAL "")
      set(_minor 0)
    endif()
    if("${_patch}" STREQUAL "")
      set(_patch 0)
    endif()
    set(_count 0)
  endif()

  frog_format_version("${_major}" "${_minor}" "${_patch}" "${_count}" _version)
  math(EXPR _major "${_major}")
  math(EXPR _minor "${_minor}")
  math(EXPR _patch "${_patch}")
  math(EXPR _count "${_count}")

  set(FROG_VERSION_NUMERIC "${_major}.${_minor}.${_patch}" PARENT_SCOPE)
  set(FROG_VERSION "${_version}" PARENT_SCOPE)
  set(FROG_VERSION_MAJOR "${_major}" PARENT_SCOPE)
  set(FROG_VERSION_MINOR "${_minor}" PARENT_SCOPE)
  set(FROG_VERSION_PATCH "${_patch}" PARENT_SCOPE)
  set(FROG_VERSION_COUNT "${_count}" PARENT_SCOPE)

  message(STATUS "Building Frog Archiver: ${_version}")
endfunction()
