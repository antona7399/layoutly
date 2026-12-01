#include "settings.h"

#include "layouts.h"
#include "spellcheck.h"

#include <algorithm>
#include <cerrno>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include <utility>

namespace layoutly {
namespace {

std::filesystem::path configHome() {
    if (const char *path = std::getenv("XDG_CONFIG_HOME"); path && *path)
        return path;
    if (const char *home = std::getenv("HOME"); home && *home)
        return std::filesystem::path(home) / ".config";
    return {};
}

std::filesystem::path settingsPath() {
    const auto home = configHome();
    return home.empty() ? std::filesystem::path()
                        : home / "layoutly" / "settings.ini";
}

std::string trim(std::string value) {
    const auto first = value.find_first_not_of(" \t\r");
    if (first == std::string::npos)
        return {};
    const auto last = value.find_last_not_of(" \t\r");
    return value.substr(first, last - first + 1);
}

bool parseBool(const std::string &value, bool fallback) {
    if (value == "1" || value == "true")
        return true;
    if (value == "0" || value == "false")
        return false;
    return fallback;
}

bool validColor(const std::string &value) {
    return value.size() == 7 && value[0] == '#' &&
           std::all_of(value.begin() + 1, value.end(), [](unsigned char ch) {
               return std::isxdigit(ch) != 0;
           });
}

bool atomicWrite(const std::filesystem::path &path, const std::string &contents) {
    std::error_code error;
    std::filesystem::create_directories(path.parent_path(), error);
    if (error)
        return false;

    const auto temporary = path.string() + ".tmp";
    {
        std::ofstream file(temporary, std::ios::trunc);
        if (!file)
            return false;
        file << contents;
        file.flush();
        file.close();
        if (!file) {
            std::filesystem::remove(temporary);
            return false;
        }
    }
    std::filesystem::rename(temporary, path, error);
    if (error) {
        std::filesystem::remove(temporary);
        return false;
    }
    return true;
}

std::string joinLines(const std::vector<std::string> &words) {
    std::string result;
    for (const auto &word : words) {
        if (word.find_first_of("\r\n") != std::string::npos)
            continue;
        result += word;
        result.push_back('\n');
    }
    return result;
}

std::vector<std::string> splitLines(const char *text) {
    std::vector<std::string> result;
    if (!text)
        return result;
    std::string value(text);
    size_t start = 0;
    while (start < value.size()) {
        const auto end = value.find('\n', start);
        auto word = trim(value.substr(start, end == std::string::npos
                                                ? std::string::npos : end - start));
        if (!word.empty() &&
            std::find(result.begin(), result.end(), word) == result.end())
            result.push_back(std::move(word));
        if (end == std::string::npos)
            break;
        start = end + 1;
    }
    return result;
}

bool copyBuffer(const std::string &value, char *output, size_t outputSize) {
    if (!output || outputSize == 0 || value.size() + 1 > outputSize)
        return false;
    std::copy(value.begin(), value.end(), output);
    output[value.size()] = '\0';
    return true;
}

bool runSystemctl(bool enable) {
    const pid_t child = fork();
    if (child < 0)
        return false;
    if (child == 0) {
        if (enable) {
            execlp("systemctl", "systemctl", "--user", "enable", "--now",
                   "layoutly-activate.service", "layoutly-tray.service",
                   static_cast<char *>(nullptr));
        } else {
            execlp("systemctl", "systemctl", "--user", "disable", "--now",
                   "layoutly-activate.service", "layoutly-tray.service",
                   static_cast<char *>(nullptr));
        }
        _exit(127);
    }
    int status = 0;
    pid_t waited = 0;
    do {
        waited = waitpid(child, &status, 0);
    } while (waited < 0 && errno == EINTR);
    return waited == child && WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

}

Settings readSettings() {
    Settings settings;
    std::ifstream file(settingsPath());
    std::string line;
    while (std::getline(file, line)) {
        const auto separator = line.find('=');
        if (separator == std::string::npos)
            continue;
        const auto key = line.substr(0, separator);
        const auto value = line.substr(separator + 1);
        if (key == "enabled")
            settings.enabled = parseBool(value, settings.enabled);
        else if (key == "direction" && value.size() == 1 &&
                 value[0] >= '0' && value[0] <= '2')
            settings.direction = value[0] - '0';
        else if (key == "undo")
            settings.undoEnabled = parseBool(value, settings.undoEnabled);
        else if (key == "autostart")
            settings.autostartEnabled = parseBool(value, settings.autostartEnabled);
        else if (key == "spell-autocorrect")
            settings.spellAutocorrectEnabled =
                parseBool(value, settings.spellAutocorrectEnabled);
        else if (key == "spell-highlight-color" && validColor(value))
            settings.spellHighlightColor = value;
        else if (key == "spell-highlight-style" && value.size() == 1 &&
                 value[0] >= '0' && value[0] <= '1')
            settings.spellHighlightStyle = value[0] - '0';
        else if (key == "hotkey" &&
                 (value == "Ctrl+Shift+Space" || value == "Ctrl+Alt+Space" ||
                  value == "Alt+Shift+Space"))
            settings.hotkey = value;
        else if (key == "hotkey-action" && value.size() == 1 &&
                 value[0] >= '0' && value[0] <= '1')
            settings.hotkeyAction = value[0] - '0';
        else if (key == "first-layout")
            settings.firstLayout = value;
        else if (key == "second-layout")
            settings.secondLayout = value;
        else if (key == "first-dictionary")
            settings.firstDictionary = value;
        else if (key == "second-dictionary")
            settings.secondDictionary = value;
        else if (key == "word" && !value.empty())
            settings.words.push_back(value);
        else if (key == "exception" && !value.empty())
            settings.exceptions.push_back(value);
    }
    return settings;
}

bool writeSettings(const Settings &settings) {
    std::string contents = "enabled=" + std::to_string(settings.enabled ? 1 : 0) +
                           "\ndirection=" + std::to_string(settings.direction) +
                           "\nundo=" + std::to_string(settings.undoEnabled ? 1 : 0) +
                           "\nautostart=" +
                           std::to_string(settings.autostartEnabled ? 1 : 0) +
                           "\nspell-autocorrect=" +
                           std::to_string(settings.spellAutocorrectEnabled ? 1 : 0) +
                           "\nspell-highlight-color=" + settings.spellHighlightColor +
                           "\nspell-highlight-style=" +
                           std::to_string(settings.spellHighlightStyle) +
                           "\nhotkey=" + settings.hotkey +
                           "\nhotkey-action=" + std::to_string(settings.hotkeyAction) +
                           "\nfirst-layout=" + settings.firstLayout +
                           "\nsecond-layout=" + settings.secondLayout +
                           "\nfirst-dictionary=" + settings.firstDictionary +
                           "\nsecond-dictionary=" + settings.secondDictionary + "\n";
    for (const auto &word : settings.words) {
        if (word.find_first_of("\r\n") == std::string::npos)
            contents += "word=" + word + "\n";
    }
    for (const auto &word : settings.exceptions) {
        if (word.find_first_of("\r\n") == std::string::npos)
            contents += "exception=" + word + "\n";
    }
    return atomicWrite(settingsPath(), contents);
}

}

extern "C" int layoutly_get_layouts(char *output, size_t output_size) {
    std::string contents;
    for (const auto &layout : layoutly::detectKeyboardLayouts())
        contents += layout.id() + "\t" + layout.label() + "\n";
    return layoutly::copyBuffer(contents, output, output_size);
}

extern "C" int layoutly_get_layout_pair(char *first, size_t first_size,
                                         char *second, size_t second_size) {
    auto settings = layoutly::readSettings();
    const auto layouts = layoutly::detectKeyboardLayouts();
    if (layouts.size() < 2)
        return 0;
    if (settings.firstLayout.empty() || settings.secondLayout.empty() ||
        std::none_of(layouts.begin(), layouts.end(), [&](const auto &layout) {
            return layout.id() == settings.firstLayout;
        }) ||
        std::none_of(layouts.begin(), layouts.end(), [&](const auto &layout) {
            return layout.id() == settings.secondLayout;
        })) {
        settings.firstLayout = layouts[0].id();
        settings.secondLayout = layouts[1].id();
    }
    return layoutly::copyBuffer(settings.firstLayout, first, first_size) &&
           layoutly::copyBuffer(settings.secondLayout, second, second_size);
}

extern "C" int layoutly_set_layout_pair(const char *first, const char *second) {
    if (!first || !second || std::string(first) == second)
        return 0;
    const auto layouts = layoutly::detectKeyboardLayouts();
    const auto hasLayout = [&](const char *id) {
        return std::any_of(layouts.begin(), layouts.end(), [&](const auto &layout) {
            return layout.id() == id;
        });
    };
    if (!hasLayout(first) || !hasLayout(second))
        return 0;
    auto settings = layoutly::readSettings();
    settings.firstLayout = first;
    settings.secondLayout = second;
    return layoutly::writeSettings(settings);
}

extern "C" int layoutly_get_direction(void) {
    return layoutly::readSettings().direction;
}

extern "C" int layoutly_set_direction(int direction) {
    if (direction < 0 || direction > 2)
        return 0;
    auto settings = layoutly::readSettings();
    settings.direction = direction;
    return layoutly::writeSettings(settings);
}

extern "C" int layoutly_is_enabled(void) {
    return layoutly::readSettings().enabled;
}

extern "C" int layoutly_set_enabled(int enabled) {
    auto settings = layoutly::readSettings();
    settings.enabled = enabled != 0;
    return layoutly::writeSettings(settings);
}

extern "C" int layoutly_is_undo_enabled(void) {
    return layoutly::readSettings().undoEnabled;
}

extern "C" int layoutly_set_undo_enabled(int enabled) {
    auto settings = layoutly::readSettings();
    settings.undoEnabled = enabled != 0;
    return layoutly::writeSettings(settings);
}

extern "C" int layoutly_is_autostart_enabled(void) {
    return layoutly::readSettings().autostartEnabled;
}

extern "C" int layoutly_set_autostart(int enabled) {
    const auto home = layoutly::configHome();
    if (home.empty())
        return 0;

    auto settings = layoutly::readSettings();
    const auto previousSettings = settings;
    settings.autostartEnabled = enabled != 0;
    if (!layoutly::writeSettings(settings))
        return 0;

    const std::string desktop = std::getenv("XDG_CURRENT_DESKTOP")
                                   ? std::getenv("XDG_CURRENT_DESKTOP") : "";
    bool configured = false;
    if (desktop.find("Hyprland") != std::string::npos) {
        configured = layoutly::runSystemctl(enabled != 0);
    } else if (desktop.find("GNOME") != std::string::npos ||
               desktop.find("KDE") != std::string::npos) {
        const auto path = home / "autostart" / "layoutly-activate.desktop";
        if (enabled) {
            const std::string entry =
                "[Desktop Entry]\nType=Application\nName=Layoutly input method\n"
                "Exec=/usr/bin/layoutly-activate\nNoDisplay=true\n"
                "X-GNOME-Autostart-enabled=true\n";
            configured = layoutly::atomicWrite(path, entry);
        } else {
            std::error_code error;
            std::filesystem::remove(path, error);
            configured = !error;
        }
    }
    if (!configured) {
        layoutly::writeSettings(previousSettings);
        return 0;
    }

    return 1;
}

extern "C" int layoutly_get_word_lists(char *words, size_t words_size,
                                        char *exceptions, size_t exceptions_size) {
    const auto settings = layoutly::readSettings();
    return layoutly::copyBuffer(layoutly::joinLines(settings.words), words, words_size) &&
           layoutly::copyBuffer(layoutly::joinLines(settings.exceptions), exceptions,
                                exceptions_size);
}

extern "C" int layoutly_set_word_lists(const char *words, const char *exceptions) {
    auto settings = layoutly::readSettings();
    settings.words = layoutly::splitLines(words);
    settings.exceptions = layoutly::splitLines(exceptions);
    return layoutly::writeSettings(settings);
}

extern "C" int layoutly_get_dictionary_pair(char *first, size_t first_size,
                                             char *second, size_t second_size) {
    auto settings = layoutly::readSettings();
    char firstLayout[128] = {};
    char secondLayout[128] = {};
    if (!layoutly_get_layout_pair(firstLayout, sizeof(firstLayout), secondLayout,
                                  sizeof(secondLayout)))
        return 0;
    const auto firstLocale = settings.firstDictionary.empty()
        ? layoutly::dictionaryLocaleForLayout(firstLayout) : settings.firstDictionary;
    const auto secondLocale = settings.secondDictionary.empty()
        ? layoutly::dictionaryLocaleForLayout(secondLayout) : settings.secondDictionary;
    return layoutly::copyBuffer(firstLocale, first, first_size) &&
           layoutly::copyBuffer(secondLocale, second, second_size);
}

extern "C" int layoutly_set_dictionary_pair(const char *first, const char *second) {
    if (!first || !second)
        return 0;
    const auto supported = layoutly::supportedDictionaryLocales();
    if (std::find(supported.begin(), supported.end(), first) == supported.end() ||
        std::find(supported.begin(), supported.end(), second) == supported.end())
        return 0;
    auto settings = layoutly::readSettings();
    settings.firstDictionary = first;
    settings.secondDictionary = second;
    return layoutly::writeSettings(settings);
}

extern "C" int layoutly_is_spell_autocorrect_enabled(void) {
    return layoutly::readSettings().spellAutocorrectEnabled;
}

extern "C" int layoutly_set_spell_autocorrect(int enabled) {
    auto settings = layoutly::readSettings();
    settings.spellAutocorrectEnabled = enabled != 0;
    return layoutly::writeSettings(settings);
}

extern "C" int layoutly_get_hotkey(char *output, size_t output_size, int *action) {
    const auto settings = layoutly::readSettings();
    if (!layoutly::copyBuffer(settings.hotkey, output, output_size) || !action)
        return 0;
    *action = settings.hotkeyAction;
    return 1;
}

extern "C" int layoutly_set_hotkey(const char *shortcut, int action) {
    if (!shortcut || action < 0 || action > 1)
        return 0;
    const std::string value(shortcut);
    if (value != "Ctrl+Shift+Space" && value != "Ctrl+Alt+Space" &&
        value != "Alt+Shift+Space")
        return 0;
    auto settings = layoutly::readSettings();
    settings.hotkey = value;
    settings.hotkeyAction = action;
    return layoutly::writeSettings(settings);
}

extern "C" int layoutly_get_spell_highlight(char *color, size_t color_size,
                                            int *style) {
    const auto settings = layoutly::readSettings();
    if (!layoutly::copyBuffer(settings.spellHighlightColor, color, color_size) ||
        !style)
        return 0;
    *style = settings.spellHighlightStyle;
    return 1;
}

extern "C" int layoutly_set_spell_highlight(const char *color, int style) {
    if (!color || style < 0 || style > 1 || !layoutly::validColor(color))
        return 0;
    auto settings = layoutly::readSettings();
    settings.spellHighlightColor = color;
    settings.spellHighlightStyle = style;
    return layoutly::writeSettings(settings);
}
