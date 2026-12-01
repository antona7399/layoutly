#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace layoutly {

struct SpellingIssue {
    size_t start;
    std::string word;
    std::vector<std::string> suggestions;
};

std::vector<std::string> supportedDictionaryLocales();
std::string dictionaryLocaleForLayout(std::string_view layout);
std::string dictionaryPackageForLocale(std::string_view locale);
bool isDictionaryInstalled(std::string_view locale);
std::vector<SpellingIssue> checkSpelling(std::string_view text,
                                        const std::string &firstLocale,
                                        const std::string &secondLocale,
                                        std::string &error);
std::string applySpellingSuggestions(std::string_view text,
                                     const std::string &firstLocale,
                                     const std::string &secondLocale,
                                     std::string &error);
std::string spellingSuggestion(std::string_view word,
                               const std::string &firstLocale,
                               const std::string &secondLocale);

}
