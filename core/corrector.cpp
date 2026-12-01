#include "corrector.h"

#include "c_api.h"
#include "layouts.h"
#include "spellcheck.h"
#include "settings.h"

#include <algorithm>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

namespace layoutly {
namespace {

using Codepoints = std::vector<char32_t>;

Codepoints decodeUtf8(std::string_view text) {
    Codepoints result;
    for (size_t i = 0; i < text.size();) {
        const auto first = static_cast<unsigned char>(text[i]);
        char32_t value = 0;
        size_t length = 0;
        if (first < 0x80) {
            value = first;
            length = 1;
        } else if ((first & 0xE0) == 0xC0) {
            value = first & 0x1F;
            length = 2;
        } else if ((first & 0xF0) == 0xE0) {
            value = first & 0x0F;
            length = 3;
        } else if ((first & 0xF8) == 0xF0) {
            value = first & 0x07;
            length = 4;
        } else {
            return {};
        }
        if (i + length > text.size())
            return {};
        for (size_t j = 1; j < length; ++j) {
            const auto next = static_cast<unsigned char>(text[i + j]);
            if ((next & 0xC0) != 0x80)
                return {};
            value = (value << 6) | (next & 0x3F);
        }
        result.push_back(value);
        i += length;
    }
    return result;
}

std::string encodeUtf8(const Codepoints &text) {
    std::string result;
    for (const char32_t value : text) {
        if (value <= 0x7F) {
            result.push_back(static_cast<char>(value));
        } else if (value <= 0x7FF) {
            result.push_back(static_cast<char>(0xC0 | (value >> 6)));
            result.push_back(static_cast<char>(0x80 | (value & 0x3F)));
        } else if (value <= 0xFFFF) {
            result.push_back(static_cast<char>(0xE0 | (value >> 12)));
            result.push_back(static_cast<char>(0x80 | ((value >> 6) & 0x3F)));
            result.push_back(static_cast<char>(0x80 | (value & 0x3F)));
        } else {
            result.push_back(static_cast<char>(0xF0 | (value >> 18)));
            result.push_back(static_cast<char>(0x80 | ((value >> 12) & 0x3F)));
            result.push_back(static_cast<char>(0x80 | ((value >> 6) & 0x3F)));
            result.push_back(static_cast<char>(0x80 | (value & 0x3F)));
        }
    }
    return result;
}

char32_t lower(char32_t value) {
    if (value >= U'A' && value <= U'Z')
        return value + (U'a' - U'A');
    if (value >= 0x0410 && value <= 0x042F)
        return value + 0x20;
    if (value == 0x0401)
        return 0x0451;
    return value;
}

bool isRussian(const Codepoints &word) {
    return std::any_of(word.begin(), word.end(), [](char32_t c) {
        return (c >= 0x0400 && c <= 0x04FF);
    });
}

std::string normalized(const Codepoints &word) {
    Codepoints lowerWord;
    lowerWord.reserve(word.size());
    std::transform(word.begin(), word.end(), std::back_inserter(lowerWord), lower);
    return encodeUtf8(lowerWord);
}

const std::unordered_set<std::string> &englishWords() {
    static const std::unordered_set<std::string> words{
        "a", "about", "after", "again", "all", "also", "and", "any", "are", "as", "at",
        "back", "be", "because", "been", "before", "being", "best", "better", "between",
        "big", "both", "but", "by", "can", "cannot", "come", "could", "day", "did", "do",
        "does", "done", "down", "each", "even", "every", "few", "first", "for", "from",
        "get", "give", "go", "good", "great", "had", "has", "have", "he", "hello", "her",
        "here", "him", "his", "how", "i", "if", "in", "into", "is", "it", "its", "just",
        "know", "large", "last", "later", "left", "like", "little", "long", "look", "made",
        "make", "many", "may", "me", "more", "most", "much", "must", "my", "new", "next",
        "no", "not", "now", "of", "off", "on", "one", "only", "or", "other", "our", "out",
        "over", "people", "please", "put", "right", "said", "same", "see", "she", "should",
        "since", "small", "so", "some", "still", "such", "take", "than", "that", "the",
        "their", "them", "then", "there", "these", "they", "thing", "think", "this", "those",
        "through", "time", "to", "too", "two", "under", "up", "us", "use", "very", "want",
        "was", "way", "we", "well", "were", "what", "when", "where", "which", "who", "will",
        "with", "work", "would", "year", "yes", "you", "your"
    };
    return words;
}

const std::unordered_set<std::string> &russianWords() {
    static const std::unordered_set<std::string> words{
        "а", "без", "более", "большой", "бы", "быть", "в", "важно", "вас", "ваш", "ведь",
        "весь", "вместе", "во", "вот", "время", "все", "всегда", "вы", "где", "да", "даже",
        "для", "до", "его", "ее", "если", "есть", "еще", "же", "за", "здесь", "и", "из",
        "или", "им", "их", "как", "какой", "когда", "кто", "ли", "лишь", "лучше", "мало",
        "между", "меня", "мне", "много", "может", "можно", "мой", "мы", "на", "надо",
        "наш", "не", "него", "нее", "нет", "ни", "нибудь", "них", "но", "ну", "о", "об",
        "один", "он", "она", "они", "оно", "от", "очень", "по", "под", "после", "потом",
        "почему", "при", "привет", "про", "раз", "с", "сам", "самый", "свой", "себя",
        "сейчас", "со", "так", "также", "такой", "там", "тебя", "тем", "то", "тогда",
        "тоже", "той", "только", "тот", "тут", "ты", "у", "уже", "хорошо", "хоть", "чего",
        "человек", "чем", "через", "что", "чтобы", "эта", "эти", "это", "этот", "я"
    };
    return words;
}

bool contains(const std::unordered_set<std::string> &words, const std::string &word) {
    return words.find(word) != words.end();
}

std::string layoutName(const std::string &layout) {
    const auto variant = layout.find('+');
    return layout.substr(0, variant);
}

bool isKnownForLayout(const std::string &layout, const std::string &word,
                      const std::vector<std::string> &userWords) {
    const auto name = layoutName(layout);
    if (name == "ru" && contains(russianWords(), word))
        return true;
    if ((name == "us" || name == "gb" || name == "en") &&
        contains(englishWords(), word))
        return true;
    return std::any_of(userWords.begin(), userWords.end(), [&](const auto &candidate) {
        return normalized(decodeUtf8(candidate)) == word;
    });
}

bool isException(const std::vector<std::string> &exceptions, const std::string &word) {
    return std::any_of(exceptions.begin(), exceptions.end(), [&](const auto &candidate) {
        return normalized(decodeUtf8(candidate)) == word;
    });
}

bool isUserWord(const std::vector<std::string> &words, const std::string &word) {
    return std::any_of(words.begin(), words.end(), [&](const auto &candidate) {
        return normalized(decodeUtf8(candidate)) == word;
    });
}

bool copyBuffer(const std::string &value, char *output, size_t outputSize) {
    if (!output || outputSize == 0 || value.size() + 1 > outputSize)
        return false;
    std::copy(value.begin(), value.end(), output);
    output[value.size()] = '\0';
    return true;
}

}

std::string correctWord(const std::string &word) {
    return correctWordWithSettings(word, "us", "ru", 0, {}, {});
}

std::string correctWordWithSettings(const std::string &word,
                                    const std::string &firstLayout,
                                    const std::string &secondLayout,
                                    int direction,
                                    const std::vector<std::string> &words,
                                    const std::vector<std::string> &exceptions) {
    const auto codepoints = decodeUtf8(word);
    if (codepoints.empty() || codepoints.size() > 64 || direction < 0 || direction > 2)
        return word;

    const auto sourceNormalized = normalized(codepoints);
    if (isException(exceptions, sourceNormalized))
        return word;

    const auto firstToSecond = mapWordBetweenLayouts(word, firstLayout, secondLayout);
    const auto secondToFirst = mapWordBetweenLayouts(word, secondLayout, firstLayout);
    const auto firstToSecondNormalized = normalized(decodeUtf8(firstToSecond));
    const auto secondToFirstNormalized = normalized(decodeUtf8(secondToFirst));
    const bool sourceFirstIsRussian = layoutName(firstLayout) == "ru";
    const bool sourceSecondIsRussian = layoutName(secondLayout) == "ru";
    const bool containsCyrillic = isRussian(codepoints);

    bool firstToSecondKnown =
        !isKnownForLayout(firstLayout, sourceNormalized, words) &&
        isKnownForLayout(secondLayout, firstToSecondNormalized, words);
    bool secondToFirstKnown =
        !isKnownForLayout(secondLayout, sourceNormalized, words) &&
        isKnownForLayout(firstLayout, secondToFirstNormalized, words);

    if (sourceFirstIsRussian != sourceSecondIsRussian && containsCyrillic) {
        if (sourceFirstIsRussian)
            secondToFirstKnown = false;
        else
            firstToSecondKnown = false;
    } else if (sourceFirstIsRussian != sourceSecondIsRussian && !containsCyrillic) {
        if (sourceFirstIsRussian)
            firstToSecondKnown = false;
        else
            secondToFirstKnown = false;
    }

    if (direction == 1)
        secondToFirstKnown = false;
    else if (direction == 2)
        firstToSecondKnown = false;

    if (firstToSecondKnown && firstToSecond != word && !secondToFirstKnown)
        return firstToSecond;
    if (secondToFirstKnown && secondToFirst != word && !firstToSecondKnown)
        return secondToFirst;
    return word;
}

}

extern "C" int layoutly_correct_word(const char *input, char *output, size_t output_size) {
    if (!input || !output || output_size == 0)
        return 0;
    const auto settings = layoutly::readSettings();
    char first[128] = {};
    char second[128] = {};
    const auto layouts = layoutly::detectKeyboardLayouts();
    if (settings.firstLayout.empty() || settings.secondLayout.empty() ||
        std::none_of(layouts.begin(), layouts.end(), [&](const auto &layout) {
            return layout.id() == settings.firstLayout;
        }) ||
        std::none_of(layouts.begin(), layouts.end(), [&](const auto &layout) {
            return layout.id() == settings.secondLayout;
        })) {
        if (layouts.size() < 2)
            return layoutly::copyBuffer(input, output, output_size);
        const auto firstLayout = layouts[0].id();
        const auto secondLayout = layouts[1].id();
        if (firstLayout.size() >= sizeof(first) || secondLayout.size() >= sizeof(second))
            return 0;
        std::copy(firstLayout.begin(), firstLayout.end(), first);
        std::copy(secondLayout.begin(), secondLayout.end(), second);
    } else {
        if (settings.firstLayout.size() >= sizeof(first) ||
            settings.secondLayout.size() >= sizeof(second))
            return 0;
        std::copy(settings.firstLayout.begin(), settings.firstLayout.end(), first);
        std::copy(settings.secondLayout.begin(), settings.secondLayout.end(), second);
    }
    auto corrected = layoutly::correctWordWithSettings(
        input, first, second, settings.direction, settings.words, settings.exceptions);
    const auto normalizedCorrected =
        layoutly::normalized(layoutly::decodeUtf8(corrected));
    if (settings.spellAutocorrectEnabled &&
        !layoutly::isException(settings.exceptions, normalizedCorrected) &&
        !layoutly::isUserWord(settings.words, normalizedCorrected)) {
        const auto firstLocale = settings.firstDictionary.empty()
            ? layoutly::dictionaryLocaleForLayout(first)
            : settings.firstDictionary;
        const auto secondLocale = settings.secondDictionary.empty()
            ? layoutly::dictionaryLocaleForLayout(second)
            : settings.secondDictionary;
        const auto suggestion =
            layoutly::spellingSuggestion(corrected, firstLocale, secondLocale);
        if (!suggestion.empty())
            corrected = suggestion;
    }
    return layoutly::copyBuffer(corrected, output, output_size);
}
