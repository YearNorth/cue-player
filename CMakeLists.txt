# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 YearNorth
# Same build as EasyMatrix, QuickOverlay and TimeManager: no Xcode, no plugin template. macOS arm64
# links to the OBS.app installed on this Mac; Windows x64/ARM64 is cross-compiled with clang-cl
# (cmake/*-clang-cl.cmake).
cmake_minimum_required(VERSION 3.24)
project(cue-player VERSION 0.1.0 LANGUAGES CXX)
# The OBS release this plugin is built and verified against (same as the rest of the suite).
set(CUEPLAYER_TESTED_OBS "33.0.1")

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# Export only the module entry points.
set(CMAKE_CXX_VISIBILITY_PRESET hidden)
set(CMAKE_VISIBILITY_INLINES_HIDDEN ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
if(MSVC)
  add_compile_options(/utf-8)
endif()

set(OBS_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/.deps/obs-src" CACHE PATH "OBS headers (libobs, frontend/api)")
set(OBS_APP_PATH "/Applications/OBS.app" CACHE PATH "Installed OBS application on macOS")
set(OBS_INSTALL_PATH "C:/Program Files/obs-studio" CACHE PATH "Installed OBS directory on Windows")
set(OBS_IMPORT_LIBS "${CMAKE_CURRENT_SOURCE_DIR}/.deps/obs-libs" CACHE PATH "obs.lib and obs-frontend-api.lib on Windows")
set(SIMDE_INCLUDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/.deps/simde-0.8.2" CACHE PATH "SIMDe headers required by libobs")

# In a cross build .deps/qt6 is the host Qt (QT_HOST_PATH); the toolchain points at the target Qt.
if(NOT CMAKE_CROSSCOMPILING AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/.deps/qt6/lib/cmake/Qt6/Qt6Config.cmake")
  list(PREPEND CMAKE_PREFIX_PATH "${CMAKE_CURRENT_SOURCE_DIR}/.deps/qt6")
endif()
# OBS 33.0.1 ships Qt 6.11.1.
find_package(Qt6 6.11 REQUIRED COMPONENTS Core Gui Widgets)

if(NOT EXISTS "${OBS_SOURCE_DIR}/libobs/obs.h")
  message(FATAL_ERROR "OBS headers missing: run scripts/bootstrap-macos.py (and scripts/bootstrap-windows-cross.sh for Windows).")
endif()
file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/obs-config")
file(WRITE "${CMAKE_BINARY_DIR}/obs-config/obsconfig.h" "#pragma once\n#define OBS_RELEASE_CANDIDATE 0\n#define OBS_BETA 0\n")
add_library(OBS::libobs SHARED IMPORTED)
add_library(OBS::obs-frontend-api SHARED IMPORTED)
set_target_properties(OBS::libobs PROPERTIES
  INTERFACE_INCLUDE_DIRECTORIES "${OBS_SOURCE_DIR}/libobs;${CMAKE_BINARY_DIR}/obs-config;${SIMDE_INCLUDE_DIR}")
set_target_properties(OBS::obs-frontend-api PROPERTIES
  INTERFACE_INCLUDE_DIRECTORIES "${OBS_SOURCE_DIR}/frontend/api")
if(APPLE)
  set_target_properties(OBS::libobs PROPERTIES
    IMPORTED_LOCATION "${OBS_APP_PATH}/Contents/Frameworks/libobs.framework/libobs")
  set_target_properties(OBS::obs-frontend-api PROPERTIES
    IMPORTED_LOCATION "${OBS_APP_PATH}/Contents/Frameworks/libobs-frontend-api.1.dylib")
elseif(WIN32)
  set_target_properties(OBS::libobs PROPERTIES
    IMPORTED_IMPLIB "${OBS_IMPORT_LIBS}/obs.lib"
    IMPORTED_LOCATION "${OBS_INSTALL_PATH}/bin/64bit/obs.dll")
  set_target_properties(OBS::obs-frontend-api PROPERTIES
    IMPORTED_IMPLIB "${OBS_IMPORT_LIBS}/obs-frontend-api.lib"
    IMPORTED_LOCATION "${OBS_INSTALL_PATH}/bin/64bit/obs-frontend-api.dll")
else()
  message(FATAL_ERROR "CuePlayer targets macOS and Windows.")
endif()

file(GLOB CUEPLAYER_LOCALES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/data/locale/*.ini")

# The Rundown and its saved format: QtCore only, no OBS, with tests of its own.
add_library(cp-model STATIC
  src/model/rundown.cpp src/model/rundown.hpp
  src/model/integration.cpp src/model/integration.hpp
  src/model/locale-text.cpp src/model/locale-text.hpp)
target_include_directories(cp-model PUBLIC src)
target_link_libraries(cp-model PUBLIC Qt6::Core)

add_library(cue-player MODULE
  src/plugin-main.cpp
  src/controller/player-controller.cpp src/controller/player-controller.hpp
  src/obs/player.cpp src/obs/player.hpp
  src/obs/player-source.cpp src/obs/player-source.hpp
  src/obs/deck-mixer.cpp src/obs/deck-mixer.hpp
  src/obs/envelope-filter.cpp src/obs/envelope-filter.hpp
  src/obs/integration.cpp src/obs/integration.hpp
  src/obs/remote.cpp src/obs/remote.hpp lib/obs-websocket-api.h
  src/obs/locale.cpp
  src/ui/about.cpp src/ui/about.hpp
  src/ui/cue-dialog.cpp src/ui/cue-dialog.hpp
  src/ui/cue-table.cpp src/ui/cue-table.hpp
  src/ui/look.cpp src/ui/look.hpp
  src/ui/player-dock.cpp src/ui/player-dock.hpp)
target_include_directories(cue-player PRIVATE src lib)
# The words the user reads, built into the plugin (src/obs/locale.cpp), as TimeManager.
qt_add_resources(cue-player cue-player-locale PREFIX "/cue-player/locale"
  BASE "${CMAKE_CURRENT_SOURCE_DIR}/data/locale" FILES ${CUEPLAYER_LOCALES})
target_link_libraries(cue-player PRIVATE cp-model OBS::libobs OBS::obs-frontend-api Qt6::Core Qt6::Gui Qt6::Widgets)
target_compile_definitions(cue-player PRIVATE QT_NO_KEYWORDS
  CUEPLAYER_VERSION="${PROJECT_VERSION}" CUEPLAYER_TESTED_OBS="${CUEPLAYER_TESTED_OBS}")
set_target_properties(cue-player PROPERTIES PREFIX "")
# A file's length for the Scaletta, with the system's own media framework (src/platform).
target_sources(cue-player PRIVATE src/platform/media-probe.hpp)
if(APPLE)
  enable_language(OBJCXX)
  target_sources(cue-player PRIVATE src/platform/media-probe-mac.mm)
  target_link_libraries(cue-player PRIVATE "-framework AVFoundation" "-framework CoreMedia" "-framework Foundation")
else()
  target_sources(cue-player PRIVATE src/platform/media-probe-win.cpp)
  # Media Foundation itself is loaded at run time (media-probe-win.cpp); mfuuid has only its GUIDs.
  target_link_libraries(cue-player PRIVATE mfuuid ole32)
endif()

if(APPLE)
  # OBS reads the module's data (locale/) from the bundle's Resources folder.
  target_sources(cue-player PRIVATE ${CUEPLAYER_LOCALES})
  set_source_files_properties(${CUEPLAYER_LOCALES} PROPERTIES MACOSX_PACKAGE_LOCATION Resources/locale)
  set_target_properties(cue-player PROPERTIES BUNDLE TRUE BUNDLE_EXTENSION plugin
    MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/cmake/Info.plist.in"
    BUILD_RPATH "${OBS_APP_PATH}/Contents/Frameworks"
    INSTALL_RPATH "@executable_path/../Frameworks")
  # Ad hoc signature of the whole bundle, resources included, on every build.
  add_custom_target(cue-player-sign ALL
    COMMAND codesign --force --sign - "$<TARGET_BUNDLE_DIR:cue-player>"
    DEPENDS cue-player
    VERBATIM)
  install(TARGETS cue-player LIBRARY DESTINATION . BUNDLE DESTINATION .)
else()
  enable_language(RC)
  configure_file(cmake/version.rc.in "${CMAKE_CURRENT_BINARY_DIR}/version.rc" @ONLY)
  target_sources(cue-player PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/version.rc")
  # OBS plugins folder layout: cue-player/bin/64bit/cue-player.dll + cue-player/data/.
  install(TARGETS cue-player RUNTIME DESTINATION cue-player/bin/64bit LIBRARY DESTINATION cue-player/bin/64bit)
  install(FILES ${CUEPLAYER_LOCALES} DESTINATION cue-player/data/locale)
endif()

foreach(_target cp-model cue-player)
  if(MSVC)
    target_compile_options(${_target} PRIVATE /W4)
  else()
    target_compile_options(${_target} PRIVATE -Wall -Wextra -Wpedantic)
  endif()
endforeach()

# Tests run on the build machine only: not in a cross build.
option(CUEPLAYER_BUILD_TESTS "Build the tests" ON)
if(CUEPLAYER_BUILD_TESTS AND NOT CMAKE_CROSSCOMPILING)
  enable_testing()
  add_executable(cp-rundown-tests tests/rundown-tests.cpp)
  target_link_libraries(cp-rundown-tests PRIVATE cp-model)
  add_test(NAME rundown COMMAND cp-rundown-tests)
  add_executable(cp-integration-tests tests/integration-tests.cpp)
  target_link_libraries(cp-integration-tests PRIVATE cp-model)
  add_test(NAME integration COMMAND cp-integration-tests)
endif()
