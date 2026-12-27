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

#ifndef _INPUTMANAGER_H_
#define _INPUTMANAGER_H_

#include <SDL3/SDL.h>
#include <vector>
#include <map>
#include <memory>
#include <string>
#include <nlohmann/json_fwd.hpp>

class InputConfig;
class YWindow;

class MenuScreen;

using std::string;

struct MenuInput {
	uint32_t select_button_ = -1;
	int select_device_ = -1; // pad number
};

using pre_input_map = std::map<std::string, std::vector<int>>;

//you should only ever instantiate one of these, by the way
class InputManager
{
private:
	InputManager();

	static InputManager* mInstance;

	static const int DEADZONE = 23000;

	void loadDefaultKBConfig();

	// Pads are keyed by a number of our own, from 0, because that is what the
	// key map file stores. SDL's joystick IDs start at 1 and are never reused,
	// so a pad that is plugged back in would no longer match its key map.
	std::map<int, SDL_Joystick*> mJoysticks;
	std::map<int, std::unique_ptr<InputConfig>> mInputConfigs;
	std::unique_ptr<InputConfig> mKeyboardInputConfig;

	std::map<int, std::vector<int>> mPrevAxisValues;
	std::map<int, std::vector<uint8_t>> mHatValues;

	bool initialized() const;

	void addJoystick(SDL_JoystickID id);
	void removeJoystick(SDL_JoystickID id);
	bool loadInputConfig(InputConfig* config); // returns true if successfully loaded, false if not (or didn't exist)
	MenuScreen * menu_layer_ = nullptr;

  int convertFromEmustationFile( const std::string & fname );
  pre_input_map joymap_;

public:
	virtual ~InputManager();

	static InputManager* getInstance();

	void writeDeviceConfig(InputConfig* config);
	static std::string getConfigPath();

	void init( const std::string & fname );
	// Menu controls from keymapv2.json for pads with no input.cfg entry
	void mapMenuInputsFromKeymap( const nlohmann::json & j );
	void deinit();

	int getNumJoysticks();
	int getButtonCountByDevice(int deviceId);
	int getNumConfiguredDevices();

	std::string getDeviceGUIDString(int deviceId);

	InputConfig* getInputConfigByDevice(int deviceId);

	int handleJoyEvents(void);
	bool parseEvent(const SDL_Event& ev );

	int handleJoyEventsMenu(void);
	bool parseEventMenu(const SDL_Event& ev );

	void setMenuLayer( MenuScreen * menu_layer );


	uint32_t showmenu_ = 0;
	void setToggleMenuEventCode( uint32_t type ){ showmenu_ = type; }

	void setGamePadomode( int user, int mode );
	int getCurrentPadMode( int user );
	std::string config_fname_;

	void updateConfig();

	void saveInputConfig( const std::string & player , const std::string & key , const std::string & type, int id , int value);

	std::vector<MenuInput> menu_inputs_;

	// Pad type each player starts with. ANALOG is the 3D Control Pad, AUTO picks
	// it for the games that support it
	enum class PadType { DIGITAL, ANALOG, AUTO };
	PadType start_pad_[2] = { PadType::DIGITAL, PadType::DIGITAL };
	void applyAutoPads( bool analog );

public:
	static void genJoyString( string & out, int id, const string & name, const string & guid );
	static void genJoyString( string & out, int id, SDL_Joystick * joy );
	static string getJoyName( SDL_Joystick * joy );
	static string getJoyGuid( SDL_Joystick * joy );
};

#endif
