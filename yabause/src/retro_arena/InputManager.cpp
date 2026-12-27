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

#include "InputManager.h"
#include "InputConfig.h"
//#include "Settings.h"
//#include "Window.h"
//#include "Log.h"
#include "pugixml/pugixml.hpp"
#include <algorithm>
#include <filesystem>
//#include "platform.h"
#include <iostream>

#include <stdio.h>
#include <execinfo.h>
#include <signal.h>
#include <stdlib.h>
#include <unistd.h>

#include "MenuScreen.h"
extern "C"{
#include "yabause.h"
#include "peripheral.h"
}

using namespace::std;

#include <iostream>
#include <fstream>
#include <sstream>
#include <iomanip>

#include <nlohmann/json.hpp>
using json = nlohmann::json;

#define PADLOG(...)
//#define PADLOG printf

#define KEYBOARD_MASK 0x80000000
#define SDL_MAX_AXIS_VALUE 0x110000
#define SDL_MIN_AXIS_VALUE 0x100000
#define SDL_HAT_VALUE 0x200000
#define SDL_MEDIUM_AXIS_VALUE (int)(32768 / 2)
#define SDL_BUTTON_PRESSED 1
#define SDL_BUTTON_RELEASED 0
//unsigned int SDL_PERCORE_INITIALIZED = 0;
//unsigned int SDL_PERCORE_JOYSTICKS_INITIALIZED = 0;
static unsigned int SDL_HAT_VALUES[] = { SDL_HAT_UP, SDL_HAT_RIGHT, SDL_HAT_LEFT, SDL_HAT_DOWN };
static const unsigned int SDL_HAT_VALUES_NUM = sizeof(SDL_HAT_VALUES) / sizeof(SDL_HAT_VALUES[0]);

#define KEYBOARD_GUID_STRING "-1"

// SO HEY POTENTIAL POOR SAP WHO IS TRYING TO MAKE SENSE OF ALL THIS (by which I mean my future self)
// There are like four distinct IDs used for joysticks (crazy, right?)
// 1. Device index - this is the "lowest level" identifier, and is just the Nth joystick plugged in to the system (like /dev/js#).
//    It can change even if the device is the same, and is only used to open joysticks (required to receive SDL events).
// 2. SDL_JoystickID - this is an ID for each joystick that is supposed to remain consistent between plugging and unplugging.
//    ES doesn't care if it does, though.
// 3. "Device ID" - this is something I made up and is what InputConfig's getDeviceID() returns.  
//    This is actually just an SDL_JoystickID (also called instance ID), but -1 means "keyboard" instead of "error."
// 4. Joystick GUID - this is some squashed version of joystick vendor, version, and a bunch of other device-specific things.
//    It should remain the same across runs of the program/system restarts/device reordering and is what I use to identify which joystick to load.

namespace fs = std::filesystem;

InputManager* InputManager::mInstance = nullptr;
// Pad number -> SDL joystick ID, 0 where the number is free
static std::vector<SDL_JoystickID> pad_ids;

static int padNumber( SDL_JoystickID id ){
  for( size_t i = 0; i < pad_ids.size(); i++ ){
    if( pad_ids[i] == id ) return (int)i;
  }
  return -1;
}

InputManager::InputManager()
{
}

InputManager::~InputManager()
{
  deinit();
}

InputManager* InputManager::getInstance()
{
  if(!mInstance)
    mInstance = new InputManager();

  return mInstance;
}

#define MAKE_PAD(a,b) ((a<<24)|(b))

uint32_t genid( int user, int joyId, const Input & result ){
  if( result.type == TYPE_AXIS ){
    return MAKE_PAD(0,((joyId << 18)|SDL_MAX_AXIS_VALUE|result.id));
  }else{
    return MAKE_PAD(0,((joyId << 18)|result.id));
  }
}


uint32_t genidjson( int user, int joyId, const json & result ){

 // PADLOG("Keymap: user %d, joyid %d, type %s, id %d, val %d\n", 0, joyId, 
 // result["type"].get<string>().c_str(), 
 // result["id"].get<int>(),
 // result["value"].get<int>()
 // );

  if( result["type"] == "axis" ){
    if( result["value"].get<int>() < 0 ){
      return MAKE_PAD(0,((joyId << 18)|SDL_MIN_AXIS_VALUE|result["id"].get<int>() ));      
    }else{
      return MAKE_PAD(0,((joyId << 18)|SDL_MAX_AXIS_VALUE|result["id"].get<int>() ));
    }
  }else if( result["type"] == "hat" ){
    return MAKE_PAD(0, (joyId << 18) | SDL_HAT_VALUE | ( (result["value"].get<int>()) <<4) | result["id"].get<int>());
  }else if( result["type"] == "key" ){
    return result["id"].get<int>() | KEYBOARD_MASK ;
  }
  
  return MAKE_PAD(0,((joyId << 18)|result["id"].get<int>()));
}

uint32_t genidAnalogjson( int user, int joyId, const json & result ){
  PADLOG("Keymap: user %d, joyid %d, type %s, id %d, val %d\n", 0, joyId, 
  result["type"].get<string>().c_str(), 
  result["id"].get<int>(),
  result["value"].get<int>()
  );
  return MAKE_PAD(0,((joyId << 18)|SDL_MEDIUM_AXIS_VALUE|result["id"].get<int>() ));
}


// Binds an analog trigger. It follows the pad's own L/R mapping: a trigger that
// is an axis gives its full range, a button or hat gives pressed or released.
static void setAnalogTrigger( void * padbits, int user, int joyId, const json & player,
                              const char * digital, const char * analog, u8 name ){
  if( player.find(digital) != player.end() ){
    const json & in = player[digital];
    PerSetKey( in["type"] == "axis" ? genidAnalogjson(user,joyId,in) : genidjson(user,joyId,in), name, padbits );
  }else if( player.find(analog) != player.end() ){
    PerSetKey( genidAnalogjson(user,joyId,player[analog]), name, padbits );
  }
}

// The digital pad has no stick, so the left stick works as a second D-pad there.
// Each direction gets a key of its own, which updateStickDpads() presses for as
// long as either the D-pad or the stick is held.
#define STICK_DPAD_KEY 0x40000000

struct StickDpad {
  struct Direction {
    u32 key = 0;
    string type; // of the D-pad input, empty if it has none
    int id = 0;
    int value = 0;
    int axis = -1; // of the stick
    int sign = 0;
  };
  int joyId = 0;
  Direction directions[4];
};
static std::vector<StickDpad> stick_dpads;

static bool isDirectionHeld( SDL_Joystick * joy, const StickDpad::Direction & dir ){
  const auto pushed = [joy]( int axis, int sign ){
    return SDL_GetJoystickAxis( joy, axis ) * sign > SDL_MEDIUM_AXIS_VALUE;
  };
  if( dir.axis >= 0 && pushed( dir.axis, dir.sign ) ) return true;
  if( dir.type == "axis" ) return pushed( dir.id, dir.value < 0 ? -1 : 1 );
  if( dir.type == "hat" ) return ( SDL_GetJoystickHat( joy, dir.id ) & dir.value ) != 0;
  if( dir.type == "button" ) return SDL_GetJoystickButton( joy, dir.id );
  return false;
}

static void updateStickDpads( const std::map<int, SDL_Joystick*> & joysticks ){
  for( const auto & pad : stick_dpads ){
    const auto it = joysticks.find( pad.joyId );
    for( const auto & dir : pad.directions ){
      if( it != joysticks.end() && isDirectionHeld( it->second, dir ) ) PerKeyDown( dir.key );
      else PerKeyUp( dir.key );
    }
  }
}

static void addStickDpad( void * padbits, int user, int joyId, const json & player ){
  static const struct { const char * dpad; const char * stick; int sign; u8 name; } inputs[4] = {
    { "up", "analogy", -1, PERPAD_UP }, { "down", "analogy", 1, PERPAD_DOWN },
    { "left", "analogx", -1, PERPAD_LEFT }, { "right", "analogx", 1, PERPAD_RIGHT },
  };
  StickDpad pad;
  pad.joyId = joyId;
  for( int i = 0; i < 4; i++ ){
    StickDpad::Direction & dir = pad.directions[i];
    dir.key = STICK_DPAD_KEY | (user << 2) | i;
    const auto dpad = player.find( inputs[i].dpad );
    if( dpad != player.end() ){
      dir.type = (*dpad)["type"].get<string>();
      dir.id = (*dpad)["id"].get<int>();
      dir.value = (*dpad)["value"].get<int>();
    }
    const auto stick = player.find( inputs[i].stick );
    if( stick != player.end() && (*stick)["type"] == "axis" ){
      dir.axis = (*stick)["id"].get<int>();
      dir.sign = inputs[i].sign;
    }
    PerSetKey( dir.key, inputs[i].name, padbits );
  }
  stick_dpads.push_back( pad );
}

int setPlayerKeys( void * padbits, int user, int joyId, const json & player ){

    if( player.find("up") != player.end()) PerSetKey(genidjson(user,joyId,player["up"]),PERPAD_UP, padbits);
    if( player.find("down") != player.end()) PerSetKey(genidjson(user,joyId,player["down"]),PERPAD_DOWN, padbits);
    if( player.find("left") != player.end()) PerSetKey(genidjson(user,joyId,player["left"]),PERPAD_LEFT, padbits);
    if( player.find("right") != player.end()) PerSetKey(genidjson(user,joyId,player["right"]),PERPAD_RIGHT, padbits);
    if( player.find("start") != player.end()) PerSetKey(genidjson(user,joyId,player["start"]), PERPAD_START, padbits);
    if( player.find("a") != player.end()) PerSetKey(genidjson(user,joyId,player["a"]),PERPAD_A, padbits);
    if( player.find("b") != player.end()) PerSetKey(genidjson(user,joyId,player["b"]),PERPAD_B, padbits);
    if( player.find("c") != player.end()) PerSetKey(genidjson(user,joyId,player["c"]),PERPAD_C, padbits);
    if( player.find("x") != player.end()) PerSetKey(genidjson(user,joyId,player["x"]),PERPAD_X, padbits);
    if( player.find("y") != player.end()) PerSetKey(genidjson(user,joyId,player["y"]),PERPAD_Y, padbits);
    if( player.find("z") != player.end()) PerSetKey(genidjson(user,joyId,player["z"]),PERPAD_Z, padbits);
    if( player.find("l") != player.end()) PerSetKey(genidjson(user,joyId,player["l"]),PERPAD_LEFT_TRIGGER, padbits);
    if( player.find("r") != player.end())PerSetKey(genidjson(user,joyId,player["r"]),PERPAD_RIGHT_TRIGGER, padbits);    

    if( player.find("analogx") != player.end()) {
      PerSetKey(genidAnalogjson(user,joyId,player["analogx"]), PERANALOG_AXIS1, padbits);
    }
    if( player.find("analogy") != player.end()) {
      PerSetKey(genidAnalogjson(user,joyId,player["analogy"]), PERANALOG_AXIS2, padbits);
    }
    setAnalogTrigger( padbits, user, joyId, player, "l", "analogleft", PERANALOG_AXIS4 );
    setAnalogTrigger( padbits, user, joyId, player, "r", "analogright", PERANALOG_AXIS3 );

    // After the keys above, to take over the four directions
    if( joyId >= 0 && ((PerPad_struct *)padbits)->perid == PERPAD ) addStickDpad( padbits, user, joyId, player );
    return 0;
}

void InputManager::genJoyString( string & out, int id, const string & name, const string & guid ){
  std::stringstream ss;
  ss << id << "_" << name << "_" << guid;
  out = ss.str();
  //cout << out << endl;
}

string InputManager::getJoyName( SDL_Joystick * joy ){
  const char * name = SDL_GetJoystickName(joy);
  return name != nullptr ? name : "";
}

string InputManager::getJoyGuid( SDL_Joystick * joy ){
  char guid[65];
  SDL_GUIDToString(SDL_GetJoystickGUID(joy), guid, sizeof(guid));
  return guid;
}

void InputManager::genJoyString( string & out, int id, SDL_Joystick * joy ){
  genJoyString( out, id, getJoyName(joy), getJoyGuid(joy) );
}

// The number of the connected pad with this key map name, or -2
static int findPad( const string & name ){
  for( size_t i = 0; i < pad_ids.size(); i++ ){
    SDL_Joystick * joy = pad_ids[i] ? SDL_GetJoystickFromID(pad_ids[i]) : nullptr;
    if( joy == nullptr ) continue;
    string joy_name_and_guid;
    InputManager::genJoyString( joy_name_and_guid, (int)i, joy );
    if( name == joy_name_and_guid ) return (int)i;
  }
  return -2;
}

static bool anyPads(){
  return std::any_of( pad_ids.begin(), pad_ids.end(), []( SDL_JoystickID id ){ return id != 0; } );
}

int setDefalutSettings( void * padbits ){

    // Set Defaults
    PerSetKey(SDLK_UP | KEYBOARD_MASK,PERPAD_UP, padbits);
    PerSetKey(SDLK_DOWN | KEYBOARD_MASK,PERPAD_DOWN, padbits);
    PerSetKey(SDLK_LEFT | KEYBOARD_MASK,PERPAD_LEFT, padbits);
    PerSetKey(SDLK_RIGHT | KEYBOARD_MASK,PERPAD_RIGHT, padbits);
    PerSetKey(SDLK_RETURN | KEYBOARD_MASK, PERPAD_START, padbits);
    PerSetKey(SDLK_Z | KEYBOARD_MASK,PERPAD_A, padbits);
    PerSetKey(SDLK_X | KEYBOARD_MASK,PERPAD_B, padbits);
    PerSetKey(SDLK_C | KEYBOARD_MASK,PERPAD_C, padbits);
    PerSetKey(SDLK_A | KEYBOARD_MASK,PERPAD_X, padbits);
    PerSetKey(SDLK_S | KEYBOARD_MASK,PERPAD_Y, padbits);
    PerSetKey(SDLK_D | KEYBOARD_MASK,PERPAD_Z, padbits);
    PerSetKey(SDLK_Q | KEYBOARD_MASK,PERPAD_LEFT_TRIGGER, padbits);
    PerSetKey(SDLK_E | KEYBOARD_MASK,PERPAD_RIGHT_TRIGGER, padbits); 

    return 0;
}

int mapKeys( const json & configs ){
  void * padbits;
  int user = 0;
  PerPortReset();
  stick_dpads.clear();

  if( !anyPads() ){

    PADLOG("No joystick is found force to keyboard\n");
    padbits = PerPadAdd(&PORTDATA1);
    if( configs.find("player1") == configs.end() ){
      return setDefalutSettings(padbits);
    }
    json p = configs["player1"];
    if( p["DeviceID"].get<int>() == -1 ){
      std::string guid = p["deviceGUID"];
      if( configs.find(guid) != configs.end() ){
        json dev = configs[ guid ];
        setPlayerKeys( padbits, 0, -1, dev );
        return 0;
      }
    }
    return setDefalutSettings(padbits);
  }

  if( configs.find("player1") == configs.end() ) return setDefalutSettings(padbits);

  json p1 = configs["player1"];

  try {
    if( !p1.is_null() ){

      string name_guid;
      int u_joyId = p1["DeviceID"];
      string u_JoyName = p1["deviceName"];
      string u_JoyGuid = p1["deviceGUID"];
      InputManager::genJoyString( name_guid, u_joyId, u_JoyName, u_JoyGuid );

      int joyId = -2;
      if( p1["DeviceID"] == -1 ){
        PADLOG("Player1: %s is selected\n",p1["deviceName"].get<std::string>().c_str() );
        joyId = -1;
      }else{
        joyId = findPad( name_guid );
        if( joyId != -2 ) PADLOG("Player1: %s(%d) is selected\n",name_guid.c_str(), joyId );
      }
      if( joyId != -2 ) {
        if( p1["padmode"].is_null() || p1["padmode"] == 0 ){
          padbits = PerPadAdd(&PORTDATA1);
          PADLOG("Player1: Switch to Pad mode\n");
        }else{
          padbits = Per3DPadAdd(&PORTDATA1);
          PADLOG("Player1: Switch to Analog mode\n");
        }
        InputManager::genJoyString( name_guid, joyId, p1["deviceName"], p1["deviceGUID"] );
        if( configs.find(name_guid) != configs.end()){
          json dev = configs[ name_guid ];
          setPlayerKeys( padbits, user, joyId, dev );
        }
      }
    }
  }catch( json::type_error & e ){
         std::cout << "message: " << e.what() << '\n'
                   << "exception id: " << e.id << std::endl;
/*
        void *array[10];
        size_t size;
        size = backtrace(array, 10);
        backtrace_symbols_fd(array, size, STDERR_FILENO);
*/
        void *trace_elems[20];
        int trace_elem_count(backtrace(trace_elems, 20));
        char **stack_syms(backtrace_symbols(trace_elems, trace_elem_count));
        for(int i=0 ; i != trace_elem_count; ++i)
        {
            cout << stack_syms[i] << "\n";
        }
        free(stack_syms);

        return -1;
  }

  // Is there player2 settings?
  if( configs.find("player2") == configs.end() ) return 0;

  json p2;
  p2 = configs["player2"];

  try {
    user = 1;
    if( !p2.is_null() ){

      string name_guid;
      int u_joyId = p2["DeviceID"];
      string u_JoyName = p2["deviceName"];
      string u_JoyGuid = p2["deviceGUID"];
      InputManager::genJoyString( name_guid, u_joyId, u_JoyName, u_JoyGuid );

      int joyId = -2;
      if( p2["DeviceID"] == -1 ){
        PADLOG("Player2: %s is selected\n",p2["deviceName"].get<std::string>().c_str() );
        joyId = -1;
      }else{
        joyId = findPad( name_guid );
        if( joyId != -2 ) PADLOG("Player2: %s(%d) is selected\n",name_guid.c_str(), joyId );
      }
      if( joyId != -2 ) {
        if( p2["padmode"].is_null() || p2["padmode"] == 0 ){
          padbits = PerPadAdd(&PORTDATA2);
          PADLOG("Player2: Switch to Pad mode\n");
        }else{
          padbits = Per3DPadAdd(&PORTDATA2);
          PADLOG("Player2: Switch to Analog mode\n");
        }
        string name_guid;
        InputManager::genJoyString( name_guid, joyId, p2["deviceName"], p2["deviceGUID"] );
        if( configs.find(name_guid) != configs.end()){
          json dev = configs[ name_guid ];
          setPlayerKeys( padbits, user, joyId, dev );
        }
      }
    }
  }catch( json::type_error & e){
         std::cout << "message: " << e.what() << '\n'
                   << "exception id: " << e.id << std::endl;
        return -1;
  }
  return 0;
}

void InputManager::updateConfig(){
  json j;
  std::ifstream fin( config_fname_ );
  fin >> j;
  fin.close();
  mapKeys(j);
  mapMenuInputsFromKeymap(j);
}

// Gives the players whose pad type is auto the one that suits the disc
void InputManager::applyAutoPads( bool analog ){
  std::ifstream fin( config_fname_ );
  if( !fin ) return;
  json j;
  fin >> j;
  fin.close();

  bool changed = false;
  for( int i = 0; i < 2; i++ ){
    const string player = "player" + std::to_string(i+1);
    if( start_pad_[i] != PadType::AUTO ) continue;
    if( j.find(player) == j.end() || !j[player].is_object() ) continue;
    j[player]["padmode"] = analog ? 1 : 0;
    printf("Player %d pad: %s (auto)\n", i+1, analog ? "analog" : "digital");
    changed = true;
  }
  if( !changed ) return;

  std::ofstream out( config_fname_ );
  out << j.dump(2);
  out.close();
  mapKeys(j);
}

int InputManager::getCurrentPadMode( int user ){
  json j;
  std::ifstream fin( config_fname_ );
  fin >> j;
  fin.close();
  if( user == 0 ){
    return j["player1"]["padmode"];
  }
  return 0;
}

void InputManager::setGamePadomode( int user, int mode ){

  json j;
  std::ifstream fin( config_fname_ );
  fin >> j;
  fin.close();

  if( user == 0 ){
    PADLOG("User mode %d\n", mode );
    j["player1"]["padmode"] = mode;
    mapKeys(j);
    std::ofstream out(config_fname_);
    out << j.dump(2);
    out.close();
  }

}

/*
struct Input
{
public:
  int device;
  InputType type;
  int id;
  int value;
  bool configured;
*/

const std::string input_types[] = {
  "axis",
  "button",
  "hat",
  "key"
};


int getPlayerJsonFromInputConfig( int joy, InputConfig * inputconfig, json & player ) {
  
  if( inputconfig == nullptr ){
    return -1;
  }

  const std::string p = "player" + std::to_string(joy+1);

  std::string guid;

  player[p]["padmode"] = 0;
  player[p]["DeviceID"]   = inputconfig->getDeviceId();
  player[p]["deviceName"] = inputconfig->getDeviceName();
  player[p]["deviceGUID"] = inputconfig->getDeviceGUIDString();
  InputManager::genJoyString( guid, inputconfig->getDeviceId(), inputconfig->getDeviceName(), inputconfig->getDeviceGUIDString());

  // Keyborad
  if( inputconfig->getDeviceId() == -1 ){ 
    player[p]["padmode"] = 0;
  }

  Input result;
  inputconfig->getInputByName("y", &result);
  player[guid]["a"] ={ { "type", input_types[result.type] },{ "id", result.id },{ "value", result.value } };

  inputconfig->getInputByName("b", &result);
  player[guid]["b"] = { { "type", input_types[result.type] },{ "id", result.id },{ "value", result.value } };

  inputconfig->getInputByName("a", &result);
  player[guid]["c"] = { { "type", input_types[result.type] },{ "id", result.id },{ "value", result.value } } ;

  inputconfig->getInputByName("x", &result);
  player[guid]["x"] = { { "type", input_types[result.type] },{ "id", result.id },{ "value", result.value } };

  inputconfig->getInputByName("leftshoulder", &result);
  player[guid]["y"] = { { "type", input_types[result.type] },{ "id", result.id },{ "value", result.value } };

  inputconfig->getInputByName("rightshoulder", &result);
  player[guid]["z"] = { { "type", input_types[result.type] },{ "id", result.id },{ "value", result.value } };

  inputconfig->getInputByName("lefttrigger", &result);
  player[guid]["l"] = { { "type", input_types[result.type] },{ "id", result.id },{ "value", result.value } } ;

  inputconfig->getInputByName("righttrigger", &result);
  player[guid]["r"] = { { "type", input_types[result.type] },{ "id", result.id },{ "value", result.value } };

  inputconfig->getInputByName("up", &result);
  player[guid]["up"] = { { "type", input_types[result.type] },{ "id", result.id },{ "value", result.value } };

  inputconfig->getInputByName("down", &result);
  player[guid]["down"] = { { "type", input_types[result.type] },{ "id", result.id },{ "value", result.value } };

  inputconfig->getInputByName("left", &result);
  player[guid]["left"] = { { "type", input_types[result.type] },{ "id", result.id },{ "value", result.value } };

  inputconfig->getInputByName("right", &result);
  player[guid]["right"] = { { "type", input_types[result.type] },{ "id", result.id },{ "value", result.value } };

  //inputconfig->getInputByName("leftanalogup", &result);
  player[guid]["analogx"] = { { "type", "axis" },{ "id", 0 },{ "value", 0 } };

  //inputconfig->getInputByName("leftanalogdown", &result);
  player[guid]["analogy"] = { { "type", "axis" },{ "id", 1 },{ "value", 0 } };

  //inputconfig->getInputByName("leftanalogleft", &result);
  player[guid]["analogleft"] = { { "type", "axis" },{ "id", 4 },{ "value", 0 } };

  //inputconfig->getInputByName("leftanalogright", &result);
  player[guid]["analogright"] = { { "type", "axis" },{ "id", 5 },{ "value", 0 } };

  inputconfig->getInputByName("start", &result);
  player[guid]["start"] = { { "type", input_types[result.type] },{ "id", result.id },{ "value", result.value } };

  inputconfig->getInputByName("select", &result);
  player[guid]["select"] = { { "type", input_types[result.type] },{ "id", result.id },{ "value", result.value } };


  return 0;

}

void InputManager::saveInputConfig( const std::string & guid , const std::string & key , const std::string & type, int id , int value){
  json j;
  
  std::ifstream fin( config_fname_ );
  fin >> j;
  fin.close();

  j[guid][key] = { { "type", type },{ "id", id },{ "value", value } };

  std::ofstream out( config_fname_ );
  out << j.dump(2);
  out.close();
}

int InputManager::convertFromEmustationFile( const std::string & fname ){
 
  json joystics;

  if( mInputConfigs.size() == 0 ){
    
    mKeyboardInputConfig = std::make_unique<InputConfig>(DEVICE_KEYBOARD, "Keyboard", KEYBOARD_GUID_STRING);
    if( loadInputConfig(mKeyboardInputConfig.get()) ){
      getPlayerJsonFromInputConfig(0, mKeyboardInputConfig.get(), joystics );
    }else{

      // Set Defalut Key
      joystics["player1"]["DeviceID"]= -1;
      joystics["player1"]["padmode"] = 0;
      joystics["player1"]["deviceGUID"] = "-1";
      joystics["player1"]["deviceName"] = "Keyboard";
      joystics["-1"]["a"] ={ { "type", "key" },{ "id", 122 },{ "value", 0 } };
      joystics["-1"]["b"] ={ { "type", "key" },{ "id", 120 },{ "value", 0 } };
      joystics["-1"]["c"] ={ { "type", "key" },{ "id", 199 },{ "value", 0 } };
      joystics["-1"]["x"] ={ { "type", "key" },{ "id", 97 },{ "value", 0 } };
      joystics["-1"]["y"] ={ { "type", "key" },{ "id", 115 },{ "value", 0 } };
      joystics["-1"]["z"] ={ { "type", "key" },{ "id", 133 },{ "value", 0 } };
      joystics["-1"]["l"] ={ { "type", "key" },{ "id", 101 },{ "value", 0 } };
      joystics["-1"]["r"] ={ { "type", "key" },{ "id", 114 },{ "value", 0 } };
      joystics["-1"]["start"] ={ { "type", "key" },{ "id", 13 },{ "value", 0 } };
      joystics["-1"]["select"] ={ { "type", "key" },{ "id", 93 },{ "value", 0 } };
      joystics["-1"]["up"] ={ { "type", "key" },{ "id", 1073741906 },{ "value", 0 } };
      joystics["-1"]["down"] ={ { "type", "key" },{ "id", 1073741905 },{ "value", 0 } };
      joystics["-1"]["left"] ={ { "type", "key" },{ "id", 1073741904 },{ "value", 0 } };
      joystics["-1"]["right"] ={ { "type", "key" },{ "id", 1073741903 },{ "value", 0 } };
    }

  }else{

    //std::vector<json> joystics;
    int i = 0;
    for( const auto & [id, config] : mInputConfigs ){
      getPlayerJsonFromInputConfig(i, config.get(), joystics );
      i++;
    }
    mKeyboardInputConfig = std::make_unique<InputConfig>(DEVICE_KEYBOARD, "Keyboard", KEYBOARD_GUID_STRING);
    if( loadInputConfig(mKeyboardInputConfig.get()) ){
      getPlayerJsonFromInputConfig(i, mKeyboardInputConfig.get(), joystics );
    }
  }

  std::ofstream out(fname);
  out << joystics.dump(2);
  out.close();

  return 0;
}

void InputManager::init( const std::string & fname )
{
  void * padbits;
  Input result;  

  if(initialized())
    deinit();

  SDL_InitSubSystem(SDL_INIT_JOYSTICK);
  SDL_SetJoystickEventsEnabled(true);

  // first, open all currently present joysticks
  int numJoysticks = 0;
  SDL_JoystickID * ids = SDL_GetJoysticks(&numJoysticks);
  for(int i = 0; ids != nullptr && i < numJoysticks; i++)
  {
    addJoystick(ids[i]);
  }
  SDL_free(ids);

  json j;
  config_fname_ = fname;
  if(!fs::exists(fname)){
    if( convertFromEmustationFile(fname) != 0 ){
      return;
    }
  }
   
  std::ifstream fin( fname );
  fin >> j;
  fin.close();

  // The command line picks each player's pad type. Store it in the key map,
  // which is where the menu reads and changes it. Auto is digital until the
  // disc has been read, see applyAutoPads().
  bool changed = false;
  for( int i = 0; i < 2; i++ ){
    const string player = "player" + std::to_string(i+1);
    if( j.find(player) == j.end() || !j[player].is_object() ) continue;
    const int mode = start_pad_[i] == PadType::ANALOG ? 1 : 0;
    if( j[player].contains("padmode") && j[player]["padmode"] == mode ) continue;
    j[player]["padmode"] = mode;
    changed = true;
  }
  if( changed ){
    std::ofstream out( fname );
    out << j.dump(2);
  }

  mapKeys(j);
  mapMenuInputsFromKeymap(j);

  menu_inputs_.clear();
  for( const auto & [id, config] : mInputConfigs ){
    MenuInput tmp;
    Input result;
    config->getInputByName("select", &result);
    if( result.id == -1 ){
      config->getInputByName("hotkeyenable", &result);
    }
    tmp.select_device_ = config->getDeviceId();    
    tmp.select_button_ = result.id;
    menu_inputs_.push_back(tmp);
  }

  // The menu button can also come from the key map itself: each player's
  // "select" button. Front ends such as batocera write only this file, not
  // an EmulationStation input config.
  for( const char * player : { "player1", "player2" } ){
    if( j.find(player) == j.end() ) continue;
    const json & p = j[player];
    if( !p.contains("DeviceID") || !p.contains("deviceName") || !p.contains("deviceGUID") ) continue;
    const int pad = p["DeviceID"].get<int>();
    if( mJoysticks.find(pad) == mJoysticks.end() ) continue;
    string key;
    InputManager::genJoyString( key, pad, p["deviceName"].get<string>(), p["deviceGUID"].get<string>() );
    if( j.find(key) == j.end() ) continue;
    const json & dev = j[key];
    if( !dev.contains("select") ) continue;
    const json & sel = dev["select"];
    if( !sel.contains("type") || sel["type"] != "button" || !sel.contains("id") ) continue;
    MenuInput tmp;
    tmp.select_device_ = pad;
    tmp.select_button_ = sel["id"].get<int>();
    menu_inputs_.push_back(tmp);
  }
}

// Without an EmulationStation input config (batocera writes only
// keymapv2.json) a pad's InputConfig stays empty and the menu ignores it.
// Fill it from each player's Saturn key map instead: the d-pad and left stick
// move, Saturn B is the menu's "a" and Saturn A its "b" (parseEventMenu then
// swaps what the two do), matching
// batocera's mapping of its own a/b buttons to Saturn B/A.
void InputManager::mapMenuInputsFromKeymap( const json & j )
{
  static const struct { const char * saturn; const char * menu; } names[] = {
    { "up", "up" }, { "down", "down" }, { "left", "left" }, { "right", "right" },
    { "b", "a" }, { "a", "b" }, { "start", "start" }, { "select", "select" },
  };

  for( const char * player : { "player1", "player2" } ){
    if( j.find(player) == j.end() ) continue;
    const json & p = j[player];
    if( !p.contains("DeviceID") || !p.contains("deviceName") || !p.contains("deviceGUID") ) continue;
    const int pad = p["DeviceID"].get<int>();
    if( mJoysticks.find(pad) == mJoysticks.end() ) continue;
    auto cfg_it = mInputConfigs.find(pad);
    if( cfg_it == mInputConfigs.end() || cfg_it->second == nullptr ) continue;
    InputConfig * cfg = cfg_it->second.get();
    Input existing;
    if( cfg->getInputByName("up", &existing) ) continue; // loaded from input.cfg

    string key;
    InputManager::genJoyString( key, pad, p["deviceName"].get<string>(), p["deviceGUID"].get<string>() );
    if( j.find(key) == j.end() ) continue;
    const json & dev = j[key];

    auto toInput = [&]( const json & e, int value, Input & out ) -> bool {
      if( !e.contains("type") || !e.contains("id") ) return false;
      std::string type = e["type"].get<std::string>();
      InputType t;
      if( type == "button" ) t = TYPE_BUTTON;
      else if( type == "hat" ) t = TYPE_HAT;
      else if( type == "axis" ) t = TYPE_AXIS;
      else return false;
      out = Input( pad, t, e["id"].get<int>(), value, true );
      return true;
    };

    for( const auto & n : names ){
      if( !dev.contains(n.saturn) ) continue;
      const json & e = dev[n.saturn];
      Input in;
      int value = e.contains("value") ? e["value"].get<int>() : 1;
      if( toInput( e, value, in ) ) cfg->mapInput( n.menu, in );
    }

    // Left stick up/down; the menu matches any name containing up/down
    if( dev.contains("analogy") ){
      Input in;
      if( toInput( dev["analogy"], -1, in ) ) cfg->mapInput( "leftanalogup", in );
      if( toInput( dev["analogy"], 1, in ) ) cfg->mapInput( "leftanalogdown", in );
    }
  }
}

void InputManager::addJoystick(SDL_JoystickID id)
{
  // SDL also reports the pads present at start-up as added: keep the
  // InputConfig already set up for them instead of replacing it with an
  // empty one
  if( id == 0 || padNumber(id) >= 0 ) return;

  // open joystick & add to our list so we can close it again later
  SDL_Joystick* joy = SDL_OpenJoystick(id);
  if( joy == nullptr ){
    PADLOG("Can't open joystick: %s\n", SDL_GetError());
    return;
  }

  // Take the lowest free number, so a pad plugged back in gets its old one
  int pad = padNumber(0);
  if( pad < 0 ){
    pad = (int)pad_ids.size();
    pad_ids.push_back(0);
  }
  pad_ids[pad] = id;
  mJoysticks[pad] = joy;

  PADLOG("New pad %d, joystick ID %u\n", pad, (unsigned)id);

  // create the InputConfig
  mInputConfigs[pad] = std::make_unique<InputConfig>(pad, getJoyName(joy), getJoyGuid(joy));
  loadInputConfig(mInputConfigs[pad].get());

  // previous axis and hat values, all starting at 0 (SDL returns -1 on error)
  mPrevAxisValues[pad].assign( std::max(0, SDL_GetNumJoystickAxes(joy)), 0 );
  mHatValues[pad].assign( std::max(0, SDL_GetNumJoystickHats(joy)), 0 );
}

void InputManager::removeJoystick(SDL_JoystickID id)
{
  const int pad = id != 0 ? padNumber(id) : -1;
  if( pad < 0 ) return;

  mPrevAxisValues.erase(pad);
  mHatValues.erase(pad);
  mInputConfigs.erase(pad);

  // close the joystick
  auto joyIt = mJoysticks.find(pad);
  if(joyIt != mJoysticks.end())
  {
    SDL_CloseJoystick(joyIt->second);
    mJoysticks.erase(joyIt);
  }
  pad_ids[pad] = 0;
}

void InputManager::deinit()
{
  if(!initialized())
    return;

  for(auto iter = mJoysticks.begin(); iter != mJoysticks.end(); iter++)
  {
    SDL_CloseJoystick(iter->second);
  }
  mJoysticks.clear();
  pad_ids.clear();

  mInputConfigs.clear();
  mPrevAxisValues.clear();
  mHatValues.clear();
  mKeyboardInputConfig.reset();

  SDL_SetJoystickEventsEnabled(false);
  SDL_QuitSubSystem(SDL_INIT_JOYSTICK);
}




int InputManager::getNumJoysticks() { return mJoysticks.size(); }
int InputManager::getButtonCountByDevice(int id)
{
  if(id == DEVICE_KEYBOARD)
    return 120; //it's a lot, okay.
  else
    return SDL_GetNumJoystickButtons(mJoysticks[id]);
}

InputConfig* InputManager::getInputConfigByDevice(int device)
{
  if(device == DEVICE_KEYBOARD)
    return mKeyboardInputConfig.get();

  auto it = mInputConfigs.find(device);
  return it != mInputConfigs.end() ? it->second.get() : nullptr;
}

int InputManager::handleJoyEventsMenu(void) {

  int i;
  int j;
  //SDL_Joystick* joy;
  Sint16 cur;
  Uint8 buttonState;
  Uint8 newHatState;
  Uint8 oldHatState;
  int hatValue;

  
  for( auto it = mJoysticks.begin(); it != mJoysticks.end() ; ++it ) {
    
    SDL_Joystick* joy = it->second;
    const int joyId = it->first;
    string joy_name_and_guid;
    InputManager::genJoyString( joy_name_and_guid, joyId, joy );

    auto pre_info = joymap_.find(joy_name_and_guid);
    if( pre_info == joymap_.end() ){
      joymap_[joy_name_and_guid].assign( std::max(0, SDL_GetNumJoystickAxes(joy)), 0x7FFFFFFF );
    }
     
    for ( i = 0; i < SDL_GetNumJoystickAxes( joy ); i++ )
    {
      cur = SDL_GetJoystickAxis( joy, i );

      if( cur < -SDL_MEDIUM_AXIS_VALUE ){
        cur = -1;
      }else if( cur > SDL_MEDIUM_AXIS_VALUE ){
        cur = 1;
      }else{
        cur = 0;
      }

      if( joymap_[joy_name_and_guid][i] == 0x7FFFFFFF ){
        joymap_[joy_name_and_guid][i] = cur;
        continue;
      }
      if( cur != joymap_[joy_name_and_guid][i] ) {
	      joymap_[joy_name_and_guid][i] = cur; 
        menu_layer_->onRawInputEvent(*this, joy_name_and_guid.c_str(), "axis", i, cur);
      }
    }
    for ( i = 0; i < SDL_GetNumJoystickHats( joy ); i++ )
    {
      newHatState = SDL_GetJoystickHat( joy, i );
      oldHatState = mHatValues[ joyId ][ i ];

      for ( j = 0 ; j < SDL_HAT_VALUES_NUM; j++ )
      {
        hatValue = SDL_HAT_VALUES[ j ];
        if ( oldHatState & hatValue && ~newHatState & hatValue )
        {
        }
      }
      for ( j = 0 ; j < SDL_HAT_VALUES_NUM; j++ )
      {
        hatValue = SDL_HAT_VALUES[ j ];
        if ( ~oldHatState & hatValue && newHatState & hatValue )
        {
          if( menu_layer_->onRawInputEvent(*this, joy_name_and_guid.c_str(), "hat", i, hatValue) != -1 ){
            return 0;
          }
        }
      }
      mHatValues[ joyId ][ i ] = newHatState;
    }
  }
  return 0;
}



int InputManager::handleJoyEvents(void) {
  int i;
  int j;
  //SDL_Joystick* joy;
  Sint16 cur;
  Uint8 buttonState;
  Uint8 newHatState;
  Uint8 oldHatState;
  int hatValue;
  
  // update joysticks states
  SDL_UpdateJoysticks();

  if(this->menu_layer_) {
    return handleJoyEventsMenu();
  }

  // check each joysticks
  for( auto it = mJoysticks.begin(); it != mJoysticks.end() ; ++it ) {
    
    SDL_Joystick* joy = it->second;
    const int joyId = it->first;

    // check axis
    for ( i = 0; i < SDL_GetNumJoystickAxes( joy ); i++ )
    {
      cur = SDL_GetJoystickAxis( joy, i );
     
      PerAxisValue((joyId << 18) | SDL_MEDIUM_AXIS_VALUE | i, (u8)(((int)cur+32768) >> 8));

      if ( cur < -SDL_MEDIUM_AXIS_VALUE )
      {
        PerKeyUp( (joyId << 18) | SDL_MAX_AXIS_VALUE | i );
        PerKeyDown( (joyId << 18) | SDL_MIN_AXIS_VALUE | i );
        //printf("PerAxisValue %d, %d\n",i,((u8)(((int)cur+32768) >> 8)));
      }
      else if ( cur > SDL_MEDIUM_AXIS_VALUE )
      {
        PerKeyUp( (joyId << 18) | SDL_MIN_AXIS_VALUE | i );
        PerKeyDown( (joyId << 18) | SDL_MAX_AXIS_VALUE | i );
        //printf("PerAxisValue %d, %d\n",i,((u8)(((int)cur+32768) >> 8)));
      }
      else
      {
        PerKeyUp( (joyId << 18) | SDL_MIN_AXIS_VALUE | i );
        PerKeyUp( (joyId << 18) | SDL_MAX_AXIS_VALUE | i );
      }

    }
    
    // check buttons
    for ( i = 0; i < SDL_GetNumJoystickButtons( joy ); i++ )
    {
      buttonState = SDL_GetJoystickButton( joy, i );
      
      if ( buttonState == SDL_BUTTON_PRESSED )
      {
        PerKeyDown( (joyId << 18) | (i) );
        //printf("SDL_BUTTON_PRESSED %d",(i));
      }
      else if ( buttonState == SDL_BUTTON_RELEASED )
      {
        PerKeyUp( (joyId << 18) | (i) );
        //printf("SDL_BUTTON_RELEASED %d\n",(i +1));
      }
    }

    // check hats
    for ( i = 0; i < SDL_GetNumJoystickHats( joy ); i++ )
    {
      newHatState = SDL_GetJoystickHat( joy, i );
      oldHatState = mHatValues[ joyId ][ i ];

      for ( j = 0 ; j < SDL_HAT_VALUES_NUM; j++ )
      {
        hatValue = SDL_HAT_VALUES[ j ];
        if ( oldHatState & hatValue && ~newHatState & hatValue )
        {
          PerKeyUp( (joyId << 18) | SDL_HAT_VALUE | (hatValue << 4) | i );
        }
      }
      for ( j = 0 ; j < SDL_HAT_VALUES_NUM; j++ )
      {
        hatValue = SDL_HAT_VALUES[ j ];
        if ( ~oldHatState & hatValue && newHatState & hatValue )
        {
          //printf("HAT %d \n", hatValue);
          PerKeyDown( (joyId << 18) | SDL_HAT_VALUE | (hatValue << 4) | i);
        }
      }

      mHatValues[ joyId ][ i ] = newHatState;
    }
  }

  updateStickDpads( mJoysticks );

  // return success
  return 0;
}

static const int DEADZONE = 23000;

void InputManager::setMenuLayer( MenuScreen * menu_layer ){
  menu_layer_ = menu_layer;
  if( menu_layer_ != nullptr ){
    menu_layer_->setCurrentInputDevices( mJoysticks );
  }
}

bool InputManager::parseEventMenu(const SDL_Event& ev ){
  std::vector<std::string> evstr;
  switch(ev.type)
  {
  case SDL_EVENT_JOYSTICK_AXIS_MOTION:{
    const int pad = padNumber(ev.jaxis.which);
    if( pad < 0 ) return false; // pad already removed
    InputConfig* cfg = getInputConfigByDevice(pad);
    if( cfg == nullptr ) return false;
    //if it switched boundaries
    bool causedEvent = false;
    if((abs(ev.jaxis.value) > DEADZONE) != (abs(mPrevAxisValues[pad][ev.jaxis.axis]) > DEADZONE)) {
      int normValue;
      if(abs(ev.jaxis.value) <= DEADZONE)
        normValue = 0;
      else
        if(ev.jaxis.value > 0)
          normValue = 1;
        else
          normValue = -1;
      //window->input(getInputConfigByDevice(pad), Input(pad, TYPE_AXIS, ev.jaxis.axis, normValue, false));
      evstr = cfg->getMappedTo(Input(pad, TYPE_AXIS, ev.jaxis.axis, normValue, false));
      if( evstr.size() > 0 ){
        menu_layer_->keyboardEvent(evstr[0],0,normValue,0);
      }
      causedEvent = true;
    }
    mPrevAxisValues[pad][ev.jaxis.axis] = ev.jaxis.value;
    return causedEvent;    
  }
  case SDL_EVENT_JOYSTICK_BUTTON_DOWN:
  case SDL_EVENT_JOYSTICK_BUTTON_UP:{
      const int pad = padNumber(ev.jbutton.which);
      if( pad < 0 ) return false; // pad already removed
      InputConfig* cfg = getInputConfigByDevice(pad);
      if( cfg == nullptr ) return false;
      evstr = cfg->getMappedTo(Input(pad, TYPE_BUTTON, ev.jbutton.button, ev.jbutton.down, false));
      if( evstr.size() ) {
        // In the menu, pad B selects and pad A goes back.
        if( evstr[0] == "a" ) evstr[0] = "b";
        else if( evstr[0] == "b" ) evstr[0] = "a";
        menu_layer_->keyboardEvent(evstr[0],0,ev.jbutton.down,0);
      }
      {
        string joy_name_and_guid;
        InputManager::genJoyString( joy_name_and_guid, pad, mJoysticks[pad] );

        if( SDL_EVENT_JOYSTICK_BUTTON_DOWN == ev.type ){
          if( menu_layer_->onRawInputEvent(*this,joy_name_and_guid.c_str(),"button",ev.jbutton.button,1) != -1 ){
            return true;
          }
        }
      }
    if( SDL_EVENT_JOYSTICK_BUTTON_UP == ev.type && 
       ( evstr.size() > 0 && (evstr[0]=="b" || evstr[0]=="select") )  ){
      if( menu_layer_->onBackButtonPressed() == 0 ){
        SDL_Event event = {};
        event.type = showmenu_;
        event.user.code = 0;
        event.user.data1 = 0;
        event.user.data2 = 0;
        SDL_PushEvent(&event);
      }
    }
      return true;
  }
  break;
  case SDL_EVENT_JOYSTICK_HAT_MOTION:{
      const int pad = padNumber(ev.jhat.which);
      if( pad < 0 ) return false; // pad already removed
      InputConfig* cfg = getInputConfigByDevice(pad);
      if( cfg == nullptr ) return false;
      evstr = cfg->getMappedTo( Input(pad, TYPE_HAT, ev.jhat.hat, ev.jhat.value, false));
      if( evstr.size() != 0 ){
        menu_layer_->keyboardEvent(evstr[0],0, (ev.jhat.value != 0) ,0);
      }
      return true;
  }
  break;
  case SDL_EVENT_KEY_DOWN:
    if(ev.key.repeat)
      return false;  
    
    if(ev.key.key == SDLK_ESCAPE){
      //if( menu_layer_->onBackButtonPressed() == 0 ){
        SDL_Event event = {};
        event.type = showmenu_;
        event.user.code = 0;
        event.user.data1 = 0;
        event.user.data2 = 0;
        SDL_PushEvent(&event);
      //}
    }

    menu_layer_->onRawInputEvent(*this,"-1_Keyboard_-1", "key",ev.key.key,1);

    if( mKeyboardInputConfig )  {
      evstr = mKeyboardInputConfig->getMappedTo(Input(DEVICE_KEYBOARD, TYPE_KEY, ev.key.key, 1, false));
      if( evstr.size() != 0 ){
        menu_layer_->keyboardEvent(evstr[0],0,1,0);
      }
      return true;
    }else{
      return false;
    }
    break;
  case SDL_EVENT_KEY_UP:
    if( mKeyboardInputConfig )  {
      evstr = mKeyboardInputConfig->getMappedTo(Input(DEVICE_KEYBOARD, TYPE_KEY, ev.key.key, 0, false));
      if( evstr.size() != 0 ){
        menu_layer_->keyboardEvent(evstr[0],0,0,0);
      }
      return true;
    }else{
      return false;
    }
    break;
  }
  return false;
}

bool InputManager::parseEvent(const SDL_Event& ev)
{
  if( this->menu_layer_) {
    return parseEventMenu(ev);
  }
  bool causedEvent = false;
  switch(ev.type)
  {
  case SDL_EVENT_JOYSTICK_BUTTON_UP:{
    const int pad = padNumber(ev.jbutton.which);
    for( int i=0; pad >= 0 && i<menu_inputs_.size(); i++  ){
         if( ev.jbutton.button == menu_inputs_[i].select_button_ && 
             pad == menu_inputs_[i].select_device_ ){
        SDL_Event event = {};
        event.type = showmenu_;
        event.user.code = 0;
        event.user.data1 = 0;
        event.user.data2 = 0;
        SDL_PushEvent(&event);
        return true;
      }   
    }
    return true;
  }    
  case SDL_EVENT_KEY_DOWN:
    if(ev.key.repeat)
      return false;
    if(ev.key.key == SDLK_ESCAPE)
    {
      SDL_Event event = {};
      event.type = showmenu_;
      event.user.code = 0;
      event.user.data1 = 0;
      event.user.data2 = 0;
      SDL_PushEvent(&event);
      return false;
    }
    PerKeyDown( ev.key.key | KEYBOARD_MASK );
    //printf("PerKeyDown %d\n", ev.key.key);
    return true;
  case SDL_EVENT_KEY_UP:
     PerKeyUp( ev.key.key | KEYBOARD_MASK );
    return true;
  case SDL_EVENT_JOYSTICK_ADDED:
    addJoystick(ev.jdevice.which);
    updateConfig(); // maps the new pad, menu controls included
    return true;
  case SDL_EVENT_JOYSTICK_REMOVED:
    removeJoystick(ev.jdevice.which);
    updateConfig(); // falls back to the keyboard when no pad is left
    return false;
  }
  return false;
}

bool InputManager::loadInputConfig(InputConfig* config)
{
  std::string path = getConfigPath();
  if(!fs::exists(path)){
    PADLOG("loadInputConfig %s is not found!\n", path.c_str() );
    return false;
  }
    
  pugi::xml_document doc;
  pugi::xml_parse_result res = doc.load_file(path.c_str());

  if(!res)
  {
//    LOG(LogError) << "Error parsing input config: " << res.description();
    return false;
  }

  pugi::xml_node root = doc.child("inputList");
  if(!root)
    return false;

  pugi::xml_node configNode = root.find_child_by_attribute("inputConfig", "deviceGUID", config->getDeviceGUIDString().c_str());
  if(!configNode)
    configNode = root.find_child_by_attribute("inputConfig", "deviceName", config->getDeviceName().c_str());
  if(!configNode)
    return false;

  config->loadFromXML(configNode);
  return true;
}

//used in an "emergency" where no keyboard config could be loaded from the inputmanager config file
//allows the user to select to reconfigure in menus if this happens without having to delete es_input.cfg manually
void InputManager::loadDefaultKBConfig()
{
  InputConfig* cfg = getInputConfigByDevice(DEVICE_KEYBOARD);

  cfg->clear();
  cfg->mapInput("up", Input(DEVICE_KEYBOARD, TYPE_KEY, SDLK_UP, 1, true));
  cfg->mapInput("down", Input(DEVICE_KEYBOARD, TYPE_KEY, SDLK_DOWN, 1, true));
  cfg->mapInput("left", Input(DEVICE_KEYBOARD, TYPE_KEY, SDLK_LEFT, 1, true));
  cfg->mapInput("right", Input(DEVICE_KEYBOARD, TYPE_KEY, SDLK_RIGHT, 1, true));

  cfg->mapInput("a", Input(DEVICE_KEYBOARD, TYPE_KEY, SDLK_RETURN, 1, true));
  cfg->mapInput("b", Input(DEVICE_KEYBOARD, TYPE_KEY, SDLK_ESCAPE, 1, true));
  cfg->mapInput("start", Input(DEVICE_KEYBOARD, TYPE_KEY, SDLK_F1, 1, true));
  cfg->mapInput("select", Input(DEVICE_KEYBOARD, TYPE_KEY, SDLK_F2, 1, true));

  cfg->mapInput("pageup", Input(DEVICE_KEYBOARD, TYPE_KEY, SDLK_RIGHTBRACKET, 1, true));
  cfg->mapInput("pagedown", Input(DEVICE_KEYBOARD, TYPE_KEY, SDLK_LEFTBRACKET, 1, true));
}

void InputManager::writeDeviceConfig(InputConfig* config)
{
  assert(initialized());

  std::string path = getConfigPath();

  pugi::xml_document doc;

  if(fs::exists(path))
  {
    // merge files
    pugi::xml_parse_result result = doc.load_file(path.c_str());
    if(!result)
    {
//      LOG(LogError) << "Error parsing input config: " << result.description();
    }else{
      // successfully loaded, delete the old entry if it exists
      pugi::xml_node root = doc.child("inputList");
      if(root)
      {
        pugi::xml_node oldEntry = root.find_child_by_attribute("inputConfig", "deviceGUID", config->getDeviceGUIDString().c_str());
        if(oldEntry)
          root.remove_child(oldEntry);
        oldEntry = root.find_child_by_attribute("inputConfig", "deviceName", config->getDeviceName().c_str());
        if(oldEntry)
          root.remove_child(oldEntry);
      }
    }
  }

  pugi::xml_node root = doc.child("inputList");
  if(!root)
    root = doc.append_child("inputList");

  config->writeToXML(root);
  doc.save_file(path.c_str());
}

std::string InputManager::getConfigPath()
{
#if defined(YAB_INPUT_CONFIG_PATH)
  return YAB_INPUT_CONFIG_PATH;
#else
  std::string path = getenv("HOME");
  path += "/.emulationstation/es_temporaryinput.cfg";
  return path;
#endif
}

bool InputManager::initialized() const
{
  return mKeyboardInputConfig != nullptr;
}

int InputManager::getNumConfiguredDevices()
{
  int num = 0;
  for(auto it = mInputConfigs.begin(); it != mInputConfigs.end(); it++)
  {
    if(it->second->isConfigured())
      num++;
  }

  if(mKeyboardInputConfig->isConfigured())
    num++;

  return num;
}

std::string InputManager::getDeviceGUIDString(int deviceId)
{
  if(deviceId == DEVICE_KEYBOARD)
    return KEYBOARD_GUID_STRING;

  auto it = mJoysticks.find(deviceId);
  if(it == mJoysticks.end())
  {
//    LOG(LogError) << "getDeviceGUIDString - deviceId " << deviceId << " not found!";
    return "something went horribly wrong";
  }

  return getJoyGuid(it->second);
}
