include(ExternalProject)
message(STATUS "Could not find libchdr.  This dependency will be downloaded.")

#find_package(Git)
#message("Git found: ${GIT_EXECUTABLE}")

# Build libchdr with the same toolchain and compiler as yabause
if(CMAKE_TOOLCHAIN_FILE)

  get_filename_component(TOOL_CHAIN_ABSOLUTE_PATH "${CMAKE_TOOLCHAIN_FILE}"
                       REALPATH BASE_DIR "${CMAKE_BINARY_DIR}")
  set( ADDITIONAL_CMAKE_ARGS 
    -DCMAKE_TOOLCHAIN_FILE=${TOOL_CHAIN_ABSOLUTE_PATH}
    -DCMAKE_C_COMPILER=${CMAKE_C_COMPILER}
  )

else()
  set(ADDITIONAL_CMAKE_ARGS "")
endif()

# The libraries are listed as byproducts so Ninja knows the libchdr
# target creates them
set(LIBCHDR_BUILD_DIR ${CMAKE_CURRENT_BINARY_DIR}/libchdr-prefix/src/libchdr-build)
set(LIBCHDR_BYPRODUCTS)
foreach(lib chdr flac crypto lzma)
  list(APPEND LIBCHDR_BYPRODUCTS
    ${LIBCHDR_BUILD_DIR}/${CMAKE_STATIC_LIBRARY_PREFIX}${lib}-static${CMAKE_STATIC_LIBRARY_SUFFIX})
endforeach()

ExternalProject_Add(
  libchdr
  BINARY_DIR ${LIBCHDR_BUILD_DIR}
  BUILD_BYPRODUCTS ${LIBCHDR_BYPRODUCTS}
  #GIT_REPOSITORY "https://github.com/devmiyax/libchdr.git"
  #GIT_TAG "074ff1614f2a685f2b5a95b0e788bff6297d5680"
  #PATCH_COMMAND  git apply "${CMAKE_SOURCE_DIR}/CMake/Packages/libchdr.patch"
  CMAKE_ARGS -DCMAKE_POLICY_VERSION_MINIMUM=3.5  -DCMAKE_INSTALL_PREFIX=${CMAKE_CURRENT_BINARY_DIR}/libchdr 
              -DCMAKE_BUILD_TYPE:STRING=Release 
              -DCMAKE_C_FLAGS=${CMAKE_C_FLAGS}
              ${ADDITIONAL_CMAKE_ARGS}
)

ExternalProject_Get_Property(libchdr SOURCE_DIR)
ExternalProject_Get_Property(libchdr BINARY_DIR)
set(LIBCHDR_INCLUDE_DIR ${SOURCE_DIR}/src )

if(WIN32)
set(LIBCHDR_LIBRARIES  
 ${BINARY_DIR}/$<CONFIGURATION>/${CMAKE_STATIC_LIBRARY_PREFIX}chdr-static${CMAKE_STATIC_LIBRARY_SUFFIX}
 ${BINARY_DIR}/$<CONFIGURATION>/${CMAKE_STATIC_LIBRARY_PREFIX}flac-static${CMAKE_STATIC_LIBRARY_SUFFIX}
 ${BINARY_DIR}/$<CONFIGURATION>/${CMAKE_STATIC_LIBRARY_PREFIX}crypto-static${CMAKE_STATIC_LIBRARY_SUFFIX}
 ${BINARY_DIR}/$<CONFIGURATION>/${CMAKE_STATIC_LIBRARY_PREFIX}lzma-static${CMAKE_STATIC_LIBRARY_SUFFIX}
)
else()
set(LIBCHDR_LIBRARIES  
 ${BINARY_DIR}/${CMAKE_STATIC_LIBRARY_PREFIX}chdr-static${CMAKE_STATIC_LIBRARY_SUFFIX}
 ${BINARY_DIR}/${CMAKE_STATIC_LIBRARY_PREFIX}flac-static${CMAKE_STATIC_LIBRARY_SUFFIX}
 ${BINARY_DIR}/${CMAKE_STATIC_LIBRARY_PREFIX}crypto-static${CMAKE_STATIC_LIBRARY_SUFFIX}
 ${BINARY_DIR}/${CMAKE_STATIC_LIBRARY_PREFIX}lzma-static${CMAKE_STATIC_LIBRARY_SUFFIX}
 )
endif()

set( LIBCHDR_LIB_DIR ${BINARY_DIR} )
message(STATUS "LIBCHDR_LIBRARIES is " ${LIBCHDR_LIBRARIES} )
message(STATUS "LIBCHDR_INCLUDE_DIR is " ${LIBCHDR_INCLUDE_DIR} )

include_directories( ${LIBCHDR_INCLUDE_DIR} )
