# Copyright (C) 2026 chrisis123 and emucompress contributors
# SPDX-License-Identifier: GPL-2.0-or-later
#
# Cross-platform build for the emucompress command line tool and the optional
# Qt GUI. The Win32 GUI keeps its Visual Studio project in build\ and is not
# part of this build. DolphinRVZ is built from source\dolphin separately.

cmake_minimum_required(VERSION 3.20)

project(emucompress VERSION 0.80 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(EMUCOMPRESS_BUILD_QT_GUI "Build the Qt 6 GUI when Qt 6 Widgets is found" ON)

find_package(Threads REQUIRED)

set(MAME "${CMAKE_CURRENT_SOURCE_DIR}/source/mame")
set(XDVDFS "${CMAKE_CURRENT_SOURCE_DIR}/source/xdvdfs")

# ---------------------------------------------------------------------------
# chdman: MAME tools/chdman plus the libraries it needs (mirrors
# build\vs2022 chdman_dll.vcxproj and its ProjectReferences).
# ---------------------------------------------------------------------------

file(GLOB UTIL_SRC CONFIGURE_DEPENDS "${MAME}/src/lib/util/*.cpp")

set(ZLIB_SRC
  adler32.c compress.c crc32.c deflate.c inffast.c inflate.c infback.c
  inftrees.c trees.c uncompr.c zutil.c)
list(TRANSFORM ZLIB_SRC PREPEND "${MAME}/3rdparty/zlib/")

file(GLOB ZSTD_SRC CONFIGURE_DEPENDS
  "${MAME}/3rdparty/zstd/lib/common/*.c"
  "${MAME}/3rdparty/zstd/lib/compress/*.c"
  "${MAME}/3rdparty/zstd/lib/decompress/*.c")

set(LZMA_SRC
  7zAlloc.c 7zArcIn.c 7zBuf.c 7zBuf2.c 7zCrc.c 7zCrcOpt.c 7zDec.c 7zFile.c
  7zStream.c Aes.c AesOpt.c Alloc.c Bcj2.c Bra.c Bra86.c BraIA64.c CpuArch.c
  Delta.c LzFind.c LzFindOpt.c Lzma2Dec.c LzmaDec.c LzmaEnc.c Ppmd7.c Ppmd7Dec.c
  Sha256.c Sha256Opt.c Sort.c LzFindMt.c Threads.c)
list(TRANSFORM LZMA_SRC PREPEND "${MAME}/3rdparty/lzma/C/")

set(FLAC_SRC
  bitmath.c bitreader.c bitwriter.c cpu.c crc.c fixed.c float.c format.c lpc.c
  md5.c memory.c stream_decoder.c stream_encoder.c stream_encoder_framing.c
  window.c)
list(TRANSFORM FLAC_SRC PREPEND "${MAME}/3rdparty/flac/src/libFLAC/")

set(EXPAT_SRC xmlparse.c xmlrole.c xmltok.c)
list(TRANSFORM EXPAT_SRC PREPEND "${MAME}/3rdparty/expat/lib/")

set(OSD_SRC
  ${MAME}/src/osd/osdcore.cpp
  ${MAME}/src/osd/asio.cpp
  ${MAME}/src/osd/strconv.cpp
  ${MAME}/src/osd/osdsync.cpp)

set(CHDMAN_DEFINITIONS
  LSB_FIRST CRLF=3 FLAC__NO_DLL PUGIXML_HEADER_ONLY XML_STATIC
  _FILE_OFFSET_BITS=64 HAVE_LROUND=1 FLAC__HAS_OGG=0
  "PACKAGE_VERSION=\"1.4.3\"" "SIZE_T_MAX=((size_t)-1)"
  XML_GE=1 XML_CONTEXT_BYTES=1024 ZSTD_DISABLE_ASM ZLIB_CONST UTF8PROC_STATIC)

if(WIN32)
  list(APPEND OSD_SRC
	${MAME}/src/osd/windows/winutf8.cpp
	${MAME}/src/osd/windows/winutil.cpp
	${MAME}/src/osd/modules/osdmodule.cpp
	${MAME}/src/osd/modules/file/windir.cpp
	${MAME}/src/osd/modules/file/winfile.cpp
	${MAME}/src/osd/modules/file/winptty.cpp
	${MAME}/src/osd/modules/file/winsocket.cpp
	${MAME}/src/osd/modules/lib/osdlib_win32.cpp)
  list(APPEND FLAC_SRC ${MAME}/3rdparty/flac/src/share/win_utf8_io/win_utf8_io.c)
  list(APPEND EXPAT_SRC ${MAME}/3rdparty/expat/lib/random_rand_s.c)
  # Matches MAME's vs2022 projects (ocore_windows in particular).
  list(APPEND CHDMAN_DEFINITIONS
    OSD_WINDOWS UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX
    WINVER=0x0A00 _WIN32_WINNT=0x0A00 USE_SDL=0
    _CRT_NONSTDC_NO_DEPRECATE _CRT_SECURE_NO_DEPRECATE
    _CRT_STDIO_LEGACY_WIDE_SPECIFIERS)
else()
  list(APPEND OSD_SRC
	${MAME}/src/osd/modules/file/posixdir.cpp
	${MAME}/src/osd/modules/file/posixfile.cpp
	${MAME}/src/osd/modules/file/posixsocket.cpp
	${MAME}/src/osd/modules/file/posixptty.cpp)
  list(APPEND CHDMAN_DEFINITIONS XML_DEV_URANDOM)
endif()

add_library(chdman_core STATIC
  ${UTIL_SRC}
  ${ZLIB_SRC}
  ${ZSTD_SRC}
  ${LZMA_SRC}
  ${FLAC_SRC}
  ${EXPAT_SRC}
  ${MAME}/3rdparty/utf8proc/utf8proc.c
  ${OSD_SRC}
  ${MAME}/src/tools/chdman_dll.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/build/cli/chdman_platform.cpp)

target_include_directories(chdman_core PRIVATE
  ${MAME}/src
  ${MAME}/src/lib
  ${MAME}/src/lib/util
  ${MAME}/src/lib/formats
  ${MAME}/src/osd
  ${MAME}/src/osd/modules
  ${MAME}/src/tools
  ${MAME}/3rdparty
  ${MAME}/3rdparty/zlib
  ${MAME}/3rdparty/zstd/lib
  ${MAME}/3rdparty/lzma/C
  ${MAME}/3rdparty/flac/include
  ${MAME}/3rdparty/flac/src/libFLAC/include
  ${MAME}/3rdparty/expat/lib
  ${MAME}/3rdparty/utf8proc
  ${MAME}/3rdparty/pugixml
  ${MAME}/3rdparty/asio/include
  ${MAME}/3rdparty/nanosvg/src
  ${MAME}/3rdparty/aes128cbc ${MAME}/3rdparty/aes192cbc ${MAME}/3rdparty/aes256cbc
  ${MAME}/3rdparty/aes128ecb ${MAME}/3rdparty/aes192ecb ${MAME}/3rdparty/aes256ecb)

if(WIN32)
  target_include_directories(chdman_core PRIVATE
    ${MAME}/src/emu ${MAME}/src/osd/windows ${MAME}/src/osd/modules/file)
endif()
if(MSVC)
  target_compile_options(chdman_core PRIVATE
    /bigobj /utf-8 /Zc:preprocessor /Zc:__cplusplus
    /wd4018 /wd4060 /wd4065 /wd4100 /wd4127 /wd4146 /wd4201 /wd4244 /wd4245
    /wd4250 /wd4267 /wd4305 /wd4310 /wd4319 /wd4324 /wd4334 /wd4389 /wd4456
    /wd4457 /wd4458 /wd4459 /wd4611 /wd4646 /wd4701 /wd4702 /wd4805 /wd4806
    /wd4996)
endif()

target_compile_definitions(chdman_core PRIVATE
  ${CHDMAN_DEFINITIONS}
  "EMUCOMPRESS_VERSION_STRING=\"${PROJECT_VERSION}\"")

# MAME's archiver.cpp relies on a GCC-only relaxation of const checks.
target_compile_options(chdman_core PRIVATE
  $<$<AND:$<COMPILE_LANGUAGE:CXX>,$<CXX_COMPILER_ID:GNU>>:-fpermissive>)

target_link_libraries(chdman_core PUBLIC Threads::Threads)
if(WIN32)
  target_link_libraries(chdman_core PUBLIC shlwapi ws2_32)
endif()

# ---------------------------------------------------------------------------
# xdvdfs: Rust FFI built with cargo (source\xdvdfs\xdvdfs-ffi).
# ---------------------------------------------------------------------------

if(WIN32)
  set(XDVDFS_STATIC_LIB "${XDVDFS}/target/release/xdvdfs_ffi.lib")
  # synchronization: WaitOnAddress, used by the Rust standard library.
  set(XDVDFS_NATIVE_LIBS ws2_32 userenv bcrypt advapi32 ntdll kernel32 synchronization)
elseif(APPLE)
  set(XDVDFS_STATIC_LIB "${XDVDFS}/target/release/libxdvdfs_ffi.a")
  set(XDVDFS_NATIVE_LIBS "-liconv" "-framework CoreFoundation" "-framework Security")
else()
  set(XDVDFS_STATIC_LIB "${XDVDFS}/target/release/libxdvdfs_ffi.a")
  set(XDVDFS_NATIVE_LIBS dl m pthread gcc_s util rt)
endif()

find_program(CARGO_EXECUTABLE cargo REQUIRED
  DOC "Rust cargo, required to build the xdvdfs FFI (https://rustup.rs)")

file(GLOB_RECURSE XDVDFS_RUST_SRC CONFIGURE_DEPENDS
  "${XDVDFS}/xdvdfs-core/src/*.rs"
  "${XDVDFS}/xdvdfs-ffi/src/*.rs")

add_custom_command(
  OUTPUT "${XDVDFS_STATIC_LIB}"
  COMMAND "${CARGO_EXECUTABLE}" build --release -p xdvdfs-ffi
  WORKING_DIRECTORY "${XDVDFS}"
  DEPENDS ${XDVDFS_RUST_SRC} "${XDVDFS}/Cargo.toml" "${XDVDFS}/xdvdfs-ffi/Cargo.toml"
  COMMENT "Building xdvdfs (Rust)"
  VERBATIM)
add_custom_target(xdvdfs_ffi_build DEPENDS "${XDVDFS_STATIC_LIB}")

add_library(xdvdfs_ffi INTERFACE)
target_include_directories(xdvdfs_ffi INTERFACE "${XDVDFS}/include")
target_link_libraries(xdvdfs_ffi INTERFACE "${XDVDFS_STATIC_LIB}" ${XDVDFS_NATIVE_LIBS})

# ---------------------------------------------------------------------------
# DolphinRVZ: Dolphin's DiscIO (RVZ, WIA, GCZ). Off by default because the
# Dolphin build is large. Enable with -DEMUCOMPRESS_BUILD_DOLPHIN=ON.
# The options match source\dolphin\README (DolphinRVZ.dll build).
# ---------------------------------------------------------------------------

option(EMUCOMPRESS_BUILD_DOLPHIN "Build DolphinRVZ from source\\dolphin (RVZ, WIA, GCZ)" OFF)

if(EMUCOMPRESS_BUILD_DOLPHIN)
  include(ExternalProject)

  # Dolphin is built as its own top-level project: its Core target expects
  # CMAKE_SOURCE_DIR to be the Dolphin checkout (Data\Sys\ApprovedInis.json).
  set(DOLPHIN_SRC "${CMAKE_CURRENT_SOURCE_DIR}/source/dolphin")
  set(DOLPHIN_BIN "${CMAKE_BINARY_DIR}/dolphin")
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
  if(WIN32)
    set(DOLPHIN_RVZ_LIB "${DOLPHIN_BIN}/Binaries/DolphinRVZ.dll")
    set(DOLPHIN_RVZ_IMPLIB "${DOLPHIN_BIN}/Source/Core/DiscIO/DolphinRVZ.lib")
  elseif(APPLE)
    set(DOLPHIN_RVZ_LIB "${DOLPHIN_BIN}/Binaries/libDolphinRVZ.dylib")
  else()
    set(DOLPHIN_RVZ_LIB "${DOLPHIN_BIN}/Binaries/libDolphinRVZ.so")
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

  add_library(dolphin-rvz SHARED IMPORTED GLOBAL)
  set_target_properties(dolphin-rvz PROPERTIES IMPORTED_LOCATION "${DOLPHIN_RVZ_LIB}")
  if(WIN32)
    set_target_properties(dolphin-rvz PROPERTIES IMPORTED_IMPLIB "${DOLPHIN_RVZ_IMPLIB}")
    foreach(config IN LISTS CMAKE_CONFIGURATION_TYPES)
      string(TOUPPER "${config}" config_upper)
      set_target_properties(dolphin-rvz PROPERTIES IMPORTED_IMPLIB_${config_upper}
        "${DOLPHIN_BIN}/Source/Core/DiscIO/${config}/DolphinRVZ.lib")
    endforeach()
  endif()
endif()

# ---------------------------------------------------------------------------
# emucompress-cli: chdman and xdvdfs without any runtime DLL loading.
# ---------------------------------------------------------------------------

add_executable(emucompress-cli build/cli/emucompress_cli.cpp)
target_compile_definitions(emucompress-cli PRIVATE
  "EMUCOMPRESS_VERSION_STRING=\"${PROJECT_VERSION}\"")
target_link_libraries(emucompress-cli PRIVATE chdman_core xdvdfs_ffi)
add_dependencies(emucompress-cli xdvdfs_ffi_build)

if(EMUCOMPRESS_BUILD_DOLPHIN)
  target_compile_definitions(emucompress-cli PRIVATE EMUCOMPRESS_WITH_DOLPHIN=1)
  target_include_directories(emucompress-cli PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/source/dolphin/Source/Core/DiscIO")
  target_link_libraries(emucompress-cli PRIVATE dolphin-rvz)
  add_dependencies(emucompress-cli dolphin_build)
  if(WIN32)
    add_custom_command(TARGET emucompress-cli POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E copy_if_different "${DOLPHIN_RVZ_LIB}" $<TARGET_FILE_DIR:emucompress-cli>
      VERBATIM)
    install(FILES "${DOLPHIN_RVZ_LIB}" DESTINATION bin)
  else()
    # Find libDolphinRVZ in the Dolphin build tree, or in ../lib once installed.
    set_target_properties(emucompress-cli PROPERTIES
      BUILD_RPATH "${DOLPHIN_BIN}/Binaries"
      INSTALL_RPATH "$<IF:$<PLATFORM_ID:Darwin>,@loader_path/../lib,$ORIGIN/../lib>")
    install(FILES "${DOLPHIN_RVZ_LIB}" DESTINATION lib)
  endif()
endif()

install(TARGETS emucompress-cli RUNTIME DESTINATION bin)

# ---------------------------------------------------------------------------
# emucompress-qt: native Qt 6 GUI (macOS, Linux, Windows) with the same
# operations as the Win32 GUI. It links chdman, xdvdfs, ZArchive and, when
# enabled, DolphinRVZ directly. Qt itself is linked dynamically (LGPL-3.0).
# ---------------------------------------------------------------------------

if(EMUCOMPRESS_BUILD_QT_GUI)
  find_package(Qt6 6.5 QUIET COMPONENTS Widgets)
  if(Qt6_FOUND)
	set(ZARCHIVE "${CMAKE_CURRENT_SOURCE_DIR}/source/zarchive")
	add_executable(emucompress-qt MACOSX_BUNDLE WIN32
	  build/qt/main.cpp
	  build/qt/main_window.cpp
	  build/qt/main_window.h
	  build/qt/conversion_jobs.cpp
	  build/qt/conversion_jobs.h
	  ${ZARCHIVE}/src/zarchivewriter.cpp
	  ${ZARCHIVE}/src/zarchivereader.cpp
	  ${ZARCHIVE}/src/sha_256.c)
	set_target_properties(emucompress-qt PROPERTIES AUTOMOC ON AUTORCC ON)
	target_compile_definitions(emucompress-qt PRIVATE
	  "EMUCOMPRESS_VERSION_STRING=\"${PROJECT_VERSION}\"")
	target_include_directories(emucompress-qt PRIVATE
	  ${ZARCHIVE}/include
	  ${MAME}/3rdparty/zstd/lib)
	if(MSVC)
	  target_compile_options(emucompress-qt PRIVATE /utf-8)
	endif()
	target_link_libraries(emucompress-qt PRIVATE Qt6::Widgets chdman_core xdvdfs_ffi)
	add_dependencies(emucompress-qt xdvdfs_ffi_build)

	qt_add_resources(emucompress-qt emucompress_resources
	  PREFIX /
	  BASE build
	  FILES build/emucompress_icon.png)
	if(APPLE)
	  # Without a bundle identifier macOS does not show the native file dialogs.
	  set_target_properties(emucompress-qt PROPERTIES
		MACOSX_BUNDLE_GUI_IDENTIFIER io.github.chrisis123.emucompress
		MACOSX_BUNDLE_BUNDLE_NAME emucompress
		MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
		MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION}
		MACOSX_BUNDLE_ICON_FILE emucompress_icon.icns)
	  set(EMUCOMPRESS_ICNS "${CMAKE_CURRENT_BINARY_DIR}/emucompress_icon.icns")
	  add_custom_command(OUTPUT ${EMUCOMPRESS_ICNS}
		COMMAND sips -s format icns "${CMAKE_CURRENT_SOURCE_DIR}/build/emucompress_icon.png" --out ${EMUCOMPRESS_ICNS}
		DEPENDS build/emucompress_icon.png
		VERBATIM)
	  set_source_files_properties(${EMUCOMPRESS_ICNS} PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
	  target_sources(emucompress-qt PRIVATE ${EMUCOMPRESS_ICNS})
	endif()
	if(WIN32)
	  target_sources(emucompress-qt PRIVATE build/emucompress_gui.rc)
	elseif(NOT APPLE)
	  # Keep the static libraries' symbols (zlib, expat) from overriding the system copies Qt uses.
	  target_link_options(emucompress-qt PRIVATE "LINKER:--exclude-libs,ALL")
	endif()

	if(EMUCOMPRESS_BUILD_DOLPHIN)
	  target_compile_definitions(emucompress-qt PRIVATE EMUCOMPRESS_WITH_DOLPHIN=1)
	  target_include_directories(emucompress-qt PRIVATE
		"${CMAKE_CURRENT_SOURCE_DIR}/source/dolphin/Source/Core/DiscIO")
	  target_link_libraries(emucompress-qt PRIVATE dolphin-rvz)
	  add_dependencies(emucompress-qt dolphin_build)
	  if(WIN32)
		add_custom_command(TARGET emucompress-qt POST_BUILD
		  COMMAND ${CMAKE_COMMAND} -E copy_if_different "${DOLPHIN_RVZ_LIB}" $<TARGET_FILE_DIR:emucompress-qt>
		  VERBATIM)
	  else()
		set_target_properties(emucompress-qt PROPERTIES
		  BUILD_RPATH "${DOLPHIN_BIN}/Binaries"
		  INSTALL_RPATH "$<IF:$<PLATFORM_ID:Darwin>,@executable_path/../Frameworks,$ORIGIN/../lib>")
		if(APPLE)
		  install(FILES "${DOLPHIN_RVZ_LIB}" DESTINATION emucompress-qt.app/Contents/Frameworks)
		endif()
	  endif()
	endif()

	# README, LICENSE and third-party notices must travel with the binaries.
	# In a macOS bundle they belong in Resources; Contents/MacOS is for code.
	if(APPLE)
	  set(EMUCOMPRESS_GUI_DOC_BUILD_DIR $<TARGET_BUNDLE_CONTENT_DIR:emucompress-qt>/Resources)
	else()
	  set(EMUCOMPRESS_GUI_DOC_BUILD_DIR $<TARGET_FILE_DIR:emucompress-qt>)
	endif()
	add_custom_command(TARGET emucompress-qt POST_BUILD
	  COMMAND ${CMAKE_COMMAND} -E make_directory ${EMUCOMPRESS_GUI_DOC_BUILD_DIR}
	  COMMAND ${CMAKE_COMMAND} -E copy_if_different
		"${CMAKE_CURRENT_SOURCE_DIR}/build/README.md"
		"${CMAKE_CURRENT_SOURCE_DIR}/LICENSE"
		"${CMAKE_CURRENT_SOURCE_DIR}/THIRD_PARTY_NOTICES.md"
		${EMUCOMPRESS_GUI_DOC_BUILD_DIR}
	  COMMAND ${CMAKE_COMMAND} -E copy_directory
		"${CMAKE_CURRENT_SOURCE_DIR}/LICENSES" ${EMUCOMPRESS_GUI_DOC_BUILD_DIR}/LICENSES
	  VERBATIM)

	install(TARGETS emucompress-qt
	  BUNDLE DESTINATION .
	  RUNTIME DESTINATION bin)
	if(APPLE)
	  set(EMUCOMPRESS_GUI_DOC_DIR emucompress-qt.app/Contents/Resources)
	else()
	  set(EMUCOMPRESS_GUI_DOC_DIR bin)
	endif()
	install(FILES build/README.md LICENSE THIRD_PARTY_NOTICES.md DESTINATION ${EMUCOMPRESS_GUI_DOC_DIR})
	install(DIRECTORY LICENSES DESTINATION ${EMUCOMPRESS_GUI_DOC_DIR})
  else()
	message(STATUS "Qt 6 Widgets not found; emucompress-qt will not be built. "
				   "Set Qt6_DIR or CMAKE_PREFIX_PATH, or install Qt 6.5+ to build it.")
  endif()
endif()
