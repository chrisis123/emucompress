# SPDX-License-Identifier: GPL-2.0-or-later
#
# DolphinRVZ: a shared library with the parts of Dolphin that read and write
# GameCube/Wii disc images (DiscIO), built from source\dolphin without Dolphin's
# own build system. Only the sources listed here are compiled; Dolphin's
# submodule stays unmodified.
#
# If a Dolphin update adds a dependency, linking fails (all platforms link with
# unresolved symbols disallowed); add the missing source file below.

set(DOLPHIN "${CMAKE_CURRENT_SOURCE_DIR}/../dolphin")
set(DOLPHIN_CORE "${DOLPHIN}/Source/Core")
set(DOLPHIN_EXT "${DOLPHIN}/Externals")

foreach(path IN ITEMS ${DOLPHIN_CORE}/DiscIO/Blob.cpp ${DOLPHIN_EXT}/fmt/fmt/src
					  ${DOLPHIN_EXT}/zstd/zstd/lib ${DOLPHIN_EXT}/bzip2/bzip2/bzlib.c)
  if(NOT EXISTS "${path}")
	message(FATAL_ERROR "Missing ${path}. Fetch Dolphin with .github/scripts/fetch-dolphin.sh.")
  endif()
endforeach()

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_C_VISIBILITY_PRESET hidden)
set(CMAKE_CXX_VISIBILITY_PRESET hidden)
set(CMAKE_VISIBILITY_INLINES_HIDDEN ON)

# ---------------------------------------------------------------------------
# liblzma and zlib-ng need platform checks, so use their own CMake projects at
# the exact commits that Dolphin pins in its Externals.
# ---------------------------------------------------------------------------

include(FetchContent)

function(dolphin_pinned_archive name wrapper repository)
  file(READ "${DOLPHIN_EXT}/${wrapper}/CMakeLists.txt" text)
  if(NOT text MATCHES "GIT_TAG[ \t]+([0-9a-f]+)")
	message(FATAL_ERROR "No pinned commit found in Externals/${wrapper}/CMakeLists.txt")
  endif()
  FetchContent_Declare(${name}
	URL "https://github.com/${repository}/archive/${CMAKE_MATCH_1}.tar.gz"
	DOWNLOAD_EXTRACT_TIMESTAMP TRUE
	EXCLUDE_FROM_ALL)
endfunction()

set(CMAKE_POLICY_DEFAULT_CMP0077 NEW)
set(BUILD_SHARED_LIBS OFF)
set(BUILD_TESTING OFF)
set(SKIP_INSTALL_ALL ON)

# Only liblzma with the LZMA1/LZMA2 filters used by DiscIO.
foreach(option IN ITEMS XZ_NLS XZ_DOC XZ_DOXYGEN XZ_TOOL_XZ XZ_TOOL_XZDEC XZ_TOOL_LZMADEC
						XZ_TOOL_LZMAINFO XZ_TOOL_SCRIPTS XZ_TOOL_SYMLINKS XZ_TOOL_SYMLINKS_LZMA
						XZ_MICROLZMA_ENCODER XZ_MICROLZMA_DECODER XZ_LZIP_DECODER)
  set(${option} OFF)
endforeach()
set(XZ_ENCODERS "lzma1;lzma2")
set(XZ_DECODERS "lzma1;lzma2")

set(ZLIB_COMPAT ON)
set(WITH_GTEST OFF)

dolphin_pinned_archive(xz liblzma tukaani-project/xz)
dolphin_pinned_archive(zlib-ng zlib-ng zlib-ng/zlib-ng)
FetchContent_MakeAvailable(xz zlib-ng)

# ---------------------------------------------------------------------------
# The other externals are compiled directly from Dolphin's copies.
# ---------------------------------------------------------------------------

file(GLOB ZSTD_SRC CONFIGURE_DEPENDS
  "${DOLPHIN_EXT}/zstd/zstd/lib/common/*.c"
  "${DOLPHIN_EXT}/zstd/zstd/lib/compress/*.c"
  "${DOLPHIN_EXT}/zstd/zstd/lib/decompress/*.c")

set(BZIP2_SRC blocksort.c huffman.c crctable.c randtable.c compress.c decompress.c bzlib.c)
list(TRANSFORM BZIP2_SRC PREPEND "${DOLPHIN_EXT}/bzip2/bzip2/")

set(MBEDTLS_SRC
  aes.c aesni.c bignum.c constant_time.c entropy.c entropy_poll.c hmac_drbg.c md.c
  md5.c oid.c platform.c platform_util.c ripemd160.c rsa.c rsa_internal.c sha1.c
  sha256.c sha512.c timing.c)
list(TRANSFORM MBEDTLS_SRC PREPEND "${DOLPHIN_EXT}/mbedtls/library/")

set(DISCIO_SRC
  Blob.cpp CISOBlob.cpp CachedBlob.cpp CompressedBlob.cpp DirectoryBlob.cpp
  DiscScrubber.cpp DiscUtils.cpp Enums.cpp FileBlob.cpp FileSystemGCWii.cpp
  Filesystem.cpp LaggedFibonacciGenerator.cpp NFSBlob.cpp ScrubbedBlob.cpp
  DiscExtractor.cpp SplitFileBlob.cpp TGCBlob.cpp Volume.cpp VolumeDisc.cpp VolumeGC.cpp
  VolumeWad.cpp VolumeWii.cpp WbfsBlob.cpp WIABlob.cpp WIACompression.cpp
  WiiEncryptionCache.cpp WiiSaveBanner.cpp)
list(TRANSFORM DISCIO_SRC PREPEND "${DOLPHIN_CORE}/DiscIO/")

set(CORE_SRC IOS/ES/Formats.cpp IOS/IOSC.cpp)
list(TRANSFORM CORE_SRC PREPEND "${DOLPHIN_CORE}/Core/")

set(COMMON_SRC
  ColorUtil.cpp CommonFuncs.cpp Config/Config.cpp Config/ConfigInfo.cpp
  Config/Layer.cpp Crypto/AES.cpp Crypto/SHA1.cpp Crypto/bn.cpp Crypto/ec.cpp
  DirectIOFile.cpp FileUtil.cpp Hash.cpp IOFile.cpp MsgHandler.cpp NandPaths.cpp
  Random.cpp StringUtil.cpp)
list(TRANSFORM COMMON_SRC PREPEND "${DOLPHIN_CORE}/Common/")

if(CMAKE_SYSTEM_PROCESSOR MATCHES "x64|x86_64|amd64|AMD64")
  set(ARCH_X86 TRUE)
elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "aarch64|arm64|ARM64")
  set(ARCH_ARM TRUE)
endif()
# CMake reports the host processor, so follow the requested target architecture.
if(CMAKE_GENERATOR_PLATFORM MATCHES "ARM64" OR CMAKE_OSX_ARCHITECTURES STREQUAL "arm64")
  set(ARCH_X86 FALSE)
  set(ARCH_ARM TRUE)
elseif(CMAKE_GENERATOR_PLATFORM MATCHES "x64" OR CMAKE_OSX_ARCHITECTURES STREQUAL "x86_64")
  set(ARCH_X86 TRUE)
  set(ARCH_ARM FALSE)
endif()

if(ARCH_X86)
  list(APPEND COMMON_SRC ${DOLPHIN_CORE}/Common/x64CPUDetect.cpp)
elseif(ARCH_ARM)
  list(APPEND COMMON_SRC ${DOLPHIN_CORE}/Common/ArmCPUDetect.cpp)
  if(WIN32)
    # ArmCPUDetect.cpp reads the CPU features from the registry on Windows.
    list(APPEND COMMON_SRC ${DOLPHIN_CORE}/Common/WindowsRegistry.cpp)
  endif()
else()
  message(FATAL_ERROR "DolphinRVZ supports x86-64 and ARM64 only")
endif()
if(WIN32)
  list(APPEND COMMON_SRC ${DOLPHIN_CORE}/Common/MemArenaWin.cpp
    ${DOLPHIN_CORE}/Common/DynamicLibrary.cpp)
elseif(APPLE)
  # FileUtil.cpp uses DynamicLibrary on macOS.
  list(APPEND COMMON_SRC ${DOLPHIN_CORE}/Common/MemArenaDarwin.cpp
    ${DOLPHIN_CORE}/Common/DynamicLibrary.cpp)
else()
  list(APPEND COMMON_SRC ${DOLPHIN_CORE}/Common/MemArenaUnix.cpp)
endif()

if(ARCH_X86 AND NOT MSVC)
  enable_language(ASM)
  list(APPEND ZSTD_SRC "${DOLPHIN_EXT}/zstd/zstd/lib/decompress/huf_decompress_amd64.S")
endif()

add_library(dolphin-rvz SHARED
  DolphinRVZ.cpp
  DolphinRVZ.h
  DolphinStubs.cpp
  ${DISCIO_SRC}
  ${CORE_SRC}
  ${COMMON_SRC}
  ${DOLPHIN_EXT}/fmt/fmt/src/format.cc
  ${ZSTD_SRC}
  ${BZIP2_SRC}
  ${MBEDTLS_SRC})
set_target_properties(dolphin-rvz PROPERTIES OUTPUT_NAME DolphinRVZ
  # Next to emucompress-cli.exe and emucompress-qt.exe on Windows.
  RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})

# The exported C API header.
target_include_directories(dolphin-rvz
  PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}
  PRIVATE
	${DOLPHIN_CORE}
	${DOLPHIN_EXT}/fmt/fmt/include
	${DOLPHIN_EXT}/zstd/zstd/lib
	${DOLPHIN_EXT}/bzip2/bzip2
	${DOLPHIN_EXT}/mbedtls/include)
target_link_libraries(dolphin-rvz PRIVATE liblzma zlib-ng Threads::Threads)
target_include_directories(dolphin-rvz PRIVATE
  ${xz_SOURCE_DIR}/src/liblzma/api
  ${zlib-ng_BINARY_DIR}
  ${zlib-ng_SOURCE_DIR})

target_compile_definitions(dolphin-rvz PRIVATE
  _ARCH_64=1
  # Only used by Dolphin's user directory code, which DolphinRVZ never calls.
  "DATA_DIR=\"\""
  # Keep the bundled zstd out of the library's exports.
  ZSTDLIB_VISIBLE= ZSTDERRORLIB_VISIBLE= ZDICTLIB_VISIBLE=
  $<$<BOOL:${ARCH_X86}>:_M_X86_64=1>
  $<$<BOOL:${ARCH_ARM}>:_M_ARM_64=1>
  $<$<CONFIG:Debug>:_DEBUG>)

if(WIN32)
  target_compile_definitions(dolphin-rvz PRIVATE
	NOMINMAX UNICODE _UNICODE WIN32_LEAN_AND_MEAN _SCL_SECURE_NO_WARNINGS
	_CRT_SECURE_NO_WARNINGS _CRT_SECURE_NO_DEPRECATE _CRT_NONSTDC_NO_WARNINGS
	_SILENCE_CXX17_CODECVT_HEADER_DEPRECATION_WARNING)
  target_link_libraries(dolphin-rvz PRIVATE advapi32 shell32)
else()
  target_compile_definitions(dolphin-rvz PRIVATE
	_FILE_OFFSET_BITS=64 _LARGEFILE_SOURCE _DEFAULT_SOURCE)
endif()

if(MSVC)
  target_compile_options(dolphin-rvz PRIVATE
	/utf-8 /volatile:iso /fp:precise /Gy /Oi
	$<$<COMPILE_LANGUAGE:CXX>:/EHsc /GR- /Zc:__cplusplus,preprocessor,throwingNew /Zc:inline>
	/W0)
else()
  target_compile_options(dolphin-rvz PRIVATE
	-fno-strict-aliasing -w
	$<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions>)
  # Dolphin builds with -fno-exceptions, but the C API reports errors with try/catch.
  set_source_files_properties(DolphinRVZ.cpp PROPERTIES COMPILE_OPTIONS -fexceptions)
  if(ARCH_ARM AND NOT APPLE)
	# CRC32, AES and SHA-1 instructions, used only when the CPU reports them.
	target_compile_options(dolphin-rvz PRIVATE -march=armv8-a+crc+crypto)
  elseif(ARCH_X86 AND APPLE)
	target_compile_options(dolphin-rvz PRIVATE -mssse3 -march=core2)
  endif()
endif()

if(APPLE)
  target_compile_definitions(dolphin-rvz PRIVATE FMT_EXCEPTIONS=0)
  find_library(COREFOUNDATION_LIBRARY CoreFoundation)
  find_library(IOKIT_LIBRARY IOKit)
  find_library(ICONV_LIBRARY iconv REQUIRED)
  target_link_libraries(dolphin-rvz PRIVATE
    ${COREFOUNDATION_LIBRARY} ${IOKIT_LIBRARY} ${ICONV_LIBRARY})
  target_link_options(dolphin-rvz PRIVATE "LINKER:-dead_strip")
elseif(NOT WIN32)
  # Fail on missing sources, and keep the bundled zlib and zstd private so they
  # cannot be confused with other copies in the program or system.
  target_link_options(dolphin-rvz PRIVATE
	"LINKER:--no-undefined" "LINKER:--exclude-libs,ALL" "LINKER:-Bsymbolic")
endif()
