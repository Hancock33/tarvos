#pragma once

#include <string>

// Plays a game without anyone at the pad and reports how it went, for --check.
// Call frame() once after every emulated frame.
class GameCheck {
public:
  GameCheck( int seconds, const std::string & statefile ) : seconds_(seconds), statefile_(statefile) {}

  // False when the check is over
  bool frame();
  bool passed() const { return passed_; }

private:
  void pressButtons();
  void eachSecond();
  void checkSaveState();
  void report();

  int seconds_;
  std::string statefile_;
  bool passed_ = false;

  int frames_ = 0;            // emulated so far
  int second_ = 0;            // emulated seconds so far
  unsigned long long mark_ = 0;     // when this second started, in ticks
  unsigned long long pausedTicks_ = 0; // spent on the save state in this second

  double playTime_ = 0;       // real seconds the measured part took
  int playSeconds_ = 0;       // emulated seconds in it
  double slowest_ = 0;        // speed of the slowest second, in percent
  int skipped_ = 0;           // frames not drawn
  unsigned int gaps_ = 0;     // times the sound ran dry
  unsigned int gapsBefore_ = 0;

  unsigned long long picture_ = 0;  // hash of the video memory
  int stillFor_ = 0;          // seconds since the picture last changed
  int stillLongest_ = 0;

  std::string save_ = "not reached";
};
