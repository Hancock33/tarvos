cmake_minimum_required(VERSION 4.0)

project(yabause)

#to compile sdl port, use "cmake -DYAB_PORTS=sdl -DYAB_ASYNC_RENDERING ../yabause"

include (CheckCSourceCompiles)
include(CheckFunctionExists)
include(CheckIncludeFile)


set(yabause_HEADERS
	bios.h
	cdbase.h cheat.h coffelf.h core.h cs0.h cs1.h cs2.h
	debug.h
	error.h
	gameinfo.h
	japmodem.h
	m68kcore.h m68kd.h memory.h movie.h
	netlink.h
	osdcore.h
	peripheral.h profile.h
	scsp.h scspdsp.h scu.h sh2core.h sh2d.h sh2iasm.h sh2idle.h sh2int.h sh2trace.h smpc.h sock.h
	threads.h titan/titan.h
	vdp1.h vdp2.h vdp2debug.h vidogl.h vidshared.h vidsoft.h
	yabause.h ygl.h yui.h
	shaders/FXAA_DefaultES.h
	frameprofile.h
	sh2cache.h
	BackupManager.h
	base64.h
	json/json.h	)

option(YAB_MULTIBUILD "Choose wether to build all ports or only a single one")
set(YAB_PORT_BUILT FALSE)
set(YAB_PORTS "qt" CACHE STRING "List of ports to build")

set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -fomit-frame-pointer -DJSONCPP_NO_LOCALE_SUPPORT")
		
set(yabause_SOURCES
	bios.c
	cdbase.c cheat.c coffelf.c cs0.c cs1.c cs2.c
	debug.c
	error.c
	gameinfo.c
	japmodem.c
	m68kcore.c m68kd.c memory.c movie.c
	state_save.cpp
	netlink.c
	osdcore.c
	peripheral.c profile.c
	frameprofile.cpp
	scspdsp.c scu.c sh2core.c sh2d.c sh2iasm.c sh2idle.c sh2int.c sh2trace.c smpc.c snddummy.c
	titan/titan.c
	vdp1.cpp vdp2.cpp vdp2debug.c vidogl.c vidshared.c vidsoft.c
	yabause.c
	Counter.cpp
	#ygl_texture.cpp
	BackupManager.cpp
	jsoncpp.cpp
	cd-web.cpp
	PlayRecorder.cpp
	sh2cache.c )

include_directories(nanovg)
set(yabause_SOURCES ${yabause_SOURCES} nanovg/nanovg.c)

option(WEB_INTERFACE "Access with http" OFF)
if (WEB_INTERFACE)
  add_definitions(-DWEBINTERFACE)
  include_directories( webinterface/include )
	add_subdirectory(webinterface)
endif()

set(yabause_SOURCES ${yabause_SOURCES} ygl_texture.cpp)

option(YAB_WANT_SH2_CACHE "Enable Sh2 cache emulation" OFF)
if (YAB_WANT_SH2_CACHE)
    add_definitions(-DCACHE_ENABLE=1)
    add_definitions(-DEXEC_FROM_CACHE=1)
endif()

#-------------------------------------------------------

option(YAB_WANT_DYNAREC_DEVMIYAX "Enable Sh2 denyarec by devMiyax" OFF)
if (YAB_WANT_DYNAREC_DEVMIYAX)
	add_definitions(-DDYNAREC_DEVMIYAX=1)
	

  set(yabause_SOURCES
    ${yabause_SOURCES}
    sh2_dynarec_devmiyax/DynarecSh2CInterface.cpp  
	  sh2_dynarec_devmiyax/DynarecSh2.cpp)

	set(yabause_HEADERS
		${yabause_HEADERS}
	  sh2_dynarec_devmiyax/DynarecSh2.h
	  sh2_dynarec_devmiyax/opcodes.h)

			if("${CMAKE_SYSTEM_PROCESSOR}" MATCHES  "arm")
				enable_language(ASM)
				set(yabause_SOURCES 
				  ${yabause_SOURCES}
					sh2_dynarec_devmiyax/dynalib_arm.s)
			elseif("${CMAKE_SYSTEM_PROCESSOR}" MATCHES  "aarch64")
				enable_language(ASM)
                                add_definitions(-DAARCH64) 
				set(yabause_SOURCES 
				  ${yabause_SOURCES}
					sh2_dynarec_devmiyax/dynalib_arm64.s)
			elseif("${CMAKE_SYSTEM_PROCESSOR}" MATCHES  "x86_64|AMD64")
				# Written for NASM and the Windows x64 calling convention; the
				# C++ side bridges to the Linux one with ms_abi.
				enable_language(ASM_NASM)
				set(yabause_SOURCES 
				  ${yabause_SOURCES}
					sh2_dynarec_devmiyax/dynalib_x86_64.asm)
				# -O0: the template sizes in DynarecSh2.cpp are those of NASM's
				# unoptimized encodings.
				set_source_files_properties(sh2_dynarec_devmiyax/dynalib_x86_64.asm
					PROPERTIES COMPILE_OPTIONS "-O0;-w-number-overflow")
			endif ()
			# clang assembles .s files without preprocessing, so it warns about
			# every -D, -O and -M flag CMake passes; those flags do nothing here.
			if (CMAKE_ASM_COMPILER_ID MATCHES "Clang")
				set_source_files_properties(
					sh2_dynarec_devmiyax/dynalib_arm.s
					sh2_dynarec_devmiyax/dynalib_arm64.s
					PROPERTIES COMPILE_OPTIONS "-Wno-unused-command-line-argument")
			endif ()

endif()

option(YAB_USE_SSF "Include SSF player." ON)
if (YAB_USE_SSF)
  find_package(ZLIB)

  if (ZLIB_FOUND)
    add_definitions(-DYAB_WANT_SSF=1)
    include_directories(${ZLIB_INCLUDE_DIRS})
    set(YABAUSE_LIBRARIES ${YABAUSE_LIBRARIES} ${ZLIB_LIBRARIES})

    set(yabause_SOURCES ${yabause_SOURCES} 
      aosdk/corlett.c
      aosdk/eng_ssf.c
      aosdk/ssf.c)

    set(yabause_HEADERS ${yabause_HEADERS} 
      aosdk/ao.h
      aosdk/corlett.h
      aosdk/ssf.h)
  endif()
endif()

# new SCSP
option(YAB_USE_SCSP2 "Use the new SCSP implementation.")
if (YAB_USE_SCSP2)
	add_definitions(-DUSE_SCSP2=1)
	set(yabause_SOURCES ${yabause_SOURCES} scsp2.c)
	set(yabause_HEADERS ${yabause_HEADERS} scsp2.h)
else()
	set(yabause_SOURCES ${yabause_SOURCES} scsp.c)
endif()

# Enable SCSP MIDI hooks in sound interface
option(YAB_USE_SCSPMIDI "Enable SCSP Midi support")
if (YAB_USE_SCSPMIDI)
	add_definitions(-DUSE_SCSPMIDI=1)
endif()

# math library
set(YABAUSE_LIBRARIES ${YABAUSE_LIBRARIES} "m")

# Bigendian
#include(TestBigEndian)
#test_big_endian(WORDS_BIGENDIAN)
#if (WORDS_BIGENDIAN)
#	add_definitions(-DWORDS_BIGENDIAN=1)
#endif (WORDS_BIGENDIAN)

include(CheckCSourceCompiles)

# variadic macros
check_c_source_compiles("#define MACRO(...) puts(__VA_ARGS__)
	int main(int argc, char ** argv) { MACRO(\"foo\"); }"
	VARIADIC_MACROS_OK)
if (VARIADIC_MACROS_OK)
	add_definitions(-DHAVE_C99_VARIADIC_MACROS=1)
endif (VARIADIC_MACROS_OK)

# gettimeofday
check_function_exists(gettimeofday GETTIMEOFDAY_OK)
if (GETTIMEOFDAY_OK)
    add_definitions(-DHAVE_GETTIMEOFDAY=1)
endif ()

# floorf
set(CMAKE_REQUIRED_LIBRARIES ${CMAKE_REQUIRED_LIBRARIES} "-lm")
check_function_exists(floorf FLOORF_OK)
if (FLOORF_OK)
	add_definitions(-DHAVE_FLOORF=1)
endif ()

# _wfopen
check_function_exists(_wfopen WFOPEN_OK)
if (WFOPEN_OK)
	add_definitions(-DHAVE_WFOPEN=1)
endif ()

# stricmp/strcasecmp
check_function_exists(strcasecmp STRCASECMP_OK)
if (STRCASECMP_OK)
	add_definitions(-DHAVE_STRCASECMP=1)
endif ()
check_function_exists(stricmp STRICMP_OK)
if (STRICMP_OK)
	add_definitions(-DHAVE_STRICMP=1)
endif ()

# __builtin_bswap16
check_c_source_compiles (
	"
	int main(void) {
		return !__builtin_bswap16(0xabcd) == 0xcdab;
	}
	"
	BSWAP16_OK)
if (BSWAP16_OK)
	add_definitions(-DHAVE_BUILTIN_BSWAP16=1)
endif()

# __builtin_bswap32
check_c_source_compiles (
	"
	int main(void) {
		return !__builtin_bswap32(0xdeadbeef) == 0xefbeadde;
	}
	"
	BSWAP32_OK)
if (BSWAP32_OK)
	add_definitions(-DHAVE_BUILTIN_BSWAP32=1)
endif()

# sys/time.h
check_include_file("sys/time.h" SYSTIME_OK)
if (SYSTIME_OK)
	add_definitions(-DHAVE_SYS_TIME_H=1)
endif()

# Find stdint.h
check_include_file("stdint.h" STDINT_H_FOUND)
if (STDINT_H_FOUND)
	add_definitions(-DHAVE_STDINT_H=1)
endif()

find_package(Threads)
set(YABAUSE_LIBRARIES ${YABAUSE_LIBRARIES} ${CMAKE_THREAD_LIBS_INIT})

# 16BPP
set(YAB_RGB "" CACHE STRING "Bit configuration of pixels in the display buffer.")
if (YAB_RGB STREQUAL "555")
    add_definitions(-DUSE_16BPP=1 -DUSE_RGB_555=1)
elseif (YAB_RGB STREQUAL "565")
    add_definitions(-DUSE_16BPP=1 -DUSE_RGB_565=1)
endif ()

# OpenGL
option(YAB_WANT_OPENGL "use OpenGL for video output (most ports require it)" ON)
if (YAB_WANT_OPENGL AND (YAB_RGB STREQUAL ""))
	include(FindOpenGL)
	if (OPENGL_FOUND )
		add_definitions(-DHAVE_LIBGL=1)
		if( USE_EGL )
			add_definitions(-D_OGLES3_)
			set(YABAUSE_LIBRARIES ${YABAUSE_LIBRARIES} EGL GLESv2)
			add_definitions(-DYAB_ASYNC_RENDERING)
		else()
			add_definitions(-D_OGL3_)
			set(YABAUSE_LIBRARIES ${YABAUSE_LIBRARIES} ${OPENGL_LIBRARIES})
		endif()
		include_directories(./ ./nanovg)
		set(yabause_SOURCES ${yabause_SOURCES} 
			nanovg/nanovg.c 
			nanovg/nanovg_osdcore.h 
			nanovg/nanovg_osdcore.c
		)
		add_definitions(-DYAB_PORT_OSD)
		
		# glXGetProcAddress
		#set(CMAKE_REQUIRED_LIBRARIES ${CMAKE_REQUIRED_LIBRARIES} ${OPENGL_LIBRARIES})
		#check_function_exists(glXGetProcAddress GLXGETPROCADDRESS_OK)
		#if (GLXGETPROCADDRESS_OK)
		#	add_definitions(-DHAVE_GLXGETPROCADDRESS=1)
		#endif()
		string(COMPARE EQUAL ${YAB_PORTS} "glfw" glfw)
		if( glfw )
			#include( ../CMake/Packages/external_curl.cmake )
			#set(yabause_SOURCES ${yabause_SOURCES}
			#	test_framework.cpp
			#	test_framework.h
			#)
			add_definitions(-DYAB_ASYNC_RENDERING)
		endif()
		#if ("${CMAKE_SYSTEM_NAME}" STREQUAL "Linux")
		#	add_definitions(-D_OGLES3_)
			set(yabause_SOURCES ${yabause_SOURCES} 
				yglcache.c
				ygles.c
				yglshaderes.c
			)
		#endif()

		if( USE_EGL )
		else()
			include(FindGLEW)
			add_definitions(-D_USEGLEW_)
			if (GLEW_FOUND)
					include_directories( ${GLEW_INCLUDE_DIRS})
					set(YABAUSE_LIBRARIES ${YABAUSE_LIBRARIES} ${GLEW_LIBRARIES})
			else()
				add_definitions(-DGLEW_STATIC)
					include_directories( ${CMAKE_CURRENT_SOURCE_DIR}/gllibs/include/ )
				set(yabause_SOURCES
					${yabause_SOURCES}
					gllibs/glew/glew.c)
			endif()
		endif()

		set(yabause_SOURCES ${yabause_SOURCES} yglcache.c ygles.c yglshaderes.c )

	endif(OPENGL_FOUND)
endif ()

# SDL
option(YAB_WANT_SDL "use SDL cores if available" ON)
if (YAB_WANT_SDL)
	find_package(SDL3 CONFIG)

	if (SDL3_FOUND)
		add_definitions(-DHAVE_LIBSDL=1)
		set(YABAUSE_LIBRARIES ${YABAUSE_LIBRARIES} SDL3::SDL3)
		set(yabause_SOURCES ${yabause_SOURCES} sndsdl.c)
		set(yabause_HEADERS ${yabause_HEADERS} sndsdl.h)
	endif()

endif()

# OpenAL
option(YAB_WANT_OPENAL "use OpenAL sound core if available" ON)
if (YAB_WANT_OPENAL)
	include(FindOpenAL)
	if (OPENAL_FOUND)
		add_definitions(-DHAVE_LIBAL=1)
		include_directories(${OPENAL_INCLUDE_DIR})
		set(yabause_SOURCES ${yabause_SOURCES} sndal.c)
		set(yabause_HEADERS ${yabause_HEADERS} sndal.h)
		set(YABAUSE_LIBRARIES ${YABAUSE_LIBRARIES} ${OPENAL_LIBRARY})
	endif (OPENAL_FOUND)
endif (YAB_WANT_OPENAL)

# mini18n
find_path(MINI18N_INCLUDE_DIR mini18n.h)
find_library(MINI18N_LIBRARY mini18n)
if (NOT MINI18N_INCLUDE_DIR STREQUAL "MINI18N_INCLUDE_DIR-NOTFOUND" AND NOT MINI18N_LIBRARY STREQUAL "MINI18N_LIBRARY-NOTFOUND")
	set(MINI18N_FOUND TRUE)
	include_directories(${MINI18N_INCLUDE_DIR})
	add_definitions(-DHAVE_LIBMINI18N=1)
	set(YABAUSE_LIBRARIES ${YABAUSE_LIBRARIES} ${MINI18N_LIBRARY})
endif (NOT MINI18N_INCLUDE_DIR STREQUAL "MINI18N_INCLUDE_DIR-NOTFOUND" AND NOT MINI18N_LIBRARY STREQUAL "MINI18N_LIBRARY-NOTFOUND")

# xrandr
find_library(XRANDR_LIBRARY Xrandr)
if(XRANDR_LIBRARY)
	add_definitions(-DHAVE_LIBXRANDR=1)
	set(yabause_SOURCES ${yabause_SOURCES} scr-x.c)
	set(yabause_HEADERS ${yabause_HEADERS} screen.h)
	set(YABAUSE_LIBRARIES ${YABAUSE_LIBRARIES} Xrandr X11)
endif()

if (MINI18N_FOUND)
	add_definitions(-DYTSDIR=\"${CMAKE_INSTALL_PREFIX}/share/${YAB_PACKAGE}/yts\")
endif()

message(STATUS "CMAKE_SYSTEM_NAME ${CMAKE_SYSTEM_NAME}")
message(STATUS "CMAKE_SYSTEM_PROCESSOR ${CMAKE_SYSTEM_PROCESSOR}")

option(YAB_WANT_MUSASHI "Enable musashi 68k" ON)
if (YAB_WANT_MUSASHI)
    # m68kmake runs during the build, so it is always built for the host.
    # When cross-compiling, override the compiler with -DHOST_CC=...
    set(M68KMAKE_CMAKE_ARGS -DCMAKE_POLICY_VERSION_MINIMUM=3.5)
    if (CMAKE_CROSSCOMPILING)
        if (NOT HOST_CC)
            find_program(HOST_CC NAMES cc gcc clang HINTS /usr/bin NO_CMAKE_FIND_ROOT_PATH REQUIRED)
        endif()
        list(APPEND M68KMAKE_CMAKE_ARGS -DCMAKE_C_COMPILER=${HOST_CC})
    endif()

    set (MUSASHI_GENERATED_SOURCES 
        ${CMAKE_CURRENT_BINARY_DIR}/musashi/m68kopac.c
        ${CMAKE_CURRENT_BINARY_DIR}/musashi/m68kopdm.c
        ${CMAKE_CURRENT_BINARY_DIR}/musashi/m68kopnz.c
        ${CMAKE_CURRENT_BINARY_DIR}/musashi/m68kops.c)

    set (MUSASHI_GENERATED_HEADERS
        ${CMAKE_CURRENT_BINARY_DIR}/musashi/m68kops.h)

    include(ExternalProject)
    ExternalProject_Add(m68kmake
        DOWNLOAD_COMMAND ""
        SOURCE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/musashi
        CMAKE_GENERATOR "${CMAKE_GENERATOR}"
        CMAKE_ARGS ${M68KMAKE_CMAKE_ARGS}
        BUILD_BYPRODUCTS ${MUSASHI_GENERATED_SOURCES} ${MUSASHI_GENERATED_HEADERS}
        INSTALL_COMMAND ""
        BINARY_DIR ${CMAKE_CURRENT_BINARY_DIR}/musashi
    )

    add_definitions(-DHAVE_MUSASHI=1)

	include_directories(
      ${CMAKE_CURRENT_BINARY_DIR}/musashi
      ${CMAKE_CURRENT_SOURCE_DIR}/musashi
    )

	set(yabause_SOURCES ${yabause_SOURCES} 
      ${MUSASHI_GENERATED_SOURCES}
      musashi/m68kdasm.c
      musashi/m68kcpu.c
      m68kmusashi.c
      )

	set(yabause_HEADERS 
      ${yabause_HEADERS} 
      musashi/m68k.h
      musashi/m68kcpu.h
      ${MUSASHI_GENERATED_HEADERS}
      m68kmusashi.h
      )

    set_property(SOURCE ${MUSASHI_GENERATED_SOURCES} ${MUSASHI_GENERATED_HEADERS} PROPERTY GENERATED ON)
endif(YAB_WANT_MUSASHI)


#----------------------------------------------------------------------------
# Vulkan plugin
#----------------------------------------------------------------------------

# Experimental: adds a Vulkan renderer next to the OpenGL one, chosen at startup
# with --renderer vulkan.
option(YAB_WANT_VULKAN "Vulkan graphics core (experimental, x86_64 and arm64 retro_arena only)" OFF)
if (YAB_WANT_VULKAN)

if (NOT CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64|AMD64|aarch64|arm64")
	message(FATAL_ERROR "YAB_WANT_VULKAN is only supported on x86_64 and arm64")
endif()
if (NOT "retro_arena" IN_LIST YAB_PORTS)
	message(FATAL_ERROR "YAB_WANT_VULKAN needs -DYAB_PORTS=retro_arena")
endif()

find_package(Vulkan REQUIRED)
# shaderc compiles the shaders at run time, glm is headers only
find_library(SHADERC_LIBRARY NAMES shaderc_shared shaderc)
find_path(SHADERC_INCLUDE_DIR shaderc/shaderc.hpp)
find_path(GLM_INCLUDE_DIR glm/glm.hpp)
if (NOT SHADERC_LIBRARY OR NOT SHADERC_INCLUDE_DIR)
	message(FATAL_ERROR "YAB_WANT_VULKAN needs shaderc")
endif()
if (NOT GLM_INCLUDE_DIR)
	message(FATAL_ERROR "YAB_WANT_VULKAN needs glm")
endif()

add_definitions(-DHAVE_VULKAN=1)
# Keep Xlib, which the EGL headers pull in, out of the C++ code: its Status,
# None and Success macros break the Vulkan headers.
add_definitions(-DEGL_NO_X11 -DMESA_EGL_NO_X11_HEADERS)
include_directories(${Vulkan_INCLUDE_DIRS} ${SHADERC_INCLUDE_DIR} ${GLM_INCLUDE_DIR})

set(yabause_SOURCES ${yabause_SOURCES}
	vulkan/BUILD_OPTIONS.h
	vulkan/FramebufferRenderer.cpp
	vulkan/FramebufferRenderer.h
	vulkan/FramebufferShaders.cpp
	vulkan/Platform.cpp
	vulkan/Platform.h
	vulkan/RBGGeneratorVulkan.cpp
	vulkan/RBGGeneratorVulkan.h
	vulkan/Renderer.cpp
	vulkan/Renderer.h
	vulkan/Shared.cpp
	vulkan/Shared.h
	vulkan/TextureManager.cpp
	vulkan/TextureManager.h
	vulkan/VIDVulkan.cpp
	vulkan/VIDVulkan.h
	vulkan/VIDVulkanCInterface.h
	vulkan/Vdp1ComputeCommands.h
	vulkan/Vdp1ComputeMath.cpp
	vulkan/Vdp1ComputeMath.h
	vulkan/Vdp1ComputeRasterizer.cpp
	vulkan/Vdp1ComputeRasterizer.h
	vulkan/Vdp1Renderer.cpp
	vulkan/Vdp1Renderer.h
	vulkan/Vdp2ColorCalcState.h
	vulkan/Vdp2Compositor.cpp
	vulkan/Vdp2Compositor.h
	vulkan/Vdp2GBuffer.cpp
	vulkan/Vdp2GBuffer.h
	vulkan/Vdp2SpriteDecoder.cpp
	vulkan/Vdp2SpriteDecoder.h
	vulkan/VdpPipeline.cpp
	vulkan/VdpPipeline.h
	vulkan/VdpPipelineFactory.cpp
	vulkan/VdpPipelineFactory.h
	vulkan/VertexManager.cpp
	vulkan/VertexManager.h
	vulkan/VulkanGpuProfiler.cpp
	vulkan/VulkanGpuProfiler.h
	vulkan/VulkanInitializers.hpp
	vulkan/VulkanScene.cpp
	vulkan/VulkanScene.h
	vulkan/VulkanTools.cpp
	vulkan/VulkanTools.h
	vulkan/Window.cpp
	vulkan/Window.h
	vulkan/WindowRenderer.cpp
	vulkan/WindowRenderer.h
	vulkan/Window_sdl.cpp
	vulkan/object_type_string_helper.h
	vulkan/vdp2_rotbank.h
	nanovg/nanovg_vulkan_osdcore.cpp
)

set(YABAUSE_LIBRARIES ${YABAUSE_LIBRARIES} ${SHADERC_LIBRARY} ${Vulkan_LIBRARIES})

endif(YAB_WANT_VULKAN)

# q68
option(YAB_WANT_Q68 "enable q68 compilation" OFF)
if (YAB_WANT_Q68)
	add_definitions(-DHAVE_Q68=1)
	set(yabause_SOURCES ${yabause_SOURCES}
		m68kq68.c q68/q68.c q68/q68-core.c q68/q68-disasm.c)
	set(yabause_HEADERS ${yabause_HEADERS}
		q68/q68-const.h q68/q68.h q68/q68-internal.h q68/q68-jit.h q68/q68-jit-psp.h q68/q68-jit-x86.h)
endif()

# gdb stub
option(YAB_WANT_GDBSTUB "enable gdb stub" OFF)
if (YAB_WANT_GDBSTUB)
    add_definitions(-DHAVE_GDBSTUB=1)
    set(yabause_SOURCES ${yabause_SOURCES} gdb/stub.c gdb/client.c gdb/packet.c)
	set(yabause_HEADERS ${yabause_HEADERS} gdb/stub.h gdb/client.h gdb/packet.h)
endif()

# *DEBUG
set(YAB_DEBUG "" CACHE STRING "List of enabled debug information")
foreach(DEBUG IN LISTS YAB_DEBUG)
	if (${DEBUG} STREQUAL "main")
		add_definitions(-DDEBUG=1)
	elseif (${DEBUG} STREQUAL "cd")
		add_definitions(-DCDDEBUG=1)
	elseif (${DEBUG} STREQUAL "idle")
		add_definitions(-DIDLE_DETECT_VERBOSE=1)
	else (${DEBUG} STREQUAL "main")
		string(TOUPPER ${DEBUG} UPDEBUG)
		add_definitions(-D${UPDEBUG}_DEBUG=1)
	endif (${DEBUG} STREQUAL "main")
endforeach(DEBUG)

# Network
option(YAB_NETWORK "Enable network")
if (YAB_NETWORK)
	add_definitions(-DUSESOCKET=1)
endif()

option(YAB_PORT_OSD "Let ports provides their own OSD core list" OFF)
if (YAB_PORT_OSD)
	add_definitions(-DYAB_PORT_OSD=1)
endif()

# Exec from cache
option(YAB_EXEC_FROM_CACHE "Allow code execution from 0xC0000000" OFF)
if (YAB_EXEC_FROM_CACHE)
	add_definitions(-DEXEC_FROM_CACHE=1)
endif()

# Optimized DMA
option(YAB_OPTIMIZED_DMA "Use optimized DMA when possible" OFF)
if (YAB_OPTIMIZED_DMA)
	add_definitions(-DOPTIMIZED_DMA=1)
endif()

# SH2 Trace
option(SH2_TRACE "Enable SH2 tracing" ON)
if (SH2_TRACE)
	add_definitions(-DSH2_TRACE=1)
endif()

# SH2 UBC
option(SH2_UBC "Enable SH2 User Break Controller" OFF)
if (SH2_UBC)
	add_definitions(-DSH2_UBC=1)
endif()

# Yabause Arch
if (NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
	message(FATAL_ERROR "This version only builds for Linux, not ${CMAKE_SYSTEM_NAME}")
endif ()
add_definitions(-DARCH_IS_LINUX=1)
set(yabause_SOURCES ${yabause_SOURCES} sock-linux.c thr-linux.cpp cd-linux.c)

set(ENABLE_SANITIZER OFF CACHE STRING "Enable/Disable Sanitizer" )
if(ENABLE_SANITIZER)
set( CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -fsanitize=address  -fsanitize=leak" )
set( CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -fsanitize=address  -fsanitize=leak" )
endif()

if("${CMAKE_SYSTEM_PROCESSOR}" STREQUAL "i686")
	set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} ${YAB_OPTIMIZATION} -march=i686 -msse")
endif("${CMAKE_SYSTEM_PROCESSOR}" STREQUAL "i686")
if("${CMAKE_SYSTEM_PROCESSOR}" STREQUAL "x86_64")
	set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -g -fPIC ${YAB_OPTIMIZATION}")
	set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -g -fPIC ${YAB_OPTIMIZATION}")
endif("${CMAKE_SYSTEM_PROCESSOR}" STREQUAL "x86_64")
if("${CMAKE_SYSTEM_PROCESSOR}" STREQUAL "armv5tel")
	set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} ${YAB_OPTIMIZATION}")
endif("${CMAKE_SYSTEM_PROCESSOR}" STREQUAL "armv5tel")
if("${CMAKE_SYSTEM_PROCESSOR}" STREQUAL "armv7l")
    #set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -O3 -mcpu=cortex-a8 -mfpu=vfp -mfloat-abi=hard")
    #set(CMAKE_CPP_FLAGS "${CMAKE_CPP_FLAGS} -O3 -mcpu=cortex-a8 -mfpu=vfp -mfloat-abi=hard")

    set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -O3 -g -fomit-frame-pointer  -mcpu=cortex-a15.cortex-a7 -mtune=cortex-a15.cortex-a7 -mfpu=neon-vfpv4")
    set(CMAKE_CPP_FLAGS "${CMAKE_CPP_FLAGS} -O3 -g -fomit-frame-pointer -mcpu=cortex-a15.cortex-a7 -mtune=cortex-a15.cortex-a7 -mfpu=neon-vfpv4")

endif("${CMAKE_SYSTEM_PROCESSOR}" STREQUAL "armv7l")
if("${CMAKE_SYSTEM_PROCESSOR}" STREQUAL "armv7-a")
    set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -g -march=armv8-a")
		set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -g -march=armv8-a")
endif()
if("${CMAKE_SYSTEM_PROCESSOR}" STREQUAL "aarch64")
		add_definitions(-DAARCH64)
endif()

# Turn string format security warnings into errors. Some Linux distros enable this by default and travis-ci, etc. needs a way to catch them
option(YAB_FORCE_SECURE_STRINGS "Turns all string format warnings into errors." OFF)
if (CMAKE_COMPILER_IS_GNUCC AND YAB_FORCE_SECURE_STRINGS)
	set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -Wformat -Werror=format-security")
endif()

option(YAB_WERROR "Treat all warnings as errors." OFF)
if (YAB_WERROR)
    set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -Werror")
endif()

add_definitions(-DPACKAGE=\"${YAB_PACKAGE}\")
add_definitions(-DVERSION=\"${YAB_VERSION}\")

add_library(yabause ${yabause_SOURCES} ${yabause_HEADERS})

assign_source_group(${yabause_SOURCES})

# The retro_arena OSD draws through the menu's nanovg context
# (nanovg_osdcore.c). Without this it makes its own on the emulation thread,
# which has no GL context once the VDP thread owns it, and fails.
if ("retro_arena" IN_LIST YAB_PORTS)
	target_compile_definitions(yabause PRIVATE __RETORO_ARENA__)
endif()

#-----------------------------------------------------------------------
# libCHD
include( ${CMAKE_SOURCE_DIR}/CMake/Packages/external_libchdr.cmake )
# Use the system zlib when there is one
find_package(ZLIB)
if(NOT ZLIB_FOUND)
	include( ${CMAKE_SOURCE_DIR}/CMake/Packages/external_zlib.cmake )
endif()
target_link_libraries(yabause ${LIBCHDR_LIBRARIES})


if (YAB_WANT_MUSASHI)
	add_dependencies(yabause m68kmake)
endif(YAB_WANT_MUSASHI)

macro(yab_port_start)
	if (YAB_PORT_BUILT AND NOT YAB_MULTIBUILD)
		return()
	endif ()
endmacro(yab_port_start)

macro(yab_port_stop)
	set(YAB_PORT_BUILT TRUE PARENT_SCOPE)
endmacro(yab_port_stop)

macro(yab_port_success YAB_TARGET)
	if (NOT YAB_MULTIBUILD)
		set_target_properties(${YAB_TARGET} PROPERTIES OUTPUT_NAME yabasanshiro)
		set(YAB_PORT_NAME "yabasanshiro")
	else ()
		set(YAB_PORT_NAME ${YAB_TARGET})
	endif ()
	set(YAB_PORT_BUILT TRUE PARENT_SCOPE)
endmacro(yab_port_success)

set(YAB_MAN_DIR "share/man")
if (NOT $ENV{PKGMANDIR} STREQUAL "")
    set(YAB_MAN_DIR $ENV{PKGMANDIR})
endif ()

foreach(PORT IN LISTS YAB_PORTS)
	add_subdirectory(${PORT})
endforeach(PORT)

# this is stupid, but CMake automatic definitions are based on variables...
if (YAB_WANT_MUSASHI)
	set(HAVE_MUSASHI ON)
endif()
if (YAB_WANT_Q68)
	set(HAVE_Q68 ON)
endif()
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/config.h.in ${CMAKE_CURRENT_BINARY_DIR}/config.h)

if (YAB_NETWORK)
    set(YABAUSE_LIBRARIES ${YABAUSE_LIBRARIES} "socket")
endif()

option(YAB_TESTS "Build test programs for cores" OFF)
if (YAB_TESTS)
	add_subdirectory("tools")
endif()


