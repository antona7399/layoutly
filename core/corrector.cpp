#include "corrector.h"

#include "c_api.h"

#include <algorithm>
#include <cstring>
#include <cstdlib>
#include <filesystem>
#include <fstream>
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

constexpr std::u32string_view englishLower = U"qwertyuiop[]asdfghjkl;'zxcvbnm,./`";
constexpr std::u32string_view russianLower = U"йцукенгшщзхъфывапролджэячсмитьбю.ё";
constexpr std::u32string_view englishUpper = U"QWERTYUIOP{}ASDFGHJKL:\"ZXCVBNM<>?~";
constexpr std::u32string_view russianUpper = U"ЙЦУКЕНГШЩЗХЪФЫВАПРОЛДЖЭЯЧСМИТЬБЮ,Ё";

static_assert(englishLower.size() == russianLower.size());
static_assert(englishUpper.size() == russianUpper.size());

Codepoints mapLayout(const Codepoints &input, bool toRussian) {
    Codepoints result;
    result.reserve(input.size());
    const auto &fromLower = toRussian ? englishLower : russianLower;
    const auto &toLower = toRussian ? russianLower : englishLower;
    const auto &fromUpper = toRussian ? englishUpper : russianUpper;
    const auto &toUpper = toRussian ? russianUpper : englishUpper;

    for (const char32_t character : input) {
        const auto lowerIt = fromLower.find(character);
        if (lowerIt != std::u32string_view::npos) {
            result.push_back(toLower[lowerIt]);
            continue;
        }
        const auto upperIt = fromUpper.find(character);
        if (upperIt != std::u32string_view::npos) {
            result.push_back(toUpper[upperIt]);
            continue;
        }
        result.push_back(character);
    }
    return result;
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

}

std::string correctWord(const std::string &word) {
    const auto codepoints = decodeUtf8(word);
    if (codepoints.empty() || codepoints.size() > 64)
        return word;

    const bool sourceRussian = isRussian(codepoints);
    const auto mapped = mapLayout(codepoints, !sourceRussian);
    const auto sourceNormalized = normalized(codepoints);
    const auto mappedNormalized = normalized(mapped);

    const bool sourceKnown = sourceRussian ? contains(russianWords(), sourceNormalized)
                                           : contains(englishWords(), sourceNormalized);
    const bool mappedKnown = sourceRussian ? contains(englishWords(), mappedNormalized)
                                           : contains(russianWords(), mappedNormalized);
    if (!sourceKnown && mappedKnown)
        return encodeUtf8(mapped);
    return word;
}

}

extern "C" int layoutly_correct_word(const char *input, char *output, size_t output_size) {
    if (!input || !output || output_size == 0)
        return 0;
    const std::string corrected = layoutly::correctWord(input);
    if (corrected.size() + 1 > output_size)
        return 0;
    std::memcpy(output, corrected.c_str(), corrected.size() + 1);
    return 1;
}

namespace {

std::filesystem::path settingsPath() {
    if (const char *configHome = std::getenv("XDG_CONFIG_HOME"); configHome && *configHome)
        return std::filesystem::path(configHome) / "layoutly" / "settings.ini";
    if (const char *home = std::getenv("HOME"); home && *home)
        return std::filesystem::path(home) / ".config" / "layoutly" / "settings.ini";
    return {};
}

}

extern "C" int layoutly_is_enabled(void) {
    const auto path = settingsPath();
    if (path.empty())
        return 1;

    std::ifstream settings(path);
    std::string line;
    while (std::getline(settings, line)) {
        if (line == "enabled=0")
            return 0;
        if (line == "enabled=1")
            return 1;
    }
    return 1;
}

extern "C" int layoutly_set_enabled(int enabled) {
    const auto path = settingsPath();
    if (path.empty())
        return 0;

    std::error_code error;
    std::filesystem::create_directories(path.parent_path(), error);
    if (error)
        return 0;

    const auto temporary = path.string() + ".tmp";
    {
        std::ofstream settings(temporary, std::ios::trunc);
        if (!settings)
            return 0;
        settings << "enabled=" << (enabled ? 1 : 0) << '\n';
        settings.flush();
        settings.close();
        if (!settings) {
            std::filesystem::remove(temporary);
            return 0;
        }
    }
    std::filesystem::rename(temporary, path, error);
    if (error) {
        std::filesystem::remove(temporary);
        return 0;
    }
    return 1;
}
