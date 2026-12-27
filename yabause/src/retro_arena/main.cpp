/*
        Copyright 2019 devMiyax(smiyaxdev@gmail.com)

This file is part of YabaSanshiro.

        YabaSanshiro is free software; you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation; either version 2 of the License, or
(at your option) any later version.

YabaSanshiro is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

        You should have received a copy of the GNU General Public License
along with YabaSanshiro; if not, write to the Free Software
Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301  USA
*/

#include <exception>
#include <functional>
#include <string>
#include <vector>

#include <sys/types.h>
#include <sys/stat.h>
#include <unistd.h>
#include <filesystem>
namespace fs = std::filesystem;

#include <sys/resource.h>
#include <errno.h>
#include <pthread.h>

#include <SDL3/SDL.h>
#define GL_GLEXT_PROTOTYPES 1
#include <SDL3/SDL_opengles2.h>


extern "C" {
#include "../config.h"
#include "yabause.h"
#include "vdp2.h"
#include "scsp.h"
#include "vidsoft.h"
#include "vidogl.h"
#include "peripheral.h"
#include "m68kcore.h"
#include "sh2core.h"
#include "sh2int.h"
#include "cdbase.h"
#include "cs2.h"
#include "debug.h"
#include "sndal.h"
#include "sndsdl.h"
#include "osdcore.h"
#include "ygl.h"
#include "libpng16/png.h"
}

#include "GameCheck.h"
#include "InputManager.h"
#include "MenuScreen.h"
#include "Preference.h"

#if HAVE_VULKAN
#include <SDL3/SDL_vulkan.h>
#include "vulkan/VIDVulkanCInterface.h"
#include "vulkan/VIDVulkan.h"
#include "vulkan/Renderer.h"
#include "vulkan/Window.h"

int NanovgVulkanSetDevices(VkDevice device, VkPhysicalDevice gpu, VkRenderPass renderPass, VkCommandBuffer cmdBuffer, int preTransformFlag);
#endif

#define YUI_LOG printf

static char last_state_filename[256] = "\0";
char s_savepath[256] ="\0";

extern "C" {
static char biospath[256] = "/home/pigaming/RetroPie/BIOS/saturn/bios.bin";
static char cdpath[256] = ""; ///home/pigaming/RetroPie/roms/saturn/nights.cue";
//static char cdpath[256] = "/home/pigaming/RetroPie/roms/saturn/gd.cue";
//static char cdpath[256] = "/home/pigaming/RetroPie/roms/saturn/Virtua Fighter Kids (1996)(Sega)(JP).ccd";
static char buppath[256] = "./back.bin";
static char mpegpath[256] = "\0";
static char cartpath[256] = "\0";
static bool menu_show = false;

M68K_struct * M68KCoreList[] = {
  &M68KDummy,
  #ifdef HAVE_Q68
  &M68KQ68,
  #endif
#ifdef HAVE_MUSASHI
  &M68KMusashi,
#endif
  nullptr
};

SH2Interface_struct *SH2CoreList[] = {
  &SH2Interpreter,
  &SH2DebugInterpreter,
#if DYNAREC_DEVMIYAX
  &SH2Dyn,
  &SH2DynDebug,
#endif
  nullptr
};

PerInterface_struct *PERCoreList[] = {
  &PERDummy,
  nullptr
};

CDInterface *CDCoreList[] = {
  &DummyCD,
  &ISOCD,
  nullptr
};

SoundInterface_struct *SNDCoreList[] = {
  &SNDDummy,
#ifdef HAVE_LIBSDL
  &SNDSDL,
#endif
  nullptr
};

VideoInterface_struct *VIDCoreList[] = {
  &VIDDummy,
#if HAVE_VULKAN
  &CVIDVulkan,
#endif
  &VIDOGL,
  nullptr
};


#ifdef YAB_PORT_OSD
#include "nanovg/nanovg_osdcore.h"
OSD_struct *OSDCoreList[] = {
#if HAVE_VULKAN
  &OSDNnovgVulkan,
#endif
  &OSDNnovg,
  &OSDDummy,
  nullptr
};
#endif


static SDL_Window* wnd;
static SDL_GLContext glc;
#if HAVE_VULKAN
static bool g_use_vulkan = false; // chosen with --renderer
#endif
static int g_video_format = VIDEOFORMATTYPE_NTSC; // chosen with --video
static int g_check_seconds = 0; // play this long unattended and report, chosen with --check
int g_EnagleFPS = 0;
int g_resolution_mode = 0;
int g_rotate_resolution_mode = 0;
int g_keep_aspect_rate = 0;
int g_scsp_sync = 1;
// How the sound CPU is paced: 0 = by emulated time, 1 = by real time.
// In real time it sleeps on its own thread until the next 1/60 s, which only
// works while the SH2s take a good part of the frame to emulate. A fast x86
// CPU finishes them almost at once, so a game waiting for an answer from the
// sound CPU can lose the frame.
#if defined(__JETSON__) || defined(__x86_64__)
int g_scsp_mode = 0;
#else
int g_scsp_mode = 1;
#endif
int g_frame_skip = 1;
int g_emulated_bios = 1;
InputManager* inputmng;
MenuScreen * menu;

using std::string;
string g_keymap_filename;

void hideMenuScreen();

//---------------------------------------------------------------------------------------------
NVGcontext * getGlobalNanoVGContext(){
  return menu->nvgContext();
}

void DrawDebugInfo()
{
}

void YuiErrorMsg(const char *string)
{
  printf("%s",string);
}

void YuiSwapBuffers(void)
{
#if HAVE_VULKAN
  if( g_use_vulkan ) VIDVulkan::getInstance()->present();
  else
#endif
  SDL_GL_SwapWindow(wnd);
  SetOSDToggle(g_EnagleFPS);
}

// Vulkan has no context tied to a thread
int YuiRevokeOGLOnThisThread(){
#if HAVE_VULKAN
  if( g_use_vulkan ) return 0;
#endif
  SDL_GL_MakeCurrent(wnd,nullptr);
  return 0;
}

int YuiUseOGLOnThisThread(){
#if HAVE_VULKAN
  if( g_use_vulkan ) return 0;
#endif
  SDL_GL_MakeCurrent(wnd,glc);
  return 0;
}

#if HAVE_VULKAN
// Where the compiled shaders are kept, so only the first start has to
// compile them.
const char * YuiGetShaderCachePath(void){
  static string path;
  if( path.empty() ){
    path = string(s_savepath) + "shadercache/";
    std::error_code ec;
    fs::create_directories(path, ec);
    if( ec ){
      printf("Can't create %s: %s\n", path.c_str(), ec.message().c_str());
    }
  }
  return path.c_str();
}
#endif

}

#if HAVE_VULKAN
// The renderer exits when it can't start, so look for a driver first.
static bool isVulkanAvailable(){
  VkInstanceCreateInfo info = {};
  info.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
  VkInstance instance = VK_NULL_HANDLE;
  if( vkCreateInstance(&info, nullptr, &instance) != VK_SUCCESS ) return false;
  uint32_t count = 0;
  VkResult res = vkEnumeratePhysicalDevices(instance, &count, nullptr);
  vkDestroyInstance(instance, nullptr);
  return res == VK_SUCCESS && count > 0;
}
#endif

int saveScreenshot( const char * filename );

int padmode = 0;

int yabauseinit()
{
  int res;
  yabauseinit_struct yinit = {};

  Preference pre( cdpath );

  yinit.m68kcoretype = M68KCORE_MUSASHI;
  yinit.percoretype = PERCORE_DUMMY;
#if DYNAREC_DEVMIYAX
  yinit.sh2coretype = 3; // devmiyax dynarec
#else
  yinit.sh2coretype = 0; // interpreter, the only other core built
#endif
  //yinit.vidcoretype = VIDCORE_SOFT;
  yinit.vidcoretype = VIDCORE_OGL;
#if HAVE_VULKAN
  if( g_use_vulkan ) yinit.vidcoretype = VIDCORE_VULKAN;
#endif
  yinit.sndcoretype = SNDCORE_SDL;
  //yinit.sndcoretype = SNDCORE_DUMMY;
  //yinit.cdcoretype = CDCORE_DEFAULT;
  yinit.cdcoretype = CDCORE_ISO;
  yinit.carttype = CART_DRAM32MBIT;
  yinit.regionid = 0;
  if( g_emulated_bios ){
    yinit.biospath = nullptr;
  }else{
    yinit.biospath = biospath;
  }
  yinit.cdpath = cdpath;
  yinit.buppath = buppath;
  yinit.mpegpath = mpegpath;
  yinit.cartpath = cartpath;
  yinit.videoformattype = g_video_format;
  yinit.frameskip = g_frame_skip;
  yinit.usethreads = 1;
  yinit.skip_load = 0;    
  yinit.video_filter_type = 0;
#if defined(__JETSON__)    
  yinit.polygon_generation_mode = GPU_TESSERATION;
#else
  yinit.polygon_generation_mode = PERSPECTIVE_CORRECTION;
#endif
  yinit.use_new_scsp = 1;
  yinit.resolution_mode = pre.getInt( "Resolution" ,g_resolution_mode);
  yinit.rotate_screen = pre.getBool( "Rotate screen" , false );
  yinit.scsp_sync_count_per_frame = g_scsp_sync;
  yinit.extend_backup = 1;
  yinit.scsp_main_mode = g_scsp_mode;
  yinit.rbg_resolution_mode = pre.getInt( "Rotate screen resolution" ,g_rotate_resolution_mode);
#if defined(__JETSON__)
  yinit.rbg_use_compute_shader = pre.getBool( "Use compute shader" , true);
#else
  yinit.rbg_use_compute_shader = pre.getBool( "Use compute shader" , false);
#endif

  // Pinning threads to the "fastest" cores is tuned for ARM boards. On x86
  // the cores read the same speed (or report none), so every thread can end
  // up pinned to the same core: leave scheduling to the kernel there.
#if defined(__aarch64__) || defined(__arm__)
  yinit.use_cpu_affinity = 1;
#else
  yinit.use_cpu_affinity = 0;
#endif

  yinit.use_sh2_cache = 1;

  res = YabauseInit(&yinit);
  if( res == -1) {
    return -1;
  }

  inputmng->applyAutoPads( Cs2SupportsAnalogPad() != 0 );
  padmode = inputmng->getCurrentPadMode( 0 );
  OSDInit(0);
#if HAVE_VULKAN
  OSDChangeCore(g_use_vulkan ? OSDCORE_NANOVG_VULKAN : OSDCORE_NANOVG);
#else
  OSDChangeCore(OSDCORE_NANOVG);
#endif
  LogStart();
  LogChangeOutput(DEBUG_CALLBACK, nullptr);
  return 0;
}

// Copies a path into a fixed buffer. One that doesn't fit is refused: cutting
// it short would open the wrong file.
template <size_t N>
static bool copyPath( char (&dest)[N], const std::string & path ){
  if( path.size() >= N ){
    printf("Path is too long (%zu characters at most): %s\n", N - 1, path.c_str());
    return false;
  }
  memcpy( dest, path.c_str(), path.size() + 1 );
  return true;
}

// Options followed by a value
static bool isValueOption( const std::string & x ){
  static const char * const names[] = {
    "-b", "--bios", "-i", "--iso", "-r", "--resolution_mode", "-rr", "--rotate_resolution_mode",
    "-s", "--scps_sync_per_frame", "--g_scsp_sync", "-sm", "--scsp_mode", "-R", "--renderer",
    "-vf", "--video", "-p1", "--pad1", "-p2", "--pad2", "-c", "--check"
  };
  for( const char * name : names ) if( x == name ) return true;
  return false;
}

int main(int argc, char** argv)
{
  inputmng = InputManager::getInstance();
  
  //printf("\033[2J");

  // Paths built from HOME have to fit the 256 byte buffers above
  const char * home = getenv("HOME");
  if( home == nullptr || strlen(home) > 200 ){
    printf("HOME is not set or is too long\n");
    return -1;
  }

  // Inisialize home directory
  std::string home_dir = getenv("HOME");
  home_dir += "/.yabasanshiro/";
  struct stat st = {0};
  if (stat(home_dir.c_str(), &st) == -1) {
    mkdir(home_dir.c_str(), 0700);
  }  
  std::string bckup_dir = home_dir + "backup.bin";
  strcpy( buppath, bckup_dir.c_str() );
  strcpy( s_savepath, home_dir.c_str() );
  g_keymap_filename = home_dir + "keymapv2.json";

  std::string current_exec_name = argv[0]; // Name of the current exec program
  std::vector<std::string> all_args;
  if (argc > 1) {
    all_args.assign(argv + 1, argv + argc);
    if( all_args[0] == "-h" || all_args[0] == "--h" || all_args[0] == "--help" ){
      printf("Usage:\n");
      printf("  -b STRING  --bios STRING                 bios file\n");
      printf("  -i STRING  --iso STRING                  iso/cue file\n");
      printf("  -r NUMBER  --resolution_mode NUMBER      0 .. Native, 1 .. 4x, 2 .. 2x, 3 .. Original\n");
      printf("  -rr NUMBER  --rotate_resolution_mode NUMBER      0 .. Original, 1 .. 2x, 2 .. 720p, 3 .. 1080p, 4 .. Native\n");
      printf("  -a         --keep_aspect_rate\n");
      printf("  -s NUMBER  --scps_sync_per_frame NUMBER\n");
      printf("  -sm NUMBER  --scsp_mode NUMBER           pace the sound CPU by: 0 .. emulated time, 1 .. real time\n");
      printf("  -nf         --no_frame_skip              disable frame skip\n");    
      printf("  -R STRING  --renderer STRING             opengl (default) or vulkan\n");
      printf("  -p1 NAME   --pad1 NAME                   player 1's pad: digital (default), analog or auto (from the disc)\n");
      printf("  -p2 NAME   --pad2 NAME                   player 2's pad: digital (default), analog or auto (from the disc)\n");
      printf("  -a1        --analog1                     same as --pad1 analog\n");
      printf("  -a2        --analog2                     same as --pad2 analog\n");
      printf("  -vf NAME   --video NAME                  ntsc (60 Hz, default), pal (50 Hz) or auto (from the disc's region)\n");
      printf("  -c SECONDS --check SECONDS               play on its own that long, report speed, sound and saves, then quit\n");
      printf("  -v         --version\n");    
      exit(0);
    }
  }



  for( int i=0; i<all_args.size(); i++ ){
    string x = all_args[i];
    const bool has_value = i+1 < (int)all_args.size();
		if(( x == "-b" || x == "--bios") && has_value ) {
      g_emulated_bios = 0;
      if( !copyPath(biospath, all_args[++i]) ) return -1;
    }
		else if(( x == "-i" || x == "--iso") && has_value ) {
      if( !copyPath(cdpath, all_args[++i]) ) return -1;
    }
		else if(( x == "-r" || x == "--resolution_mode") && has_value ) {
      g_resolution_mode = std::stoi( all_args[++i] );
    }
		else if(( x == "-rr" || x == "--rotate_resolution_mode") && has_value ) {
      g_rotate_resolution_mode = std::stoi( all_args[++i] );
    }
		else if(( x == "-a" || x == "--keep_aspect_rate") ) {
      g_keep_aspect_rate = 1;
    }
		else if(( x == "-s" || x == "--scps_sync_per_frame" || x == "--g_scsp_sync")&& has_value ) {
      g_scsp_sync = std::stoi( all_args[++i] );
    }
		else if(( x == "-sm" || x == "--scsp_mode")&& has_value ) {
      g_scsp_mode = std::stoi( all_args[++i] ) ? 1 : 0;
    }
		else if(( x == "-nf" || x == "--no_frame_skip") ) {
      g_frame_skip = 0;
    }
		else if(( x == "-R" || x == "--renderer") && has_value ) {
      const string & name = all_args[++i];
      if( name == "vulkan" ){
#if HAVE_VULKAN
        g_use_vulkan = true;
#else
        printf("This build has no Vulkan renderer, using OpenGL\n");
#endif
      }else if( name == "opengl" ){
#if HAVE_VULKAN
        g_use_vulkan = false;
#endif
      }else{
        printf("Unknown renderer %s, use opengl or vulkan\n", name.c_str());
        return -1;
      }
    }
		else if(( x == "-a1" || x == "--analog1") ) {
      inputmng->start_pad_[0] = InputManager::PadType::ANALOG;
    }
		else if(( x == "-a2" || x == "--analog2") ) {
      inputmng->start_pad_[1] = InputManager::PadType::ANALOG;
    }
		else if(( x == "-p1" || x == "--pad1" || x == "-p2" || x == "--pad2") && has_value ) {
      InputManager::PadType & pad = inputmng->start_pad_[ x.back() == '1' ? 0 : 1 ];
      const string & name = all_args[++i];
      if( name == "auto" ){
        pad = InputManager::PadType::AUTO;
      }else if( name == "analog" ){
        pad = InputManager::PadType::ANALOG;
      }else if( name == "digital" ){
        pad = InputManager::PadType::DIGITAL;
      }else{
        printf("Unknown pad type %s, use auto, digital or analog\n", name.c_str());
        return -1;
      }
    }
		else if(( x == "-vf" || x == "--video") && has_value ) {
      const string & name = all_args[++i];
      if( name == "auto" ){
        g_video_format = VIDEOFORMATTYPE_AUTO;
      }else if( name == "pal" ){
        g_video_format = VIDEOFORMATTYPE_PAL;
      }else if( name == "ntsc" ){
        g_video_format = VIDEOFORMATTYPE_NTSC;
      }else{
        printf("Unknown video format %s, use auto, ntsc or pal\n", name.c_str());
        return -1;
      }
    }
		else if(( x == "-v" || x == "--version") ) {
      printf("Tarvos version %s(%s)\n",YAB_VERSION, GIT_SHA1 );
      return 0;
    }
		else if(( x == "-c" || x == "--check") && has_value ) {
      g_check_seconds = std::stoi( all_args[++i] );
      if( g_check_seconds < 20 ) g_check_seconds = 20;
    }
		else if( isValueOption(x) ) {
      printf("Option %s needs a value, ignoring it\n", x.c_str());
    }
		else {
      printf("Unknown option %s, ignoring it. See -h for the list\n", x.c_str());
    }
	}

  
  // The check presses buttons, so keep it away from the player's own saves
  if( g_check_seconds > 0 ){
    if( !copyPath(buppath, home_dir + "check_backup.bin") ) return -1;
  }

  // Init Preference
  {
  Preference p(cdpath);
  p.getInt("Resolution",g_resolution_mode);
  p.getInt("Rotate screen resolution",g_rotate_resolution_mode);
  p.getInt("Aspect rate",g_keep_aspect_rate);
  p.getBool("Rotate screen",false);
#if defined(__JETSON__)
  p.getBool( "Use compute shader" , true);
#else
  p.getBool( "Use compute shader" , false);
#endif
  } // saved here


  if( !SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO) ) {
    printf("Fail to init SDL Bye! (%s)", SDL_GetError() );
    return -1;
  }

  const SDL_DisplayMode * dsp = SDL_GetCurrentDisplayMode(SDL_GetPrimaryDisplay());
  if( dsp == nullptr ){
    printf("Fail to SDL_GetCurrentDisplayMode Bye! (%s)", SDL_GetError() );
    return -1;
  }

  SDL_HideCursor();
  //SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
  //SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
  //SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
  //SDL_GL_SetSwapInterval(0);
  //SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
  //SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
  //SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);
  //SDL_GL_SetAttribute(SDL_GL_RED_SIZE, 8);
	//SDL_GL_SetAttribute(SDL_GL_GREEN_SIZE, 8);
	//SDL_GL_SetAttribute(SDL_GL_BLUE_SIZE, 8);

		SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK,  SDL_GL_CONTEXT_PROFILE_ES);
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);

		SDL_GL_SetAttribute(SDL_GL_RED_SIZE,           8);
		SDL_GL_SetAttribute(SDL_GL_GREEN_SIZE,         8);
		SDL_GL_SetAttribute(SDL_GL_BLUE_SIZE,          8);
		SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE,        24);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);
		SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER,       1);
		SDL_GL_SetAttribute(SDL_GL_ACCELERATED_VISUAL, 1);

  int width = dsp->w;
  int height = dsp->h;
#if HAVE_VULKAN
  if( g_use_vulkan ){
    if( isVulkanAvailable() ){
      wnd = SDL_CreateWindow("Tarvos", width, height, SDL_WINDOW_VULKAN | SDL_WINDOW_FULLSCREEN);
      if( wnd == nullptr ) printf("Can't create a Vulkan window (%s), using OpenGL\n", SDL_GetError());
    }else{
      printf("No Vulkan driver found, using OpenGL\n");
    }
    g_use_vulkan = (wnd != nullptr);
  }
#endif
  if( wnd == nullptr ){
    wnd = SDL_CreateWindow("Tarvos", width, height, SDL_WINDOW_OPENGL | SDL_WINDOW_FULLSCREEN);
  }
  if(wnd == nullptr ) {
    printf("Fail to SDL_CreateWindow Bye! (%s)", SDL_GetError() );
    return -1;
  }
  // Going full screen can finish later: wait, or the size is not the final one
  SDL_SyncWindow(wnd);
  SDL_GetWindowSize(wnd,&width,&height);
  SDL_RaiseWindow(wnd);
#if HAVE_VULKAN
  Renderer * renderer = nullptr;
  if( g_use_vulkan ){
    renderer = new Renderer(wnd);
    renderer->setNativeWindow(wnd);
    VIDVulkan::getInstance()->setRenderer(renderer);
    // The menu needs nanovg before the first frame is drawn
    if( NanovgVulkanSetDevices(renderer->GetVulkanDevice(), renderer->GetVulkanPhysicalDevice(),
          renderer->getWindow()->GetVulkanRenderPass(), VK_NULL_HANDLE, 0) != 0 ) {
      return -1;
    }
    printf("Renderer: Vulkan\n");
  }else
#endif
  {
    glc = SDL_GL_CreateContext(wnd);
    if(glc == nullptr ) {
      printf("Fail to SDL_GL_CreateContext Bye! (%s)", SDL_GetError() );
      return -1;
    }
    printf("Renderer: OpenGL\n");
  }


  inputmng->init(g_keymap_filename);
  menu = new MenuScreen(wnd,width,height, g_keymap_filename, cdpath);
  menu->setConfigFile(g_keymap_filename);  
  menu->setCurrentGamePath(cdpath);

  if( yabauseinit() == -1 ) {
      printf("Fail to yabauseinit Bye! (%s)", SDL_GetError() );
      return -1;
  }

  VIDCore->Resize(0,0,width,height,1,Preference(cdpath).getInt("Aspect rate",0));
  
  YuiRevokeOGLOnThisThread();
#if defined(__RP64__) || defined(__N2__)
  YabThreadSetCurrentThreadAffinityMask(0x4);
#elif defined(__aarch64__) || defined(__arm__)
  YabThreadSetCurrentThreadAffinityMask(0x0);
#endif
  Uint32 evToggleMenu = SDL_RegisterEvents(1);
  inputmng->setToggleMenuEventCode(evToggleMenu);

  Uint32  evResetMenu = SDL_RegisterEvents(1);
  menu->setResetMenuEventCode(evResetMenu);

  Uint32  evPadMenu = SDL_RegisterEvents(1);
  menu->setTogglePadModeMenuEventCode(evPadMenu);

  Uint32  evToggleFps = SDL_RegisterEvents(1);
  menu->setToggleFpsCode(evToggleFps);

  Uint32  evToggleFrameSkip = SDL_RegisterEvents(1);
  menu->setToggleFrameSkip(evToggleFrameSkip);

  Uint32  evUpdateConfig = SDL_RegisterEvents(1);
  menu->setUpdateConfig(evUpdateConfig);

  Uint32  evOpenTray = SDL_RegisterEvents(1);
  menu->setOpenTrayMenuEventCode(evOpenTray);

  Uint32  evCloseTray = SDL_RegisterEvents(1);
  menu->setCloseTrayMenuEventCode(evCloseTray);

  Uint32  evSaveState = SDL_RegisterEvents(1);
  menu->setSaveStateEventCode(evSaveState);

  Uint32  evLoadState = SDL_RegisterEvents(1);
  menu->setLoadStateEventCode(evLoadState);

  std::string tmpfilename = home_dir + "tmp.png";

  //struct sched_param thread_param;
  //thread_param.sched_priority = 15; //sched_get_priority_max(SCHED_FIFO);
  //if ( pthread_setschedparam(pthread_self(), SCHED_FIFO, &thread_param) < -1 ) {
  //  LOG("sched_setscheduler");
  //}
  //setpriority( PRIO_PROCESS, 0, -8);
  GameCheck check(g_check_seconds, home_dir + "check_state.yss");
  int frame_cont = 0;
  int event_count = 0;
  while(true) {
    SDL_Event e;
    event_count = 0;
    while(SDL_PollEvent(&e)) {
      event_count++;
      if(e.type == SDL_EVENT_QUIT){
#if HAVE_VULKAN
        if( !g_use_vulkan )
#endif
        {
          glClearColor(0.0,0.0,0.0,1.0);
          glClear(GL_COLOR_BUFFER_BIT);
          SDL_GL_SwapWindow(wnd);
        }
        YabauseDeInit();
        SDL_Quit();
        return 0;
      }
      else if( e.type == evUpdateConfig ){
          inputmng->updateConfig();
      }
      else if(e.type == evToggleMenu){
        if( menu_show ){
          VIDCore->Resize(0,0,width,height,1,Preference(cdpath).getInt("Aspect rate",0));
          hideMenuScreen();           
        }else{
          menu_show = true;
          ScspMuteAudio(1);
          VdpRevoke();

          char pngname_base[256];
          snprintf(pngname_base,256,"%s/%s_", s_savepath, cdip->itemnum);
          menu->setCurrentGameId(pngname_base);

          inputmng->setMenuLayer(menu);
          YuiUseOGLOnThisThread();
#if HAVE_VULKAN
          // The menu replaces textures that the last frame may still use
          if( g_use_vulkan ) vkDeviceWaitIdle(renderer->GetVulkanDevice());
#endif
          saveScreenshot(tmpfilename.c_str());
#if HAVE_VULKAN
          if( !g_use_vulkan )
#endif
          {
            glUseProgram(0);
            glGetError();
            glBindBuffer(GL_ARRAY_BUFFER, 0);
            glBindBuffer(GL_PIXEL_UNPACK_BUFFER,0);
            glDisableVertexAttribArray(0);
            glDisableVertexAttribArray(1);
            glDisableVertexAttribArray(2);
            glDisable(GL_DEPTH_TEST);
            glDisable(GL_SCISSOR_TEST);
            glDisable(GL_STENCIL_TEST);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
          }

           SDL_ShowCursor();
          menu->setBackGroundImage( tmpfilename );
        }
      }

      else if(e.type == evResetMenu){
        YabauseReset();
        hideMenuScreen(); 
      }

      else if(e.type == evPadMenu ){
        if( padmode == 0 ){
          padmode = 1;
        }else{
          padmode = 0;
        }
        hideMenuScreen();         
      }

      else if(e.type == evToggleFps ){
        if( g_EnagleFPS == 0 ){
          g_EnagleFPS = 1;
        }else{
          g_EnagleFPS = 0;
        }
        hideMenuScreen();         
      }

      else if(e.type == evToggleFrameSkip ){
        if( g_frame_skip == 0 ){
          g_frame_skip = 1;
          EnableAutoFrameSkip();
        }else{
          g_frame_skip = 0;
          DisableAutoFrameSkip();
        }
        hideMenuScreen();         
      }
      else if(e.type == evOpenTray ){
        menu->setCurrentGamePath(cdpath);
        Cs2ForceOpenTray();
        if( !g_emulated_bios ) {
          hideMenuScreen();            
        }
      }
      else if(e.type == evCloseTray ){
        if( e.user.data1 != nullptr ){
          copyPath( cdpath, (const char*)e.user.data1 ); // too long: keep the old disc
          free(e.user.data1);
        }
        Cs2ForceCloseTray(CDCORE_ISO, cdpath );
        hideMenuScreen();     
      }

      else if(e.type == evSaveState ){

        int ret;
        time_t t = time(nullptr);
        YUI_LOG("MSG_SAVE_STATE");

        snprintf(last_state_filename, 256, "%s/%s_%d.yss", s_savepath, cdip->itemnum, e.user.code);
        ret = YabSaveState(last_state_filename);
        if( ret == 0 ){
          char pngname[256];
          snprintf(pngname,256,"%s/%s_%d.png", s_savepath, cdip->itemnum, e.user.code);
          fs::copy(tmpfilename, pngname, fs::copy_options::overwrite_existing );
        }
        hideMenuScreen();
      }

      else if(e.type == evLoadState ){
        int rtn;
        YUI_LOG("MSG_LOAD_STATE");

        // Find latest filename
        snprintf(last_state_filename, 256, "%s/%s_%d.yss", s_savepath, cdip->itemnum, e.user.code);
        rtn = YabLoadState(last_state_filename);
        switch(rtn){
          case 0:
          YUI_LOG("Load State: OK");
          break;
        case -1:
          YUI_LOG("Load State: File Not Found");
          break;
        case -2:
          YUI_LOG("Load State: Bad format");
           break;
        case -3:
          YUI_LOG("Load State: Bad format deep inside");
          break;                    
        default:
          YUI_LOG("Load State: Fail unkown");
          break;                    
        }
        hideMenuScreen();
      }

      inputmng->parseEvent(e);
      if( menu_show ){
        menu->onEvent( e );
      }
    }
    inputmng->handleJoyEvents();

    if( menu_show ){

      if( event_count > 0 ){
#if HAVE_VULKAN
        if( g_use_vulkan ){
          // nanovg has one set of buffers, so let the previous menu frame finish
          vkDeviceWaitIdle(renderer->GetVulkanDevice());
          VIDVulkan::getInstance()->renderExternal([&](
              VkDevice device, VkPhysicalDevice gpu, VkRenderPass renderPass, VkCommandBuffer commandBuffer ){
            NanovgVulkanSetDevices(device, gpu, renderPass, commandBuffer,
                renderer->getWindow()->GetPreTransFlag());
            menu->drawAll();
          });
        }else
#endif
        {
          glClearColor(0.0f, 0.0f, 0.0f, 1);
          glClear(GL_COLOR_BUFFER_BIT);
          menu->drawAll();
          SDL_GL_SwapWindow(wnd);
        }
      }else{
        usleep( 16*1000 );
      }
    }else{
      //printf("Frmae = %d \n", 0, 0, frame_cont);
      //frame_cont++;
      YabauseExec(); // exec one frame
      if( g_check_seconds > 0 && !check.frame() ){
        YabauseDeInit();
        SDL_Quit();
        remove(buppath);
        return check.passed() ? 0 : 1;
      }
    }
  }
  YabauseDeInit();
  SDL_Quit();
  return 0;
}

void hideMenuScreen(){
  SDL_HideCursor();
  menu_show = false;
  inputmng->setMenuLayer(nullptr);
#if HAVE_VULKAN
  if( !g_use_vulkan )
#endif
  {
    glClearColor(0.0f, 0.0f, 0.0f, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    SDL_GL_SwapWindow(wnd);
    glClear(GL_COLOR_BUFFER_BIT);
    SDL_GL_SwapWindow(wnd);
  }
  YuiRevokeOGLOnThisThread();
  VdpResume();
  ScspUnMuteAudio(1); 
}

int saveScreenshot( const char * filename ){
    
    int width;
    int height;
    unsigned char * buf = nullptr;
    unsigned char * bufRGB = nullptr;
    png_bytep * row_pointers = nullptr;
    int quality = 100; // best
    FILE * outfile = nullptr;
    int row_stride;
    int glerror;
    int u,v;
    int pmode;
    png_byte color_type;
    png_byte bit_depth; 
    png_structp png_ptr = nullptr;
    png_infop info_ptr = nullptr;
    int number_of_passes;
    int rtn = -1;
    const char * gpu_vendor = "Vulkan";
    const char * gpu_name = "";
    const char * gpu_version = "";
#if HAVE_VULKAN
    if( g_use_vulkan ){
        gpu_name = VIDVulkan::getInstance()->getRenderer()->GetVulkanPhysicalDeviceProperties().deviceName;
        VIDCore->GetScreenshot((void **)&buf, &width, &height);
        if( buf == nullptr ) {
            YUI_LOG("can't read the screen\n");
            goto FINISH;
        }
    }else
#endif
    {
        gpu_vendor = (const char *)glGetString(GL_VENDOR);
        gpu_name = (const char *)glGetString(GL_RENDERER);
        gpu_version = (const char *)glGetString(GL_VERSION);

        SDL_GetWindowSize( wnd, &width, &height);
        buf = (unsigned char *)malloc(width*height*4);
        if( buf == nullptr ) {
            YUI_LOG("not enough memory\n");
            goto FINISH;
        }

        glReadBuffer(GL_BACK);
        pmode = GL_RGBA;
        glGetError();
        glReadPixels(0, 0, width, height, pmode, GL_UNSIGNED_BYTE, buf);
        if( (glerror = glGetError()) != GL_NO_ERROR ){
            YUI_LOG("glReadPixels %04X\n",glerror);
            goto FINISH;
        }
    }
	
	for( u = 3; u <width*height*4; u+=4 ){
		buf[u]=0xFF;
	}
    row_pointers = (png_byte**)malloc(sizeof(png_bytep) * height);
    for (v=0; v<height; v++)
        row_pointers[v] = (png_byte*)&buf[ (height-1-v) * width * 4];

    // save as png
    if ((outfile = fopen(filename, "wb")) == nullptr) {
        YUI_LOG("can't open %s\n", filename);
        goto FINISH;
    }

    /* initialize stuff */
    png_ptr = png_create_write_struct(PNG_LIBPNG_VER_STRING, nullptr, nullptr, nullptr);

    if (!png_ptr){
        YUI_LOG("[write_png_file] png_create_write_struct failed");
        goto FINISH;
    }

    info_ptr = png_create_info_struct(png_ptr);
    if (!info_ptr){
        YUI_LOG("[write_png_file] png_create_info_struct failed");
        goto FINISH;
    }

    if (setjmp(png_jmpbuf(png_ptr))){
        YUI_LOG("[write_png_file] Error during init_io");
        goto FINISH;
    }
    /* write header */
    png_init_io(png_ptr, outfile);
    
    if (setjmp(png_jmpbuf(png_ptr))){
        YUI_LOG("[write_png_file] Error during writing header");
        goto FINISH;
    }
    bit_depth = 8;
    color_type = PNG_COLOR_TYPE_RGB_ALPHA;
    png_set_IHDR(png_ptr, info_ptr, width, height,
        bit_depth, color_type, PNG_INTERLACE_NONE,
        PNG_COMPRESSION_TYPE_BASE, PNG_FILTER_TYPE_BASE);
    //png_set_gAMA(png_ptr, info_ptr, 1.0);
    {
        png_text text[3];
        int txt_fields = 0;
        char desc[256];
        
        time_t      gmt;
        png_time    mod_time;
        
        time(&gmt);
        png_convert_from_time_t(&mod_time, gmt);
        png_set_tIME(png_ptr, info_ptr, &mod_time);
    
        text[txt_fields].key = (png_charp)"Title";
        text[txt_fields].text = Cs2GetCurrentGmaecode();
        text[txt_fields].compression = PNG_TEXT_COMPRESSION_NONE;
        txt_fields++;

        snprintf( desc, sizeof(desc), "Tarvos Version %s\n VENDER: %s\n RENDERER: %s\n VERSION %s\n",YAB_VERSION,gpu_vendor,gpu_name,gpu_version);
        text[txt_fields].key = (png_charp)"Description";
        text[txt_fields].text=desc;
        text[txt_fields].compression = PNG_TEXT_COMPRESSION_NONE;
        txt_fields++;
        
        png_set_text(png_ptr, info_ptr, text,txt_fields);
    }       
    png_write_info(png_ptr, info_ptr);


    /* write bytes */
    if (setjmp(png_jmpbuf(png_ptr))){
        YUI_LOG("[write_png_file] Error during writing bytes");
        goto FINISH;
    }
    png_write_image(png_ptr, row_pointers);

    /* end write */
    if (setjmp(png_jmpbuf(png_ptr))){
        YUI_LOG("[write_png_file] Error during end of write");
        goto FINISH;
    }
    
    png_write_end(png_ptr, nullptr);
    rtn = 0;
FINISH: 
    if(png_ptr) png_destroy_write_struct(&png_ptr, &info_ptr);
    if(outfile) fclose(outfile);
    if(buf) free(buf);
    if(bufRGB) free(bufRGB);
    if(row_pointers) free(row_pointers);
    return rtn;
}

extern "C" {

  int YabauseThread_IsUseBios() {
    //if( s_biospath == NULL){
    //    return 1;
    //}
    return 0;

  }

  const char * YabauseThread_getBackupPath() {
    //return s_buppath;
    return nullptr;
  }

  void YabauseThread_setUseBios(int use) {


  }

  char tmpbakcup[256];
  void YabauseThread_setBackupPath( const char * buf) {
      //strcpy(tmpbakcup,buf);
      //s_buppath = tmpbakcup;
  }

  void YabauseThread_resetPlaymode() {
      //if( s_playrecord_path != NULL ){
      //    free(s_playrecord_path);
      //    s_playrecord_path = NULL;
      //}
      //s_buppath = GetMemoryPath();
  }

  void YabauseThread_coldBoot() {
    //YabauseDeInit();
    //YabauseInit();
    //YabauseReset();
  }
}
