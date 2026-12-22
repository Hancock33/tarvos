project(yabause-retro-arena)

add_definitions( -D__RETORO_ARENA__ )

yab_port_start()


find_package(SDL3 REQUIRED CONFIG)
find_package(OpenGLES)
find_package(PkgConfig REQUIRED)

if (NOT OPENGLES2_FOUND)
	return()
endif (NOT OPENGLES2_FOUND)

add_subdirectory(pugixml)
add_subdirectory(nanogui-sdl)

#include( ../glfw/external_zlib.cmake )
# Use the system libpng when there is one
find_package(PNG)
if(PNG_FOUND)
  set(png_INCLUDE_DIR ${PNG_INCLUDE_DIRS})
  set(png_STATIC_LIBRARIES ${PNG_LIBRARIES})
else()
  include( ${CMAKE_SOURCE_DIR}/CMake/Packages/external_libpng.cmake )
endif()

#------------------------------------------------------------------------------
# nlohmann/json
#  * sets EXTERNAL_JSON_INCLUDE_DIR 

set(EXTERNAL_JSON_INCLUDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/Json/src/Json/single_include")

set(PORT_INCLUDE_DIRS ${EXTERNAL_JSON_INCLUDE_DIR} ${png_INCLUDE_DIR} ${zlib_INCLUDE_DIR} )
set(PORT_LIBRARIES SDL3::SDL3 ${OPENGLES2_LIBRARIES} ${png_STATIC_LIBRARIES} ${zlib_STATIC_LIBRARIES} )

message("Nlohmann/json dir =" ${EXTERNAL_JSON_INCLUDE_DIR})

set(yabause_ra_SOURCES
	main.cpp
	GameCheck.h
	GameCheck.cpp
	InputManager.h
	InputManager.cpp
	InputConfig.h
	InputConfig.cpp
	MenuScreen.h
    MenuScreen.cpp
    Preference.h
    Preference.cpp
    ../about.h
    ../about.c
) 
include_directories( ${PORT_INCLUDE_DIRS} "nanogui-sdl/include" "nanogui-sdl/ext/eigen" )
add_executable(yabause-retro-arena ${yabause_ra_SOURCES})
# Where the EmulationStation input config is read from.
# Empty means $HOME/.emulationstation/es_temporaryinput.cfg
set(YAB_INPUT_CONFIG_PATH "" CACHE STRING "Path of the input config file")
if(YAB_INPUT_CONFIG_PATH)
  target_compile_definitions(yabause-retro-arena PRIVATE YAB_INPUT_CONFIG_PATH="${YAB_INPUT_CONFIG_PATH}")
endif()
target_link_libraries(yabause-retro-arena yabause  pugixml ${YABAUSE_LIBRARIES} ${PORT_LIBRARIES} nanogui  ${LIBCHDR_LIBRARIES} )
target_link_libraries( yabause-retro-arena ${zlib_STATIC_LIBRARIES} )
# png and zlib are only targets when the bundled copies are built
foreach(dep png zlib libchdr)
  if(TARGET ${dep})
    add_dependencies(yabause-retro-arena ${dep})
  endif()
endforeach()
yab_port_success(yabause-retro-arena)
set_target_properties(yabause-retro-arena PROPERTIES OUTPUT_NAME yabasanshiro)


install(TARGETS yabause-retro-arena DESTINATION ".")

