#include "layouts.h"

#include <xkbcommon/xkbcommon.h>

#include <algorithm>
#include <array>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <mutex>
#include <regex>
#include <sstream>
#include <string>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include <unordered_map>
#include <vector>

namespace layoutly {
namespace {

struct KeyPosition {
    xkb_keycode_t keycode;
    xkb_level_index_t level;
};

struct KeyMap {
    std::unique_ptr<xkb_context, decltype(&xkb_context_unref)> context{
        nullptr, xkb_context_unref};
    std::unique_ptr<xkb_keymap, decltype(&xkb_keymap_unref)> keymap{
        nullptr, xkb_keymap_unref};
    std::unordered_map<char32_t, KeyPosition> positions;
};

std::string runCommand(const std::vector<std::string> &arguments) {
    int pipefd[2];
    if (pipe(pipefd) != 0)
        return {};

    const pid_t child = fork();
    if (child < 0) {
        close(pipefd[0]);
        close(pipefd[1]);
        return {};
    }
    if (child == 0) {
        close(pipefd[0]);
        if (dup2(pipefd[1], STDOUT_FILENO) < 0)
            _exit(127);
        close(pipefd[1]);
        std::vector<char *> argv;
        argv.reserve(arguments.size() + 1);
        for (const auto &argument : arguments)
            argv.push_back(const_cast<char *>(argument.c_str()));
        argv.push_back(nullptr);
        execvp(argv.front(), argv.data());
        _exit(127);
    }

    close(pipefd[1]);
    std::string output;
    std::array<char, 1024> buffer{};
    ssize_t count = 0;
    while ((count = read(pipefd[0], buffer.data(), buffer.size())) > 0) {
        if (output.size() + static_cast<size_t>(count) > 8192) {
            output.clear();
            break;
        }
        output.append(buffer.data(), static_cast<size_t>(count));
    }
    close(pipefd[0]);

    int status = 0;
    pid_t waited = 0;
    do {
        waited = waitpid(child, &status, 0);
    } while (waited < 0 && errno == EINTR);
    if (waited != child || !WIFEXITED(status) || WEXITSTATUS(status) != 0)
        return {};
    return output;
}

std::vector<std::string> split(const std::string &value, char delimiter,
                               bool preserveEmpty = false) {
    std::vector<std::string> result;
    std::istringstream input(value);
    std::string token;
    while (std::getline(input, token, delimiter))
        if (preserveEmpty || !token.empty())
            result.push_back(token);
    return result;
}

KeyboardLayout parseLayout(std::string token) {
    const auto separator = token.find('+');
    if (separator == std::string::npos)
        return {token, {}};
    return {token.substr(0, separator), token.substr(separator + 1)};
}

std::vector<KeyboardLayout> parseLayouts(const std::string &layouts,
                                         const std::string &variants = {}) {
    const auto names = split(layouts, ',');
    const auto variantNames = split(variants, ',', true);
    std::vector<KeyboardLayout> result;
    for (size_t i = 0; i < names.size(); ++i) {
        auto layout = parseLayout(names[i]);
        if (layout.variant.empty() && i < variantNames.size())
            layout.variant = variantNames[i];
        if (!layout.name.empty() &&
            std::none_of(result.begin(), result.end(), [&](const auto &existing) {
                return existing.id() == layout.id();
            }))
            result.push_back(std::move(layout));
    }
    return result;
}

std::string runHyprlandOption(const std::string &option) {
    const auto output = runCommand({"hyprctl", "getoption", option, "-j"});
    const std::regex valueExpression(R"re("str"\s*:\s*"([^"]*)")re");
    std::smatch match;
    return std::regex_search(output, match, valueExpression) ? match[1].str() : std::string();
}

std::vector<KeyboardLayout> detectHyprland() {
    return parseLayouts(runHyprlandOption("input:kb_layout"),
                        runHyprlandOption("input:kb_variant"));
}

std::vector<KeyboardLayout> detectGnome() {
    const auto output = runCommand(
        {"gsettings", "get", "org.gnome.desktop.input-sources", "sources"});
    const std::regex sourceExpression(
        R"re(\(\s*'xkb'\s*,\s*'([^']+)'\s*\))re");
    std::vector<KeyboardLayout> result;
    for (std::sregex_iterator it(output.begin(), output.end(), sourceExpression), end;
         it != end; ++it) {
        auto layout = parseLayout((*it)[1].str());
        if (std::none_of(result.begin(), result.end(), [&](const auto &existing) {
                return existing.id() == layout.id();
            }))
            result.push_back(std::move(layout));
    }
    return result;
}

std::vector<KeyboardLayout> detectKde() {
    const char *home = std::getenv("HOME");
    if (!home)
        return {};
    std::ifstream config(std::filesystem::path(home) / ".config/kxkbrc");
    std::string line, layouts, variants;
    while (std::getline(config, line)) {
        if (line.rfind("LayoutList=", 0) == 0)
            layouts = line.substr(11);
        else if (line.rfind("VariantList=", 0) == 0)
            variants = line.substr(12);
    }
    return parseLayouts(layouts, variants);
}

std::vector<KeyboardLayout> detectLayoutsUncached() {
    const auto desktop = std::string(std::getenv("XDG_CURRENT_DESKTOP")
                                         ? std::getenv("XDG_CURRENT_DESKTOP") : "");
    if (desktop.find("Hyprland") != std::string::npos) {
        auto result = detectHyprland();
        if (!result.empty())
            return result;
    } else if (desktop.find("GNOME") != std::string::npos) {
        auto result = detectGnome();
        if (!result.empty())
            return result;
    } else if (desktop.find("KDE") != std::string::npos) {
        auto result = detectKde();
        if (!result.empty())
            return result;
    }

    if (const char *defaultLayout = std::getenv("XKB_DEFAULT_LAYOUT"))
        return parseLayouts(defaultLayout,
                            std::getenv("XKB_DEFAULT_VARIANT")
                                ? std::getenv("XKB_DEFAULT_VARIANT") : "");
    return {};
}

std::string readLayoutLabel(const std::string &name) {
    std::ifstream rules("/usr/share/X11/xkb/rules/base.lst");
    if (!rules)
        return name;
    std::string line;
    bool inLayouts = false;
    while (std::getline(rules, line)) {
        if (line == "! layout") {
            inLayouts = true;
            continue;
        }
        if (!line.empty() && line[0] == '!') {
            if (inLayouts)
                break;
            continue;
        }
        if (!inLayouts)
            continue;
        std::istringstream row(line);
        std::string code, label;
        if (row >> code && code == name) {
            std::getline(row >> std::ws, label);
            return label.empty() ? name : label;
        }
    }
    return name;
}

std::unique_ptr<KeyMap> createKeyMap(std::string_view id) {
    auto result = std::make_unique<KeyMap>();
    result->context.reset(xkb_context_new(XKB_CONTEXT_NO_FLAGS));
    if (!result->context)
        return {};

    const std::string layoutId(id);
    const auto layout = parseLayout(layoutId);
    const std::string variant = layout.variant;
    const xkb_rule_names names{
        nullptr, nullptr, layout.name.c_str(),
        variant.empty() ? nullptr : variant.c_str(), nullptr
    };
    result->keymap.reset(
        xkb_keymap_new_from_names(result->context.get(), &names,
                                  XKB_KEYMAP_COMPILE_NO_FLAGS));
    if (!result->keymap)
        return {};

    for (xkb_keycode_t keycode = xkb_keymap_min_keycode(result->keymap.get());
         keycode <= xkb_keymap_max_keycode(result->keymap.get()); ++keycode) {
        const auto levels =
            xkb_keymap_num_levels_for_key(result->keymap.get(), keycode, 0);
        for (xkb_level_index_t level = 0; level < levels; ++level) {
            const xkb_keysym_t *symbols = nullptr;
            const int count = xkb_keymap_key_get_syms_by_level(
                result->keymap.get(), keycode, 0, level, &symbols);
            for (int i = 0; i < count; ++i) {
                const auto codepoint = xkb_keysym_to_utf32(symbols[i]);
                if (codepoint)
                    result->positions.try_emplace(
                        static_cast<char32_t>(codepoint), KeyPosition{keycode, level});
            }
        }
    }
    return result;
}

std::shared_ptr<KeyMap> keyMapFor(std::string_view id) {
    static std::mutex mutex;
    static std::unordered_map<std::string, std::shared_ptr<KeyMap>> maps;
    const std::string key(id);
    std::lock_guard lock(mutex);
    if (const auto found = maps.find(key); found != maps.end())
        return found->second;
    auto map = createKeyMap(key);
    if (!map)
        return {};
    auto shared = std::shared_ptr<KeyMap>(std::move(map));
    maps.emplace(key, shared);
    return shared;
}

std::vector<char32_t> decodeUtf8(std::string_view input) {
    std::vector<char32_t> result;
    for (size_t i = 0; i < input.size();) {
        const auto first = static_cast<unsigned char>(input[i]);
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
        if (i + length > input.size())
            return {};
        for (size_t j = 1; j < length; ++j) {
            const auto next = static_cast<unsigned char>(input[i + j]);
            if ((next & 0xC0) != 0x80)
                return {};
            value = (value << 6) | (next & 0x3F);
        }
        result.push_back(value);
        i += length;
    }
    return result;
}

std::string encodeUtf8(const std::vector<char32_t> &input) {
    std::string result;
    for (const auto value : input) {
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

}

std::string KeyboardLayout::id() const {
    return variant.empty() ? name : name + "+" + variant;
}

std::string KeyboardLayout::label() const {
    auto result = readLayoutLabel(name);
    if (!variant.empty())
        result += " (" + variant + ")";
    return result + " [" + id() + "]";
}

std::vector<KeyboardLayout> detectKeyboardLayouts() {
    static const auto layouts = detectLayoutsUncached();
    return layouts;
}

std::string mapWordBetweenLayouts(std::string_view word, std::string_view from,
                                  std::string_view to) {
    if (from == to)
        return std::string(word);
    const auto source = keyMapFor(from);
    const auto target = keyMapFor(to);
    if (!source || !target)
        return std::string(word);

    auto codepoints = decodeUtf8(word);
    if (codepoints.empty())
        return std::string(word);
    for (auto &codepoint : codepoints) {
        const auto position = source->positions.find(codepoint);
        if (position == source->positions.end())
            continue;
        const xkb_keysym_t *symbols = nullptr;
        const int count = xkb_keymap_key_get_syms_by_level(
            target->keymap.get(), position->second.keycode, 0,
            position->second.level, &symbols);
        if (count > 0) {
            const auto mapped = xkb_keysym_to_utf32(symbols[0]);
            if (mapped)
                codepoint = static_cast<char32_t>(mapped);
        }
    }
    return encodeUtf8(codepoints);
}

}
