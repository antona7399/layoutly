#pragma once

#include <string>
#include <vector>

namespace layoutly {

struct Settings {
    bool enabled = true;
    int direction = 0;
    bool undoEnabled = true;
    bool autostartEnabled = false;
    bool spellAutocorrectEnabled = false;
    std::string spellHighlightColor = "#d55e00";
    int spellHighlightStyle = 0;
    int hotkeyAction = 0;
    std::string hotkey = "Ctrl+Shift+Space";
    std::string firstLayout;
    std::string secondLayout;
    std::string firstDictionary;
    std::string secondDictionary;
    std::vector<std::string> words;
    std::vector<std::string> exceptions;
};

Settings readSettings();
bool writeSettings(const Settings &settings);

}
