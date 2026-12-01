#pragma once

#include <string>
#include <vector>

namespace layoutly {

std::string correctWord(const std::string &word);
std::string correctWordWithSettings(const std::string &word,
                                    const std::string &firstLayout,
                                    const std::string &secondLayout,
                                    int direction,
                                    const std::vector<std::string> &words,
                                    const std::vector<std::string> &exceptions);

}
