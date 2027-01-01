# Copyright (C) 2026-2027 chrisis123 and emucompress contributors
# SPDX-License-Identifier: GPL-2.0-or-later
#
# Cross-platform build for the emucompress command line tool and the optional
# Qt GUI. The Win32 GUI keeps its Visual Studio project in build\ and is not
# part of this build apart from the DLLs it loads (chdman, DolphinRVZ).

cmake_minimum_required(VERSION 3.20)

project(emucompress VERSION 0.82 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# Compile the files of a project in parallel with the Visual Studio generator.
if(CMAKE_GENERATOR MATCHES "Visual Studio")
  add_compile_options(/MP)
endif()

option(EMUCOMPRESS_BUILD_QT_GUI "Build the Qt 6 GUI when Qt 6 Widgets is found" ON)

find_package(Threads REQUIRED)

set(MAME "${CMAKE_CURRENT_SOURCE_DIR}/source/mame")
set(XDVDFS "${CMAKE_CURRENT_SOURCE_DIR}/source/xdvdfs")

# ---------------------------------------------------------------------------
# chdman: MAME tools/chdman plus the libraries it needs (mirrors
# build\vs2022 chdman_dll.vcxproj and its ProjectReferences).
# ---------------------------------------------------------------------------

# Only the MAME sources that chdman uses. If a MAME update adds a dependency,
# linking fails with unresolved symbols; add the missing file here.
set(UTIL_SRC
  avhuff.cpp aviio.cpp bitmap.cpp cdrom.cpp chd.cpp chdcodec.cpp corefile.cpp
  corestr.cpp flac.cpp hashing.cpp huffman.cpp ioprocs.cpp ioprocsstream.cpp
  md5.cpp palette.cpp path.cpp strformat.cpp timeconv.cpp unicode.cpp
  vbiparse.cpp)
list(TRANSFORM UTIL_SRC PREPEND "${MAME}/src/lib/util/")

set(ZLIB_SRC
  adler32.c crc32.c deflate.c inffast.c inflate.c inftrees.c trees.c zutil.c)
list(TRANSFORM ZLIB_SRC PREPEND "${MAME}/3rdparty/zlib/")

file(GLOB ZSTD_SRC CONFIGURE_DEPENDS
  "${MAME}/3rdparty/zstd/lib/common/*.c"
  "${MAME}/3rdparty/zstd/lib/compress/*.c"
  "${MAME}/3rdparty/zstd/lib/decompress/*.c")

set(LZMA_SRC
  CpuArch.c LzFind.c LzFindMt.c LzFindOpt.c LzmaDec.c LzmaEnc.c Threads.c)
list(TRANSFORM LZMA_SRC PREPEND "${MAME}/3rdparty/lzma/C/")

set(FLAC_SRC
  bitmath.c bitreader.c bitwriter.c cpu.c crc.c fixed.c float.c format.c lpc.c
  md5.c memory.c stream_decoder.c stream_encoder.c stream_encoder_framing.c
  window.c)
list(TRANSFORM FLAC_SRC PREPEND "${MAME}/3rdparty/flac/src/libFLAC/")

set(OSD_SRC
  ${MAME}/src/osd/osdcore.cpp
  ${MAME}/src/osd/strconv.cpp
  ${MAME}/src/osd/osdsync.cpp)

set(CHDMAN_DEFINITIONS
  LSB_FIRST CRLF=3 FLAC__NO_DLL
  _FILE_OFFSET_BITS=64 HAVE_LROUND=1 FLAC__HAS_OGG=0
  "PACKAGE_VERSION=\"1.5.0\"" "SIZE_T_MAX=((size_t)-1)"
  ZSTD_DISABLE_ASM ZLIB_CONST UTF8PROC_STATIC)

if(WIN32)
  list(APPEND OSD_SRC
	${MAME}/src/osd/windows/winutf8.cpp
	${MAME}/src/osd/windows/winutil.cpp
	${MAME}/src/osd/modules/file/winfile.cpp
	${MAME}/src/osd/modules/file/winptty.cpp
	${MAME}/src/osd/modules/file/winsocket.cpp
	${MAME}/src/osd/modules/lib/osdlib_win32.cpp)
  list(APPEND FLAC_SRC ${MAME}/3rdparty/flac/src/share/win_utf8_io/win_utf8_io.c)
  # Matches MAME's vs2022 projects (ocore_windows in particular).
  list(APPEND CHDMAN_DEFINITIONS
    OSD_WINDOWS UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX
    WINVER=0x0A00 _WIN32_WINNT=0x0A00 USE_SDL=0
    _CRT_NONSTDC_NO_DEPRECATE _CRT_SECURE_NO_DEPRECATE
    _CRT_STDIO_LEGACY_WIDE_SPECIFIERS)
else()
  # FLAC's compat.h otherwise redefines fseeko/ftello, clashing with stdio.h.
  list(APPEND CHDMAN_DEFINITIONS HAVE_FSEEKO=1)
  list(APPEND OSD_SRC
	${MAME}/src/osd/modules/file/posixfile.cpp
	${MAME}/src/osd/modules/file/posixsocket.cpp
	${MAME}/src/osd/modules/file/posixptty.cpp)
endif()

add_library(chdman_core STATIC
  ${UTIL_SRC}
  ${ZLIB_SRC}
  ${ZSTD_SRC}
  ${LZMA_SRC}
  ${FLAC_SRC}
  ${MAME}/3rdparty/utf8proc/utf8proc.c
  ${OSD_SRC}
  ${MAME}/src/tools/chdman_dll.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/build/cli/chdman_platform.cpp)

target_include_directories(chdman_core PRIVATE
  ${MAME}/src
  ${MAME}/src/lib
  ${MAME}/src/lib/util
  ${MAME}/src/osd
  ${MAME}/src/osd/modules
  ${MAME}/src/tools
  ${MAME}/3rdparty
  ${MAME}/3rdparty/zlib
  ${MAME}/3rdparty/zstd/lib
  ${MAME}/3rdparty/lzma/C
  ${MAME}/3rdparty/flac/include
  ${MAME}/3rdparty/flac/src/libFLAC/include
  ${MAME}/3rdparty/utf8proc)

if(WIN32)
  target_include_directories(chdman_core PRIVATE
    ${MAME}/src/osd/windows ${MAME}/src/osd/modules/file)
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

target_link_libraries(chdman_core PUBLIC Threads::Threads)
if(WIN32)
  target_link_libraries(chdman_core PUBLIC shlwapi ws2_32)
endif()

# chdman.dll for the Win32 GUI.
option(EMUCOMPRESS_BUILD_CHDMAN_DLL "Build chdman.dll for the Win32 GUI (Windows only)" ${WIN32})
if(WIN32 AND EMUCOMPRESS_BUILD_CHDMAN_DLL)
  add_library(chdman_dll SHARED build/cli/chdman_platform.cpp)
  set_target_properties(chdman_dll PROPERTIES OUTPUT_NAME chdman)
  target_compile_definitions(chdman_dll PRIVATE
    "EMUCOMPRESS_VERSION_STRING=\"${PROJECT_VERSION}\"")
  target_link_libraries(chdman_dll PRIVATE chdman_core)
  # Pull in chdman_dll.cpp from the static library; it exports the function.
  target_link_options(chdman_dll PRIVATE /INCLUDE:chdman_execute)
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
# DolphinRVZ: Dolphin's DiscIO (RVZ, WIA, GCZ), built by source\dolphin-rvz
# from the Dolphin submodule (.github\scripts\fetch-dolphin.sh).
# ---------------------------------------------------------------------------

option(EMUCOMPRESS_BUILD_DOLPHIN "Build DolphinRVZ from source\\dolphin (RVZ, WIA, GCZ)" OFF)

if(EMUCOMPRESS_BUILD_DOLPHIN)
  add_subdirectory(source/dolphin-rvz EXCLUDE_FROM_ALL)
endif()

# ---------------------------------------------------------------------------
# ZArchive (ZAR and WUA) and the Wii U conversions. zstd comes from chdman_core.
# ---------------------------------------------------------------------------

set(ZARCHIVE "${CMAKE_CURRENT_SOURCE_DIR}/source/zarchive")
add_library(zarchive STATIC
  ${ZARCHIVE}/src/zarchivewriter.cpp
  ${ZARCHIVE}/src/zarchivereader.cpp
  ${ZARCHIVE}/src/sha_256.c)
target_include_directories(zarchive
  PUBLIC ${ZARCHIVE}/include
  PRIVATE ${MAME}/3rdparty/zstd/lib)
target_link_libraries(zarchive PUBLIC chdman_core)

add_library(wiiu STATIC source/wiiu/wua.cpp source/wiiu/wux.cpp)
target_include_directories(wiiu
  PUBLIC source/wiiu
  PRIVATE ${ZARCHIVE}/src)
target_link_libraries(wiiu PUBLIC zarchive)
if(MSVC)
  target_compile_options(wiiu PRIVATE /utf-8)
endif()

# ---------------------------------------------------------------------------
# emucompress-cli: chdman, xdvdfs and Wii U conversions without runtime DLL loading.
# ---------------------------------------------------------------------------

add_executable(emucompress-cli build/cli/emucompress_cli.cpp)
target_compile_definitions(emucompress-cli PRIVATE
  "EMUCOMPRESS_VERSION_STRING=\"${PROJECT_VERSION}\"")
target_link_libraries(emucompress-cli PRIVATE wiiu chdman_core xdvdfs_ffi)
add_dependencies(emucompress-cli xdvdfs_ffi_build)

if(EMUCOMPRESS_BUILD_DOLPHIN)
  target_compile_definitions(emucompress-cli PRIVATE EMUCOMPRESS_WITH_DOLPHIN=1)
  target_link_libraries(emucompress-cli PRIVATE dolphin-rvz)
  if(WIN32)
    install(FILES $<TARGET_FILE:dolphin-rvz> DESTINATION bin)
  else()
    # Find libDolphinRVZ in ../lib once installed (CMake handles the build tree).
    set_target_properties(emucompress-cli PROPERTIES
      INSTALL_RPATH "$<IF:$<PLATFORM_ID:Darwin>,@loader_path/../lib,$ORIGIN/../lib>")
    install(FILES $<TARGET_FILE:dolphin-rvz> DESTINATION lib)
  endif()
endif()

install(TARGETS emucompress-cli RUNTIME DESTINATION bin)

# ---------------------------------------------------------------------------
# emucompress-qt: native Qt 6 GUI (macOS, Linux, Windows) with the same
# operations as the Win32 GUI. It links chdman, xdvdfs, ZArchive and, when
# enabled, DolphinRVZ directly. Qt itself is linked dynamically (LGPL-3.0).
# ---------------------------------------------------------------------------

if(EMUCOMPRESS_BUILD_QT_GUI)
  # 6.2 so that the Linux tar.gz can use the distribution's Qt.
  find_package(Qt6 6.2 QUIET COMPONENTS Widgets)
  if(Qt6_FOUND)
	add_executable(emucompress-qt MACOSX_BUNDLE WIN32
	  build/qt/main.cpp
	  build/qt/main_window.cpp
	  build/qt/main_window.h
	  build/qt/conversion_jobs.cpp
	  build/qt/conversion_jobs.h)
	set_target_properties(emucompress-qt PROPERTIES AUTOMOC ON AUTORCC ON)
	target_compile_definitions(emucompress-qt PRIVATE
	  "EMUCOMPRESS_VERSION_STRING=\"${PROJECT_VERSION}\"")
	if(MSVC)
	  target_compile_options(emucompress-qt PRIVATE /utf-8)
	endif()
	target_link_libraries(emucompress-qt PRIVATE Qt6::Widgets wiiu zarchive chdman_core xdvdfs_ffi)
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
	  # Keep the static libraries' symbols (zlib) from overriding the system copies Qt uses.
	  target_link_options(emucompress-qt PRIVATE "LINKER:--exclude-libs,ALL")
	endif()

	if(EMUCOMPRESS_BUILD_DOLPHIN)
	  target_compile_definitions(emucompress-qt PRIVATE EMUCOMPRESS_WITH_DOLPHIN=1)
	  target_link_libraries(emucompress-qt PRIVATE dolphin-rvz)
	  if(NOT WIN32)
		set_target_properties(emucompress-qt PROPERTIES
		  INSTALL_RPATH "$<IF:$<PLATFORM_ID:Darwin>,@executable_path/../Frameworks,$ORIGIN/../lib>")
		if(APPLE)
		  install(FILES $<TARGET_FILE:dolphin-rvz> DESTINATION emucompress-qt.app/Contents/Frameworks)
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
		"${CMAKE_CURRENT_SOURCE_DIR}/README.md"
		"${CMAKE_CURRENT_SOURCE_DIR}/README-TECHNICAL.md"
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
	install(FILES README.md README-TECHNICAL.md LICENSE THIRD_PARTY_NOTICES.md DESTINATION ${EMUCOMPRESS_GUI_DOC_DIR})
	install(DIRECTORY LICENSES DESTINATION ${EMUCOMPRESS_GUI_DOC_DIR})
  else()
	message(STATUS "Qt 6 Widgets not found; emucompress-qt will not be built. "
				   "Set Qt6_DIR or CMAKE_PREFIX_PATH, or install Qt 6.2+ to build it.")
  endif()
endif()
