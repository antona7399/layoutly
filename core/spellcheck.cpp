#include "spellcheck.h"
#include "settings.h"

#include <algorithm>
#include <array>
#include <cerrno>
#include <cctype>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fcntl.h>
#include <memory>
#include <string>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include <utility>

namespace layoutly {
namespace {

struct DictionaryInfo {
    const char *locale;
    const char *package;
    const char *layout;
};

constexpr std::array dictionaries{
    DictionaryInfo{"en_US", "hunspell-en_us", "us"},
    DictionaryInfo{"en_GB", "hunspell-en_gb", "gb"},
    DictionaryInfo{"ru_RU", "hunspell-ru", "ru"},
    DictionaryInfo{"de_DE", "hunspell-de", "de"},
    DictionaryInfo{"es_ES", "hunspell-es_es", "es"},
    DictionaryInfo{"fr_FR", "hunspell-fr-revised", "fr"},
    DictionaryInfo{"it_IT", "hunspell-it", "it"},
    DictionaryInfo{"nl_NL", "hunspell-nl", "nl"},
    DictionaryInfo{"pl_PL", "hunspell-pl", "pl"},
    DictionaryInfo{"el_GR", "hunspell-el", "gr"},
};

struct WordToken {
    size_t start;
    std::string word;
};

std::string normalizedLocale(std::string_view locale) {
    std::string result(locale);
    std::replace(result.begin(), result.end(), '-', '_');
    std::transform(result.begin(), result.end(), result.begin(),
                   [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
    return result;
}

bool isWordByte(unsigned char value) {
    return (value >= 'a' && value <= 'z') || (value >= 'A' && value <= 'Z') ||
           value >= 0x80 || value == '\'';
}

std::vector<WordToken> tokenize(std::string_view text) {
    std::vector<WordToken> result;
    for (size_t index = 0; index < text.size();) {
        if (!isWordByte(static_cast<unsigned char>(text[index]))) {
            ++index;
            continue;
        }
        const auto start = index;
        while (index < text.size() &&
               isWordByte(static_cast<unsigned char>(text[index])))
            ++index;
        auto word = std::string(text.substr(start, index - start));
        if (word != "'")
            result.push_back({start, std::move(word)});
    }
    return result;
}

void appendUtf8(std::string &output, uint32_t codepoint) {
    if (codepoint < 0x80) {
        output.push_back(static_cast<char>(codepoint));
    } else if (codepoint < 0x800) {
        output.push_back(static_cast<char>(0xC0 | (codepoint >> 6)));
        output.push_back(static_cast<char>(0x80 | (codepoint & 0x3F)));
    } else if (codepoint < 0x10000) {
        output.push_back(static_cast<char>(0xE0 | (codepoint >> 12)));
        output.push_back(static_cast<char>(0x80 | ((codepoint >> 6) & 0x3F)));
        output.push_back(static_cast<char>(0x80 | (codepoint & 0x3F)));
    } else {
        output.push_back(static_cast<char>(0xF0 | (codepoint >> 18)));
        output.push_back(static_cast<char>(0x80 | ((codepoint >> 12) & 0x3F)));
        output.push_back(static_cast<char>(0x80 | ((codepoint >> 6) & 0x3F)));
        output.push_back(static_cast<char>(0x80 | (codepoint & 0x3F)));
    }
}

std::string normalizedWord(std::string_view word) {
    std::string result;
    for (size_t i = 0; i < word.size();) {
        const auto first = static_cast<unsigned char>(word[i]);
        size_t length = first < 0x80 ? 1 : (first & 0xE0) == 0xC0 ? 2
                                      : (first & 0xF0) == 0xE0 ? 3
                                      : (first & 0xF8) == 0xF0 ? 4 : 0;
        if (!length || i + length > word.size()) {
            result.push_back(word[i++]);
            continue;
        }
        uint32_t codepoint = first & (length == 1 ? 0x7F : length == 2 ? 0x1F
                                             : length == 3   ? 0x0F
                                                             : 0x07);
        bool valid = true;
        for (size_t j = 1; j < length; ++j) {
            const auto next = static_cast<unsigned char>(word[i + j]);
            if ((next & 0xC0) != 0x80) {
                valid = false;
                break;
            }
            codepoint = (codepoint << 6) | (next & 0x3F);
        }
        if (!valid) {
            result.push_back(word[i++]);
            continue;
        }
        if (codepoint >= 'A' && codepoint <= 'Z')
            codepoint += 'a' - 'A';
        else if (codepoint >= 0x0410 && codepoint <= 0x042F)
            codepoint += 0x20;
        else if (codepoint == 0x0401)
            codepoint = 0x0451;
        appendUtf8(result, codepoint);
        i += length;
    }
    return result;
}

bool isIgnoredWord(const std::string &word, const Settings &settings) {
    const auto normalized = normalizedWord(word);
    const auto contains = [&normalized](const std::vector<std::string> &words) {
        return std::any_of(words.begin(), words.end(), [&normalized](const auto &candidate) {
            return normalizedWord(candidate) == normalized;
        });
    };
    return contains(settings.words) || contains(settings.exceptions);
}

std::filesystem::path dataHome() {
    if (const char *path = std::getenv("XDG_DATA_HOME"); path && *path)
        return path;
    if (const char *home = std::getenv("HOME"); home && *home)
        return std::filesystem::path(home) / ".local/share";
    return {};
}

std::filesystem::path dictionaryBase(std::string_view locale) {
    const auto target = normalizedLocale(locale);
    std::vector<std::filesystem::path> roots{
        "/usr/share/hunspell",
        "/usr/share/myspell/dicts",
    };
    const auto userData = dataHome();
    if (!userData.empty()) {
        roots.push_back(userData / "hunspell");
        roots.push_back(userData / "layoutly/dictionaries");
    }

    for (const auto &root : roots) {
        std::error_code error;
        if (!std::filesystem::is_directory(root, error))
            continue;
        for (std::filesystem::recursive_directory_iterator it(
                 root, std::filesystem::directory_options::skip_permission_denied,
                 error), end;
             it != end; it.increment(error)) {
            if (error) {
                error.clear();
                continue;
            }
            if (!it->is_regular_file(error) || it->path().extension() != ".dic")
                continue;
            const auto stem = it->path().stem().string();
            if (normalizedLocale(stem) != target)
                continue;
            auto affix = it->path();
            affix.replace_extension(".aff");
            if (std::filesystem::is_regular_file(affix, error))
                return it->path().parent_path() / stem;
        }
    }
    return {};
}

bool importDictionaryFiles(std::string_view locale, std::string_view dicPath) {
    if (dictionaryPackageForLocale(locale).empty())
        return false;
    std::filesystem::path sourceDic(dicPath);
    if (sourceDic.extension() != ".dic")
        return false;
    auto sourceAff = sourceDic;
    sourceAff.replace_extension(".aff");

    std::error_code error;
    const auto dicSize = std::filesystem::file_size(sourceDic, error);
    if (error || dicSize == 0 || dicSize > 100 * 1024 * 1024)
        return false;
    const auto affSize = std::filesystem::file_size(sourceAff, error);
    if (error || affSize == 0 || affSize > 10 * 1024 * 1024)
        return false;

    const auto userData = dataHome();
    if (userData.empty())
        return false;
    const auto directory = userData / "layoutly/dictionaries";
    std::filesystem::create_directories(directory, error);
    if (error)
        return false;

    const auto destinationDic = directory / (std::string(locale) + ".dic");
    const auto destinationAff = directory / (std::string(locale) + ".aff");
    auto temporaryDic = destinationDic;
    const auto suffix = ".tmp." + std::to_string(
        std::chrono::steady_clock::now().time_since_epoch().count());
    temporaryDic += suffix;
    auto temporaryAff = destinationAff;
    temporaryAff += suffix;
    const auto removeTemporaryFiles = [&] {
        std::error_code cleanupError;
        std::filesystem::remove(temporaryDic, cleanupError);
        cleanupError.clear();
        std::filesystem::remove(temporaryAff, cleanupError);
    };
    std::filesystem::copy_file(sourceDic, temporaryDic,
                               std::filesystem::copy_options::overwrite_existing,
                               error);
    if (error) {
        removeTemporaryFiles();
        return false;
    }
    std::filesystem::copy_file(sourceAff, temporaryAff,
                               std::filesystem::copy_options::overwrite_existing,
                               error);
    if (error) {
        removeTemporaryFiles();
        return false;
    }

    auto backupDic = destinationDic;
    backupDic += suffix + ".bak";
    auto backupAff = destinationAff;
    backupAff += suffix + ".bak";
    const bool hadDic = std::filesystem::exists(destinationDic, error);
    if (error) {
        removeTemporaryFiles();
        return false;
    }
    const bool hadAff = std::filesystem::exists(destinationAff, error);
    if (error) {
        removeTemporaryFiles();
        return false;
    }
    if (hadDic) {
        std::filesystem::rename(destinationDic, backupDic, error);
        if (error) {
            removeTemporaryFiles();
            return false;
        }
    }
    if (hadAff) {
        std::filesystem::rename(destinationAff, backupAff, error);
        if (error) {
            removeTemporaryFiles();
            if (hadDic)
                std::filesystem::rename(backupDic, destinationDic, error);
            return false;
        }
    }

    std::filesystem::rename(temporaryAff, destinationAff, error);
    if (!error)
        std::filesystem::rename(temporaryDic, destinationDic, error);
    if (error) {
        std::filesystem::remove(destinationAff);
        if (hadAff)
            std::filesystem::rename(backupAff, destinationAff, error);
        if (hadDic)
            std::filesystem::rename(backupDic, destinationDic, error);
        removeTemporaryFiles();
        return false;
    }
    if (hadDic)
        std::filesystem::remove(backupDic);
    if (hadAff)
        std::filesystem::remove(backupAff);
    return true;
}

bool writeAll(int fd, std::string_view text) {
    size_t offset = 0;
    while (offset < text.size()) {
        const auto count = write(fd, text.data() + offset, text.size() - offset);
        if (count < 0 && errno == EINTR)
            continue;
        if (count <= 0)
            return false;
        offset += static_cast<size_t>(count);
    }
    return true;
}

bool readLine(int fd, std::string &line) {
    line.clear();
    char ch = 0;
    while (line.size() < 16384) {
        const auto count = read(fd, &ch, 1);
        if (count < 0 && errno == EINTR)
            continue;
        if (count <= 0)
            return false;
        if (ch == '\n')
            return true;
        if (ch != '\r')
            line.push_back(ch);
    }
    return false;
}

class HunspellSession {
public:
    explicit HunspellSession(const std::filesystem::path &base) {
        int toChild[2];
        int fromChild[2];
        if (pipe(toChild) != 0)
            return;
        if (pipe(fromChild) != 0) {
            close(toChild[0]);
            close(toChild[1]);
            return;
        }

        child_ = fork();
        if (child_ < 0) {
            close(toChild[0]);
            close(toChild[1]);
            close(fromChild[0]);
            close(fromChild[1]);
            return;
        }
        if (child_ == 0) {
            dup2(toChild[0], STDIN_FILENO);
            dup2(fromChild[1], STDOUT_FILENO);
            const int error = open("/dev/null", O_WRONLY);
            if (error >= 0)
                dup2(error, STDERR_FILENO);
            close(toChild[0]);
            close(toChild[1]);
            close(fromChild[0]);
            close(fromChild[1]);
            const std::string dictionary = base.string();
            char *arguments[] = {
                const_cast<char *>("hunspell"),
                const_cast<char *>("-a"),
                const_cast<char *>("-d"),
                const_cast<char *>(dictionary.c_str()),
                nullptr,
            };
            execvp(arguments[0], arguments);
            _exit(127);
        }

        close(toChild[0]);
        close(fromChild[1]);
        input_ = toChild[1];
        output_ = fromChild[0];
        std::string header;
        if (readLine(output_, header) && header.rfind("@(#)", 0) == 0)
            ready_ = true;
    }

    ~HunspellSession() {
        closeSession();
    }

    HunspellSession(const HunspellSession &) = delete;
    HunspellSession &operator=(const HunspellSession &) = delete;

    bool ready() const {
        return ready_;
    }

    bool check(const std::string &word, bool &correct,
               std::vector<std::string> &suggestions) {
        if (!ready_ || !writeAll(input_, word + "\n"))
            return false;
        std::string response;
        if (!readLine(output_, response))
            return false;
        correct = !response.empty() && response[0] != '&' && response[0] != '#';
        suggestions.clear();
        if (response.empty() || response[0] != '&')
            return true;
        const auto separator = response.find(": ");
        if (separator == std::string::npos)
            return true;
        const auto list = response.substr(separator + 2);
        size_t start = 0;
        while (start <= list.size()) {
            const auto end = list.find(", ", start);
            const auto suggestion = list.substr(
                start, end == std::string::npos ? std::string::npos : end - start);
            if (!suggestion.empty())
                suggestions.push_back(suggestion);
            if (end == std::string::npos)
                break;
            start = end + 2;
        }
        return true;
    }

private:
    void closeSession() {
        if (input_ >= 0) {
            close(input_);
            input_ = -1;
        }
        if (output_ >= 0) {
            close(output_);
            output_ = -1;
        }
        if (child_ > 0) {
            int status = 0;
            while (waitpid(child_, &status, 0) < 0 && errno == EINTR) {
            }
            child_ = -1;
        }
    }

    pid_t child_ = -1;
    int input_ = -1;
    int output_ = -1;
    bool ready_ = false;
};

struct LocaleSession {
    std::string locale;
    std::unique_ptr<HunspellSession> session;
};

std::vector<LocaleSession> openSessions(const std::string &firstLocale,
                                        const std::string &secondLocale) {
    std::vector<LocaleSession> result;
    for (const auto &locale : {firstLocale, secondLocale}) {
        if (locale.empty() ||
            std::any_of(result.begin(), result.end(), [&](const auto &entry) {
                return entry.locale == locale;
            }))
            continue;
        const auto base = dictionaryBase(locale);
        if (base.empty())
            continue;
        auto session = std::make_unique<HunspellSession>(base);
        if (session->ready())
            result.push_back({locale, std::move(session)});
    }
    return result;
}

std::string jsonString(std::string_view value) {
    std::string result = "\"";
    for (const unsigned char ch : value) {
        switch (ch) {
        case '"': result += "\\\""; break;
        case '\\': result += "\\\\"; break;
        case '\n': result += "\\n"; break;
        case '\r': result += "\\r"; break;
        case '\t': result += "\\t"; break;
        default:
            if (ch < 0x20)
                result += '?';
            else
                result += static_cast<char>(ch);
        }
    }
    result += '"';
    return result;
}

}

std::vector<std::string> supportedDictionaryLocales() {
    std::vector<std::string> result;
    for (const auto &dictionary : dictionaries)
        result.emplace_back(dictionary.locale);
    return result;
}

std::string dictionaryLocaleForLayout(std::string_view layout) {
    const auto separator = layout.find('+');
    const auto name = layout.substr(0, separator);
    for (const auto &dictionary : dictionaries) {
        if (name == dictionary.layout)
            return dictionary.locale;
    }
    if (name == "en")
        return "en_US";
    return {};
}

std::string dictionaryPackageForLocale(std::string_view locale) {
    for (const auto &dictionary : dictionaries) {
        if (locale == dictionary.locale)
            return dictionary.package;
    }
    return {};
}

bool isDictionaryInstalled(std::string_view locale) {
    return !dictionaryBase(locale).empty();
}

std::vector<SpellingIssue> checkSpelling(std::string_view text,
                                        const std::string &firstLocale,
                                        const std::string &secondLocale,
                                        std::string &error) {
    if (text.size() > 16384) {
        error = "Text exceeds the 16 KiB spell-check limit.";
        return {};
    }
    const auto tokens = tokenize(text);
    if (tokens.size() > 512) {
        error = "Text contains too many words to check at once.";
        return {};
    }
    if (tokens.empty())
        return {};

    auto sessions = openSessions(firstLocale, secondLocale);
    if (sessions.empty()) {
        error = "No matching Hunspell dictionaries are installed.";
        return {};
    }

    std::vector<SpellingIssue> issues;
    for (const auto &token : tokens) {
        bool correctInAnyDictionary = false;
        std::vector<std::string> suggestions;
        for (auto &entry : sessions) {
            bool correct = false;
            std::vector<std::string> found;
            if (!entry.session->check(token.word, correct, found)) {
                error = "Hunspell stopped responding while checking text.";
                return {};
            }
            if (correct) {
                correctInAnyDictionary = true;
                break;
            }
            for (const auto &suggestion : found) {
                if (std::find(suggestions.begin(), suggestions.end(), suggestion) ==
                    suggestions.end())
                    suggestions.push_back(suggestion);
            }
        }
        if (!correctInAnyDictionary)
            issues.push_back({token.start, token.word, std::move(suggestions)});
    }
    return issues;
}

std::string applySpellingSuggestions(std::string_view text,
                                     const std::string &firstLocale,
                                     const std::string &secondLocale,
                                     std::string &error) {
    const auto issues = checkSpelling(text, firstLocale, secondLocale, error);
    if (!error.empty())
        return {};
    std::string result;
    size_t offset = 0;
    for (const auto &issue : issues) {
        if (issue.suggestions.empty())
            continue;
        result.append(text.substr(offset, issue.start - offset));
        result += issue.suggestions.front();
        offset = issue.start + issue.word.size();
    }
    result.append(text.substr(offset));
    return result;
}

std::string spellingSuggestion(std::string_view word,
                               const std::string &firstLocale,
                               const std::string &secondLocale) {
    std::string error;
    const auto issues = checkSpelling(word, firstLocale, secondLocale, error);
    if (!error.empty() || issues.empty() || issues.front().suggestions.empty())
        return {};
    return issues.front().suggestions.front();
}

}

extern "C" int layoutly_get_supported_dictionaries(char *output, size_t output_size) {
    std::string contents;
    for (const auto &locale : layoutly::supportedDictionaryLocales())
        contents += locale + "\n";
    if (!output || output_size == 0 || contents.size() + 1 > output_size)
        return 0;
    std::copy(contents.begin(), contents.end(), output);
    output[contents.size()] = '\0';
    return 1;
}

extern "C" int layoutly_get_dictionary_packages(const char *first_locale,
                                                const char *second_locale,
                                                char *output,
                                                size_t output_size) {
    if (!first_locale || !second_locale || !output || output_size == 0)
        return 0;
    std::string contents;
    for (const auto *locale : {first_locale, second_locale}) {
        const auto package = layoutly::dictionaryPackageForLocale(locale);
        if (package.empty() || layoutly::isDictionaryInstalled(locale) ||
            contents.find(package + "\n") != std::string::npos)
            continue;
        contents += package + "\n";
    }
    if (contents.size() + 1 > output_size)
        return 0;
    std::copy(contents.begin(), contents.end(), output);
    output[contents.size()] = '\0';
    return 1;
}

extern "C" int layoutly_is_dictionary_installed(const char *locale) {
    return locale && layoutly::isDictionaryInstalled(locale);
}

extern "C" int layoutly_import_dictionary(const char *locale, const char *dic_path) {
    return locale && dic_path &&
           layoutly::importDictionaryFiles(locale, dic_path);
}

extern "C" int layoutly_spellcheck_text(const char *text, const char *first_locale,
                                        const char *second_locale, int apply,
                                        char *output, size_t output_size) {
    if (!text || !first_locale || !second_locale || !output || output_size == 0)
        return 0;
    std::string error;
    std::string result;
    const auto settings = layoutly::readSettings();
    auto issues = layoutly::checkSpelling(text, first_locale, second_locale, error);
    if (!error.empty())
        return 0;
    issues.erase(std::remove_if(issues.begin(), issues.end(), [&settings](const auto &issue) {
        return layoutly::isIgnoredWord(issue.word, settings);
    }), issues.end());
    if (apply) {
        size_t offset = 0;
        for (const auto &issue : issues) {
            if (issue.suggestions.empty())
                continue;
            result.append(text + offset, issue.start - offset);
            result += issue.suggestions.front();
            offset = issue.start + issue.word.size();
        }
        result.append(text + offset);
    } else {
        result = "[";
        for (size_t i = 0; i < issues.size(); ++i) {
            if (i)
                result += ",";
            result += "{\"start\":" + std::to_string(issues[i].start) +
                      ",\"word\":" + layoutly::jsonString(issues[i].word) +
                      ",\"suggestions\":[";
            for (size_t j = 0; j < issues[i].suggestions.size(); ++j) {
                if (j)
                    result += ",";
                result += layoutly::jsonString(issues[i].suggestions[j]);
            }
            result += "]}";
        }
        result += "]";
    }
    if (result.size() + 1 > output_size)
        return 0;
    std::copy(result.begin(), result.end(), output);
    output[result.size()] = '\0';
    return 1;
}
