#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace layoutly {

struct KeyboardLayout {
    std::string name;
    std::string variant;
    std::string id() const;
    std::string label() const;
};

std::vector<KeyboardLayout> detectKeyboardLayouts();
std::string mapWordBetweenLayouts(std::string_view word, std::string_view from,
                                  std::string_view to);

}
