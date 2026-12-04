module;

#include "glaze/glaze.hpp"
#include "SDL3/SDL.h"

export module fab.ConfigHotkey;

import fab.Config;
import fab.FUtil;
import fab.KeyedItem;
import sdl.SDLHelpers;
import sdl.SDLRunner;
import std;

namespace fab {
	export constexpr strv BASE_HOTKEY_FILE = "hotkeys.json";

	export class Hotkey : public KeyedItem<Hotkey> {
	public:
		Hotkey(strv id, ::SDL_Scancode key, SDL_GamepadButton gamepad) : KeyedItem(id), key(key), keyDefault(key), pad(gamepad), padDefault(gamepad) {}
		~Hotkey() override = default;

		inline bool isKeyJustPressed() const { return key > 0 && sdl::runner::keyboardJustPressed(key); }
		inline int getKey() const { return key; }
		inline int getPad() const { return pad; }
		inline void setKey(::SDL_Scancode key) { this->key = key; }
		inline void setPad(SDL_GamepadButton pad) { this->pad = pad; }

		void reset();
		void set(int key, int pad);

		static str configPath();
		static void commit();
		static void reload();
	private:
		int key;
		int keyDefault;
		int pad;
		int padDefault;
	};

	// Reset keys and pad to defaults
	void Hotkey::reset() {
		key = keyDefault;
		pad = padDefault;
	}

	// Set key and pad
	void Hotkey::set(int key, int pad) {
		this->key = key;
		this->pad = pad;
	}

	// Get the configuration file path for this config
	str Hotkey::configPath() {
		auto prefPath = SDL_GetPrefPath(futil::FBC.data(), BASE_HOTKEY_FILE.data());
		str fullPath = str(prefPath);
		SDL_free(prefPath);
		return fullPath;
	}

	// Save the contents of the hotkeys to an external file
	void Hotkey::commit() {
		map<strv, Hotkey*>& regist = registered();
		map<strv, pair<int, int>> output = futil::transformMap(regist, [](const Hotkey* row) { return pair<int, int>(row->key, row->pad); });
		str configPath = Hotkey::configPath();
		auto error = glz::write_file_json(output, configPath, str{});
		if (error) {
			sdl::logError("Failed to save hotkeys at path %s", configPath.data());
		}
	}

	// Refresh the value map contents from the external file if it exists
	void Hotkey::reload() {
		str configPath = Hotkey::configPath();
		if (std::filesystem::exists(configPath)) {
			strumap<pair<int, int>> input = strumap<pair<int, int>>();
			auto error = glz::read_file_json(input, configPath, str{});
			if (error) {
				sdl::logError("Failed to read hotkeys at path %s: %s", configPath.data(), error.custom_error_message);
			}

			// If a hotkey is in the map, set it to whatever values were read from the map. Otherwise, reset them to their defaults
			for (auto& hk : registered()) {
				auto entry = input.find(hk.first);
				if (entry != input.end()) {
					pair<int, int> found = entry->second;
					hk.second->set(found.first, found.second);
				}
				else {
					hk.second->reset();
				}
			}
		}
	}
}
