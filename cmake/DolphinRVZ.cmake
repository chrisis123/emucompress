# SPDX-License-Identifier: GPL-2.0-or-later
# Defines the dolphin-rvz imported library and the dolphin_build target.
#
# By default Dolphin is built from source\dolphin. When
# EMUCOMPRESS_DOLPHIN_PREBUILT names a directory that already contains the
# library (and DolphinRVZ.lib on Windows), that build is used instead; CI uses
# this to cache the slow Dolphin build.

set(EMUCOMPRESS_DOLPHIN_PREBUILT "" CACHE PATH "Directory with a prebuilt DolphinRVZ library")

if(EMUCOMPRESS_DOLPHIN_PREBUILT)
  get_filename_component(DOLPHIN_RVZ_DIR "${EMUCOMPRESS_DOLPHIN_PREBUILT}" ABSOLUTE)
else()
  set(DOLPHIN_BIN "${CMAKE_BINARY_DIR}/dolphin")
  set(DOLPHIN_RVZ_DIR "${DOLPHIN_BIN}/Binaries")
endif()

if(WIN32)
  set(DOLPHIN_RVZ_LIB "${DOLPHIN_RVZ_DIR}/DolphinRVZ.dll")
  if(EMUCOMPRESS_DOLPHIN_PREBUILT)
	set(DOLPHIN_RVZ_IMPLIB "${DOLPHIN_RVZ_DIR}/DolphinRVZ.lib")
  else()
	set(DOLPHIN_RVZ_IMPLIB "${DOLPHIN_BIN}/Source/Core/DiscIO/DolphinRVZ.lib")
  endif()
elseif(APPLE)
  set(DOLPHIN_RVZ_LIB "${DOLPHIN_RVZ_DIR}/libDolphinRVZ.dylib")
else()
  set(DOLPHIN_RVZ_LIB "${DOLPHIN_RVZ_DIR}/libDolphinRVZ.so")
endif()

if(EMUCOMPRESS_DOLPHIN_PREBUILT)
  foreach(file IN ITEMS ${DOLPHIN_RVZ_LIB} ${DOLPHIN_RVZ_IMPLIB})
	if(NOT EXISTS "${file}")
	  message(FATAL_ERROR "Prebuilt DolphinRVZ file not found: ${file}")
	endif()
  endforeach()
  add_custom_target(dolphin_build)
else()
  include(ExternalProject)

  # Dolphin is built as its own top-level project: its Core target expects
  # CMAKE_SOURCE_DIR to be the Dolphin checkout (Data\Sys\ApprovedInis.json).
  set(DOLPHIN_SRC "${CMAKE_CURRENT_SOURCE_DIR}/source/dolphin")
  # A bare --parallel means unlimited jobs with make, and Dolphin's large C++
  # units need up to 2 GB each, so size the job count to cores and RAM.
  cmake_host_system_information(RESULT DOLPHIN_CORES QUERY NUMBER_OF_LOGICAL_CORES)
  cmake_host_system_information(RESULT DOLPHIN_RAM_MB QUERY TOTAL_PHYSICAL_MEMORY)
  math(EXPR DOLPHIN_DEFAULT_JOBS "${DOLPHIN_RAM_MB} / 2048")
  if(DOLPHIN_DEFAULT_JOBS GREATER DOLPHIN_CORES)
	set(DOLPHIN_DEFAULT_JOBS ${DOLPHIN_CORES})
  endif()
  if(DOLPHIN_DEFAULT_JOBS LESS 1)
	set(DOLPHIN_DEFAULT_JOBS 1)
  endif()
  # Dolphin adds /MP for MSVC, so only a few projects should build at once.
  if(MSVC AND DOLPHIN_DEFAULT_JOBS GREATER 2)
	set(DOLPHIN_DEFAULT_JOBS 2)
  endif()
  set(EMUCOMPRESS_DOLPHIN_JOBS ${DOLPHIN_DEFAULT_JOBS} CACHE STRING "Parallel jobs for the Dolphin build")
  set(DOLPHIN_CONFIG_ARGS)
  if(CMAKE_CONFIGURATION_TYPES)
	set(DOLPHIN_CONFIG_ARGS --config $<CONFIG>)
  endif()

  # Options match source\dolphin\README (DolphinRVZ.dll build). Linux-only
  # frontends and audio/input backends are off to keep the library minimal.
  ExternalProject_Add(dolphin_build
	SOURCE_DIR "${DOLPHIN_SRC}"
	BINARY_DIR "${DOLPHIN_BIN}"
	CMAKE_ARGS
	  -DCMAKE_BUILD_TYPE=${CMAKE_BUILD_TYPE}
	  # Dolphin's static libraries are linked into a shared library.
	  -DCMAKE_POSITION_INDEPENDENT_CODE=ON
	  -DENABLE_QT=OFF
	  -DENABLE_NOGUI=OFF
	  -DENABLE_CLI_TOOL=OFF
	  -DENABLE_AUTOUPDATE=OFF
	  -DUSE_SYSTEM_LIBS=OFF
	  -DENABLE_TESTS=OFF
	  -DENABLE_CUBEB=OFF
	  -DENABLE_ANALYTICS=OFF
	  -DENABLE_VULKAN=OFF
	  -DENABLE_SDL=OFF
	  -DENCODE_FRAMEDUMPS=OFF
	  -DENABLE_LLVM=OFF
	  -DUSE_MGBA=OFF
	  -DUSE_RETRO_ACHIEVEMENTS=OFF
	  -DUSE_DISCORD_PRESENCE=OFF
	  -DUSE_UPNP=OFF
	  -DENABLE_EGL=OFF
	  -DENABLE_ALSA=OFF
	  -DENABLE_PULSEAUDIO=OFF
	  -DENABLE_HWDB=OFF
	  -DENABLE_EVDEV=OFF
	BUILD_COMMAND ${CMAKE_COMMAND} --build <BINARY_DIR> ${DOLPHIN_CONFIG_ARGS} --target dolphin-rvz --parallel ${EMUCOMPRESS_DOLPHIN_JOBS}
	INSTALL_COMMAND ""
	# Let Dolphin's own dependency tracking pick up source changes.
	BUILD_ALWAYS ON
	BUILD_BYPRODUCTS "${DOLPHIN_RVZ_LIB}" ${DOLPHIN_RVZ_IMPLIB})
endif()

add_library(dolphin-rvz SHARED IMPORTED GLOBAL)
set_target_properties(dolphin-rvz PROPERTIES
  IMPORTED_LOCATION "${DOLPHIN_RVZ_LIB}"
  # The exported C API header, so users need not fetch Dolphin itself.
  INTERFACE_INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}/source/dolphin-patches")
if(WIN32)
  set_target_properties(dolphin-rvz PROPERTIES IMPORTED_IMPLIB "${DOLPHIN_RVZ_IMPLIB}")
  if(NOT EMUCOMPRESS_DOLPHIN_PREBUILT)
	foreach(config IN LISTS CMAKE_CONFIGURATION_TYPES)
	  string(TOUPPER "${config}" config_upper)
	  set_target_properties(dolphin-rvz PROPERTIES IMPORTED_IMPLIB_${config_upper}
		"${DOLPHIN_BIN}/Source/Core/DiscIO/${config}/DolphinRVZ.lib")
	endforeach()
  endif()
endif()
