
find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets)
get_target_property(qmake_executable Qt6::qmake IMPORTED_LOCATION)
get_filename_component(_qt_bin_dir "${qmake_executable}" DIRECTORY)
if(WIN32 OR APPLE)
    if(WIN32)
        set(deployqtapp windeployqt)
    elseif(APPLE)
        set(deployqtapp macdeployqt)
    endif()
    find_program(PLATFORMDEPLOYQT ${deployqtapp} HINTS "${_qt_bin_dir}")
endif()

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

set(CXX_STANDARD 11)
add_subdirectory(i18n)

# Business logic shared by the app and the tests (no GUI dependencies).
add_library(frogarchiver_core STATIC
  huffmanencoding.cpp
  huffmandecoding.cpp
  huffmanencoding.h
  huffmandecoding.h
  huffmantree.h
  prioqueue.h
)
set_target_properties(frogarchiver_core PROPERTIES AUTOMOC ON)
target_include_directories(frogarchiver_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(frogarchiver_core PUBLIC Qt::Core)

# Generated files (version.h, installer metadata, Windows resource) live in the build tree.
set(FROG_GENERATED_DIR ${CMAKE_CURRENT_BINARY_DIR}/generated)
configure_file(version.h.in ${FROG_GENERATED_DIR}/version.h @ONLY)
# config.xml contains the Qt Installer Framework variable @HomeDir@, which must survive configure_file.
set(HomeDir "@HomeDir@")
configure_file(config/config.xml.in ${FROG_GENERATED_DIR}/config.xml @ONLY)
unset(HomeDir)
configure_file(packages/org.berviantoleo.frogarchiver/packages.xml.in ${FROG_GENERATED_DIR}/packages.xml @ONLY)
if(WIN32)
    configure_file(FrogArchiver.rc.in ${FROG_GENERATED_DIR}/FrogArchiver.rc @ONLY)
endif()

add_executable(frogarchiver WIN32 MACOSX_BUNDLE
  main.cpp
  mainwindow.cpp
  about.cpp
  license.cpp
  extractwindow.cpp
  compresswindow.cpp
  mainwindow.h
  about.h
  license.h
  extractwindow.h
  compresswindow.h
  mainwindow.ui
  about.ui
  license.ui
  extractwindow.ui
  compresswindow.ui
  FrogArchiver.qrc
)

target_include_directories(frogarchiver PRIVATE ${FROG_GENERATED_DIR})
if(WIN32)
    target_sources(frogarchiver PRIVATE ${FROG_GENERATED_DIR}/FrogArchiver.rc)
endif()

if(APPLE)
    set_target_properties(frogarchiver PROPERTIES
      MACOSX_BUNDLE_BUNDLE_VERSION ${FROG_VERSION_NUMERIC}
      MACOSX_BUNDLE_SHORT_VERSION_STRING ${FROG_VERSION}
    )
    install(TARGETS frogarchiver BUNDLE DESTINATION .)
    target_compile_options(frogarchiver PRIVATE -stdlib=libc++)
    add_custom_command(
        TARGET frogarchiver POST_BUILD
        COMMAND ${PLATFORMDEPLOYQT} frogarchiver.app
    )
elseif(UNIX AND NOT APPLE)
    install(TARGETS frogarchiver RUNTIME DESTINATION bin)
    install(FILES ${PROJECT_SOURCE_DIR}/LICENSE DESTINATION share/licenses/frogarchive/)
elseif(WIN32)
    install(TARGETS frogarchiver RUNTIME DESTINATION .)
    install(FILES ${PROJECT_SOURCE_DIR}/LICENSE DESTINATION .)
    set(CMAKE_INSTALL_SYSTEM_RUNTIME_DESTINATION .)
    set(CMAKE_INSTALL_UCRT_LIBRARIES TRUE)
    include(InstallRequiredSystemLibraries)
    add_custom_command(
            TARGET frogarchiver POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E remove_directory ${CMAKE_BINARY_DIR}/qtDeploy
            COMMAND ${PLATFORMDEPLOYQT} --no-compiler-runtime --no-system-d3d-compiler --no-quick-import -xml -qml -network --dir ${CMAKE_BINARY_DIR}/qtDeploy $<TARGET_FILE:frogarchiver>
    )
    install(
        DIRECTORY ${CMAKE_BINARY_DIR}/qtDeploy/
        DESTINATION .
        FILES_MATCHING PATTERN "*.*"
    )
endif()

target_link_libraries(frogarchiver PRIVATE frogarchiver_core Qt::Core Qt::Gui Qt::Widgets)

#NOT SURE WHERE THESE SHOULD GO
install (
  FILES
    ${FROG_GENERATED_DIR}/config.xml
    ${FROG_GENERATED_DIR}/packages.xml
  DESTINATION .
)

#PACKAGING
set(CPACK_STRIP_FILES TRUE)
set(CPACK_RESOURCE_FILE_LICENSE "${PROJECT_SOURCE_DIR}/LICENSE")
set(CPACK_PACKAGE_NAME "Frog Archiver")
set(CPACK_PACKAGE_VENDOR "berv-uni-project")
set(CPACK_PACKAGE_HOMEPAGE_URL "https://github.com/berv-uni-project/Frog-Archiver")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY ${CMAKE_PROJECT_DESCRIPTION})

if(NOT CPACK_PACKAGE_VERSION)
    set(CPACK_PACKAGE_VERSION ${FROG_VERSION_NUMERIC})
endif()

if(CMAKE_SYSTEM_NAME MATCHES "Windows")
  set(CPACK_GENERATOR "ZIP")
elseif(CMAKE_SYSTEM_NAME MATCHES "Darwin")
    set(CPACK_DMG_VOLUME_NAME "Frog-Archiver")
    set(CPACK_GENERATOR "DragNDrop")
else()
  set(CPACK_GENERATOR "TGZ")
endif()

include (CPack)

