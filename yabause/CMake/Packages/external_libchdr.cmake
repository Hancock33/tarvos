# libchdr (https://github.com/rtissera/libchdr), vendored in src/libchdr and
# built with the rest of yabause, so it uses the same toolchain and flags.

set(CHDR_WANT_TESTS OFF CACHE BOOL "" FORCE)
set(INSTALL_STATIC_LIBS OFF CACHE BOOL "" FORCE)

# Use the system zlib when there is one; libchdr bundles miniz otherwise.
# Its bundled lzma and zstd are always used.
find_package(ZLIB)
if(ZLIB_FOUND AND NOT WIN32)
  set(WITH_SYSTEM_ZLIB ON CACHE BOOL "" FORCE)
endif()

# Only the static library is wanted
set(_yab_build_shared_libs ${BUILD_SHARED_LIBS})
set(BUILD_SHARED_LIBS OFF)
add_subdirectory(${CMAKE_SOURCE_DIR}/src/libchdr
                 ${CMAKE_BINARY_DIR}/src/libchdr-build EXCLUDE_FROM_ALL)
set(BUILD_SHARED_LIBS ${_yab_build_shared_libs})

set(LIBCHDR_LIBRARIES chdr-static)
