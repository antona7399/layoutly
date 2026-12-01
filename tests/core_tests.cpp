#include "../core/corrector.h"
#include "../core/c_api.h"
#include "../core/layouts.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <unistd.h>

namespace {

void expect(const std::string &input, const std::string &expected) {
    const auto actual = layoutly::correctWord(input);
    if (actual != expected) {
        std::cerr << "Expected \"" << expected << "\" from \"" << input
                  << "\", got \"" << actual << "\"\n";
        std::exit(EXIT_FAILURE);
    }
}

}

int main() {
    setenv("XDG_CURRENT_DESKTOP", "LayoutlyTest", 1);
    setenv("XKB_DEFAULT_LAYOUT", "us,ru", 1);

    expect("ghbdtn", "привет");
    expect("GHBDTN", "ПРИВЕТ");
    expect("руддщ", "hello");
    expect("hello", "hello");
    expect("привет", "привет");
    expect("xyzq", "xyzq");
    expect("", "");
    if (layoutly::mapWordBetweenLayouts("ghbdtn", "us", "ru") != "привет" ||
        layoutly::mapWordBetweenLayouts("GHBDTN", "us", "ru") != "ПРИВЕТ" ||
        layoutly::correctWordWithSettings("ghbdtn", "us", "ru", 0, {}, {}) !=
            "привет" ||
        layoutly::correctWordWithSettings("ghbdtn", "us", "ru", 2, {}, {}) !=
            "ghbdtn" ||
        layoutly::correctWordWithSettings("ghbdtn", "us", "ru", 0, {},
                                          {"ghbdtn"}) != "ghbdtn") {
        std::cerr << "System-layout mapping or correction settings failed.\n";
        return EXIT_FAILURE;
    }

    char detectedLayouts[1024] = {};
    char firstLayout[128] = {};
    char secondLayout[128] = {};
    if (!layoutly_get_layouts(detectedLayouts, sizeof(detectedLayouts)) ||
        std::string(detectedLayouts).find("us\t") == std::string::npos ||
        std::string(detectedLayouts).find("ru\t") == std::string::npos ||
        !layoutly_get_layout_pair(firstLayout, sizeof(firstLayout), secondLayout,
                                  sizeof(secondLayout)) ||
        std::string(firstLayout) != "us" || std::string(secondLayout) != "ru") {
        std::cerr << "System keyboard layout discovery failed.\n";
        return EXIT_FAILURE;
    }

    const auto configDir = std::filesystem::temp_directory_path() /
                           ("layoutly-test-" + std::to_string(getpid()));
    std::filesystem::remove_all(configDir);
    setenv("XDG_CONFIG_HOME", configDir.c_str(), 1);
    const auto dataDir = configDir / "data";
    setenv("XDG_DATA_HOME", dataDir.c_str(), 1);
    if (!layoutly_is_enabled() || !layoutly_set_enabled(0) ||
        layoutly_is_enabled() || !layoutly_set_enabled(1) ||
        !layoutly_is_enabled()) {
        std::cerr << "Settings API failed.\n";
        std::filesystem::remove_all(configDir);
        return EXIT_FAILURE;
    }

    char dictionaries[1024] = {};
    char firstDictionary[128] = {};
    char secondDictionary[128] = {};
    char packages[256] = {};
    char hotkey[128] = {};
    char highlightColor[32] = {};
    int hotkeyAction = -1;
    int highlightStyle = -1;
    if (!layoutly_get_supported_dictionaries(dictionaries, sizeof(dictionaries)) ||
        std::string(dictionaries).find("en_US") == std::string::npos ||
        !layoutly_get_dictionary_pair(firstDictionary, sizeof(firstDictionary),
                                      secondDictionary, sizeof(secondDictionary)) ||
        std::string(firstDictionary) != "en_US" ||
        std::string(secondDictionary) != "ru_RU" ||
        !layoutly_set_dictionary_pair("en_US", "ru_RU") ||
        !layoutly_get_dictionary_packages("en_US", "ru_RU", packages,
                                          sizeof(packages)) ||
        std::string(packages).find("hunspell-ru") == std::string::npos ||
        !layoutly_set_spell_autocorrect(1) ||
        !layoutly_is_spell_autocorrect_enabled() ||
        !layoutly_set_hotkey("Ctrl+Alt+Space", 1) ||
        !layoutly_get_hotkey(hotkey, sizeof(hotkey), &hotkeyAction) ||
        std::string(hotkey) != "Ctrl+Alt+Space" || hotkeyAction != 1 ||
        !layoutly_set_spell_highlight("#12aBcF", 1) ||
        !layoutly_get_spell_highlight(highlightColor, sizeof(highlightColor),
                                      &highlightStyle) ||
        std::string(highlightColor) != "#12aBcF" || highlightStyle != 1 ||
        layoutly_set_spell_highlight("red", 0)) {
        std::cerr << "Dictionary and shortcut settings API failed.\n";
        std::filesystem::remove_all(configDir);
        return EXIT_FAILURE;
    }

    const auto dicPath = configDir / "en_US.dic";
    const auto affPath = configDir / "en_US.aff";
    {
        std::ofstream dic(dicPath);
        std::ofstream aff(affPath);
        dic << "1\nhello\n";
        aff << "SET UTF-8\n";
    }
    if (!layoutly_import_dictionary("en_US", dicPath.c_str()) ||
        !layoutly_is_dictionary_installed("en_US")) {
        std::cerr << "Hunspell dictionary import failed.\n";
        std::filesystem::remove_all(configDir);
        return EXIT_FAILURE;
    }
    const auto brokenDic = configDir / "broken.dic";
    {
        std::ofstream dic(brokenDic);
        dic << "invalid replacement\n";
    }
    const auto importedDic = dataDir / "layoutly/dictionaries/en_US.dic";
    std::ifstream originalImported(importedDic);
    std::string originalHeader;
    std::getline(originalImported, originalHeader);
    const bool rejected = !layoutly_import_dictionary("en_US", brokenDic.c_str());
    std::ifstream afterFailedImport(importedDic);
    std::string importedHeader;
    std::getline(afterFailedImport, importedHeader);
    if (!rejected || originalHeader != "1" || importedHeader != originalHeader) {
        std::cerr << "A failed dictionary import changed installed files.\n";
        std::filesystem::remove_all(configDir);
        return EXIT_FAILURE;
    }
    std::filesystem::remove_all(configDir);

    std::cout << "All correction tests passed.\n";
}
