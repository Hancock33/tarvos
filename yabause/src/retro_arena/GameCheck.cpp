#include "GameCheck.h"

#include <cstdio>
#include <cstring>

extern "C" {
#include "yabause.h"
#include "cs2.h"
#include "memory.h"
#include "peripheral.h"
#include "scsp.h"
#include "sndsdl.h"
#include "vdp1.h"
#include "vdp2.h"
#include "yui.h"

extern u32 show_skipped_frame; // updated once a second by vdp2.cpp
}

// The first seconds load the game and compile shaders, so they aren't timed
static constexpr int WARMUP_SECONDS = 5;
// A picture that stays the same this long, with buttons being pressed, is
// taken for a freeze
static constexpr int FROZEN_SECONDS = 20;
// Below this the game runs slow
static constexpr double SLOW_PERCENT = 97.0;

static unsigned long long hashBytes( unsigned long long h, const void * data, size_t size ){
  const unsigned char * p = (const unsigned char *)data;
  for( ; size >= 8; p += 8, size -= 8 ){
    unsigned long long v;
    memcpy(&v, p, 8);
    h = (h ^ v) * 0x100000001b3ull;
    h ^= h >> 29;
  }
  return h;
}

static unsigned long long hashPicture(){
  unsigned long long h = 0xcbf29ce484222325ull;
  h = hashBytes(h, Vdp1Ram, 0x80000);
  h = hashBytes(h, Vdp2Ram, 0x80000);
  h = hashBytes(h, Vdp2ColorRam, 0x1000);
  return h;
}

static unsigned long long hashMachine(){
  unsigned long long h = hashPicture();
  h = hashBytes(h, HighWram, 0x100000);
  h = hashBytes(h, LowWram, 0x100000);
  return h;
}

// Start and A in turn, a short press each second: enough to get through
// titles and menus, and to unpause what Start has paused.
void GameCheck::pressButtons(){
  const int fps = yabsys.IsPal ? 50 : 60;
  static PerPad_struct * pad = nullptr;
  if( frames_ == 1 ){
    PerPortReset();
    pad = PerPadAdd(&PORTDATA1);
  }
  if( pad == nullptr || second_ < WARMUP_SECONDS ) return;

  const int at = frames_ % (fps * 2);
  if( at == 0 ) PerPadStartPressed(pad);
  else if( at == 6 ) PerPadStartReleased(pad);
  else if( at == fps ) PerPadAPressed(pad);
  else if( at == fps + 6 ) PerPadAReleased(pad);
}

// Saves, plays on for a second and loads: the memory has to be what it was.
void GameCheck::checkSaveState(){
  static unsigned long long saved;
  const int at = seconds_ / 2;

  if( second_ != at && second_ != at + 1 ) return;

  const unsigned long long start = YabauseGetTicks();

  // The way the menu does it
  ScspMuteAudio(1);
  VdpRevoke();
  YuiUseOGLOnThisThread();
  if( second_ == at ){
    saved = hashMachine();
    save_ = YabSaveState(statefile_.c_str()) == 0 ? "saved" : "can't save";
  }else if( save_ == "saved" ){
    if( YabLoadState(statefile_.c_str()) != 0 ) save_ = "can't load";
    else save_ = hashMachine() == saved ? "ok" : "memory differs after loading";
    remove(statefile_.c_str());
  }
  YuiRevokeOGLOnThisThread();
  VdpResume();
  ScspUnMuteAudio(1);

  pausedTicks_ += YabauseGetTicks() - start;
}

void GameCheck::eachSecond(){
  const unsigned long long now = YabauseGetTicks();
  const double took = (double)(now - mark_ - pausedTicks_) / (double)yabsys.tickfreq;
  // Sound can run dry while the state is saved or loaded, which isn't the
  // game's fault
  const bool timed = second_ > WARMUP_SECONDS && pausedTicks_ == 0;
  mark_ = now;
  pausedTicks_ = 0;

  if( timed && took > 0 ){
    const double speed = 100.0 / took;
    if( playSeconds_ == 0 || speed < slowest_ ) slowest_ = speed;
    playTime_ += took;
    playSeconds_++;
    skipped_ += (int)show_skipped_frame;
#ifdef HAVE_LIBSDL
    gaps_ += SNDSDLGaps - gapsBefore_;
#endif
  }
#ifdef HAVE_LIBSDL
  gapsBefore_ = SNDSDLGaps;
#endif

  const unsigned long long picture = hashPicture();
  stillFor_ = picture == picture_ ? stillFor_ + 1 : 0;
  picture_ = picture;
  if( stillFor_ > stillLongest_ ) stillLongest_ = stillFor_;
}

void GameCheck::report(){
  const double speed = playTime_ > 0 ? 100.0 * playSeconds_ / playTime_ : 0;
#ifdef HAVE_LIBSDL
  const bool heard = SNDSDLHeard != 0;
#else
  const bool heard = false;
#endif
  std::string why;
  const auto fail = [&why]( const char * reason ){
    if( !why.empty() ) why += ", ";
    why += reason;
  };

  if( cdip == nullptr || cdip->itemnum[0] == 0 ) fail("no Saturn game on the disc");
  if( speed < SLOW_PERCENT ) fail("slow");
  if( stillFor_ >= FROZEN_SECONDS ) fail("frozen picture");
  if( !heard ) fail("no sound");
  if( save_ != "ok" ) fail("save state");

  passed_ = why.empty();
  printf("CHECK %s speed=%.1f%% slowest=%.1f%% hz=%d skipped=%d soundgaps=%u still=%ds save=\"%s\"%s%s\n",
    passed_ ? "PASS" : "FAIL", speed, slowest_, yabsys.IsPal ? 50 : 60, skipped_, gaps_,
    stillLongest_, save_.c_str(), passed_ ? "" : " problem: ", why.c_str());
  fflush(stdout);
}

bool GameCheck::frame(){
  if( frames_ == 0 ) mark_ = YabauseGetTicks();
  frames_++;
  pressButtons();

  if( frames_ % (yabsys.IsPal ? 50 : 60) != 0 ) return true;

  second_++;
  eachSecond();
  checkSaveState();
  if( second_ < seconds_ ) return true;

  report();
  return false;
}
