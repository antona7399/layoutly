#include "addon.h"

#include "c_api.h"

#include <fcitx-utils/key.h>
#include <fcitx/text.h>

#include <string_view>

namespace fcitx {
namespace {

bool hasUnsupportedModifier(const Key &key) {
    const auto states = key.states();
    return states.test(KeyState::Ctrl) || states.test(KeyState::Alt) ||
           states.test(KeyState::Super) || states.test(KeyState::Meta);
}

bool byteOffsetForCharacters(std::string_view text, unsigned int characters,
                             size_t &byteOffset) {
    size_t index = 0;
    for (unsigned int count = 0; count < characters; ++count) {
        if (index >= text.size())
            return false;
        const auto first = static_cast<unsigned char>(text[index]);
        size_t length = first < 0x80 ? 1 : (first & 0xE0) == 0xC0 ? 2
                                      : (first & 0xF0) == 0xE0 ? 3
                                      : (first & 0xF8) == 0xF0 ? 4 : 0;
        if (length == 0 || index + length > text.size())
            return false;
        for (size_t i = 1; i < length; ++i) {
            if ((static_cast<unsigned char>(text[index + i]) & 0xC0) != 0x80)
                return false;
        }
        index += length;
    }
    byteOffset = index;
    return true;
}

bool isWordCodepoint(uint32_t codepoint) {
    return (codepoint >= 'a' && codepoint <= 'z') ||
           (codepoint >= 'A' && codepoint <= 'Z') ||
           (codepoint >= 0x0410 && codepoint <= 0x044F) ||
           codepoint == 0x0401 || codepoint == 0x0451;
}

bool utf8CodepointAt(std::string_view text, size_t offset, uint32_t &codepoint,
                     size_t &length) {
    if (offset >= text.size())
        return false;
    const auto first = static_cast<unsigned char>(text[offset]);
    length = first < 0x80 ? 1 : (first & 0xE0) == 0xC0 ? 2
                                : (first & 0xF0) == 0xE0 ? 3
                                : (first & 0xF8) == 0xF0 ? 4 : 0;
    if (length == 0 || offset + length > text.size())
        return false;
    codepoint = first & (length == 1 ? 0x7F : length == 2 ? 0x1F
                                         : length == 3   ? 0x0F
                                                         : 0x07);
    for (size_t i = 1; i < length; ++i) {
        const auto next = static_cast<unsigned char>(text[offset + i]);
        if ((next & 0xC0) != 0x80)
            return false;
        codepoint = (codepoint << 6) | (next & 0x3F);
    }
    return true;
}

}

void LayoutlyState::updatePreedit(InputContext &context) {
    Text text(buffer_, TextFormatFlag::Underline);
    context.inputPanel().setClientPreedit(text);
    context.updatePreedit();
}

void LayoutlyState::flush(InputContext &context) {
    commitWord(context, {});
    context.inputPanel().setClientPreedit(Text());
    context.updatePreedit();
}

void LayoutlyState::discard(InputContext &context) {
    buffer_.clear();
    clearUndo();
    context.inputPanel().setClientPreedit(Text());
    context.updatePreedit();
}

void LayoutlyState::clearUndo() {
    undoOriginal_.clear();
    undoSuffix_.clear();
}

bool LayoutlyState::undo(InputContext &context, KeyEvent &event) {
    const Key key = event.key();
    if (!key.states().test(KeyState::Ctrl) || key.states().test(KeyState::Shift) ||
        (key.sym() != FcitxKey_z && key.sym() != FcitxKey_Z))
        return false;

    if (!layoutly_is_undo_enabled() || undoOriginal_.empty() ||
        undoSuffix_.empty() || !buffer_.empty() ||
        !context.capabilityFlags().test(CapabilityFlag::SurroundingText))
        return false;

    const auto &surrounding = context.surroundingText();
    if (!surrounding.isValid() || surrounding.cursor() != surrounding.anchor())
        return false;

    size_t cursorByte = 0;
    if (!byteOffsetForCharacters(surrounding.text(), surrounding.cursor(), cursorByte))
        return false;
    const std::string_view before(surrounding.text().data(), cursorByte);
    if (before.size() < undoSuffix_.size() ||
        before.substr(before.size() - undoSuffix_.size()) != undoSuffix_)
        return false;

    const auto characterCount = static_cast<unsigned int>(
        std::count_if(undoSuffix_.begin(), undoSuffix_.end(), [](unsigned char ch) {
            return (ch & 0xC0) != 0x80;
        }));
    context.deleteSurroundingText(-static_cast<int>(characterCount), characterCount);
    context.commitString(undoOriginal_);
    clearUndo();
    event.filterAndAccept();
    return true;
}

bool LayoutlyState::correctSpellingAtCursor(InputContext &context) {
    if (!context.capabilityFlags().test(CapabilityFlag::SurroundingText))
        return false;
    const auto &surrounding = context.surroundingText();
    if (!surrounding.isValid() || surrounding.cursor() != surrounding.anchor())
        return false;
    size_t cursorByte = 0;
    if (!byteOffsetForCharacters(surrounding.text(), surrounding.cursor(), cursorByte))
        return false;

    const std::string_view before(surrounding.text().data(), cursorByte);
    size_t start = before.size();
    while (start > 0) {
        size_t length = 1;
        while (start > 0 &&
               (static_cast<unsigned char>(before[start - 1]) & 0xC0) == 0x80)
            --start;
        if (start == 0)
            return false;
        uint32_t codepoint = 0;
        if (!utf8CodepointAt(before, start - 1, codepoint, length) ||
            !isWordCodepoint(codepoint))
            break;
        start -= length;
    }
    if (start == before.size())
        return false;
    const std::string word(before.substr(start));

    char first[128] = {};
    char second[128] = {};
    char corrected[1024] = {};
    if (!layoutly_get_dictionary_pair(first, sizeof(first), second, sizeof(second)) ||
        !layoutly_spellcheck_text(word.c_str(), first, second, 1, corrected,
                                  sizeof(corrected)) ||
        word == corrected)
        return false;

    const auto characterCount = static_cast<unsigned int>(
        std::count_if(word.begin(), word.end(), [](unsigned char ch) {
            return (ch & 0xC0) != 0x80;
        }));
    context.deleteSurroundingText(-static_cast<int>(characterCount), characterCount);
    context.commitString(corrected);
    undoOriginal_ = word;
    undoSuffix_ = corrected;
    buffer_.clear();
    return true;
}

bool LayoutlyState::hotkey(InputContext &context, KeyEvent &event) {
    if (event.isRelease())
        return false;
    const Key key = event.key();
    if (key.sym() != FcitxKey_space)
        return false;

    char shortcut[128] = {};
    int action = 0;
    if (!layoutly_get_hotkey(shortcut, sizeof(shortcut), &action))
        return false;
    const auto states = key.states();
    const bool ctrl = states.test(KeyState::Ctrl);
    const bool shift = states.test(KeyState::Shift);
    const bool alt = states.test(KeyState::Alt);
    bool matches = false;
    if (std::string_view(shortcut) == "Ctrl+Shift+Space")
        matches = ctrl && shift && !alt;
    else if (std::string_view(shortcut) == "Ctrl+Alt+Space")
        matches = ctrl && alt && !shift;
    else if (std::string_view(shortcut) == "Alt+Shift+Space")
        matches = alt && shift && !ctrl;
    if (!matches)
        return false;

    clearUndo();
    bool handled = true;
    if (action == 0)
        handled = layoutly_set_spell_autocorrect(
            !layoutly_is_spell_autocorrect_enabled());
    else if (action == 1)
        correctSpellingAtCursor(context);
    else
        handled = false;
    if (handled)
        event.filterAndAccept();
    return handled;
}

bool LayoutlyState::commitWord(InputContext &context, const std::string &delimiter) {
    if (buffer_.empty())
        return true;

    char output[1024] = {};
    if (!layoutly_correct_word(buffer_.c_str(), output, sizeof(output)))
        return false;
    const std::string corrected(output);
    if (corrected != buffer_ && layoutly_is_undo_enabled() &&
        context.capabilityFlags().test(CapabilityFlag::SurroundingText)) {
        undoOriginal_ = buffer_ + delimiter;
        undoSuffix_ = corrected + delimiter;
    } else {
        clearUndo();
    }
    context.commitString(corrected + delimiter);
    buffer_.clear();
    return true;
}

void LayoutlyState::process(InputContext &context, KeyEvent &event) {
    if (event.isRelease())
        return;

    const auto capabilities = context.capabilityFlags();
    if (capabilities.test(CapabilityFlag::Password) ||
        capabilities.test(CapabilityFlag::Sensitive) ||
        capabilities.test(CapabilityFlag::Disable)) {
        discard(context);
        return;
    }

    const Key key = event.key();
    if (undo(context, event))
        return;
    if (hotkey(context, event))
        return;
    if (hasUnsupportedModifier(key)) {
        clearUndo();
        flush(context);
        return;
    }

    if (!layoutly_is_enabled()) {
        clearUndo();
        flush(context);
        return;
    }

    if (key.sym() == FcitxKey_BackSpace) {
        clearUndo();
        if (!buffer_.empty()) {
            size_t start = buffer_.size() - 1;
            while (start > 0 &&
                   (static_cast<unsigned char>(buffer_[start]) & 0xC0) == 0x80)
                --start;
            buffer_.erase(start);
            updatePreedit(context);
            event.filterAndAccept();
        }
        return;
    }

    const uint32_t codepoint = Key::keySymToUnicode(key.sym());
    if ((codepoint >= 0x0410 && codepoint <= 0x044F) ||
        codepoint == 0x0401 || codepoint == 0x0451 ||
        (codepoint >= 'a' && codepoint <= 'z') ||
        (codepoint >= 'A' && codepoint <= 'Z')) {
        clearUndo();
        const std::string character = Key::keySymToUTF8(key.sym());
        if (buffer_.size() + character.size() > 256)
            flush(context);
        buffer_ += character;
        updatePreedit(context);
        event.filterAndAccept();
        return;
    }

    if (!buffer_.empty() && codepoint != 0) {
        if (!commitWord(context, Key::keySymToUTF8(key.sym())))
            return;
        context.inputPanel().setClientPreedit(Text());
        context.updatePreedit();
        event.filterAndAccept();
    } else if (!buffer_.empty()) {
        flush(context);
    }
}

LayoutlyEngine::LayoutlyEngine(Instance *instance)
    : instance_(instance),
      stateFactory_([](InputContext &) { return new LayoutlyState(); }) {
    instance_->inputContextManager().registerProperty("layoutlyState", &stateFactory_);
}

void LayoutlyEngine::keyEvent(const InputMethodEntry &, KeyEvent &event) {
    if (auto *context = event.inputContext()) {
        if (auto *state = context->propertyFor(&stateFactory_))
            state->process(*context, event);
    }
}

void LayoutlyEngine::activate(const InputMethodEntry &, InputContextEvent &event) {
    if (auto *context = event.inputContext()) {
        if (auto *state = context->propertyFor(&stateFactory_))
            state->flush(*context);
        if (auto *state = context->propertyFor(&stateFactory_))
            state->clearUndo();
    }
}

void LayoutlyEngine::deactivate(const InputMethodEntry &, InputContextEvent &event) {
    if (auto *context = event.inputContext()) {
        if (auto *state = context->propertyFor(&stateFactory_))
            state->flush(*context);
        if (auto *state = context->propertyFor(&stateFactory_))
            state->clearUndo();
    }
}

void LayoutlyEngine::reset(const InputMethodEntry &, InputContextEvent &event) {
    if (auto *context = event.inputContext()) {
        if (auto *state = context->propertyFor(&stateFactory_))
            state->flush(*context);
        if (auto *state = context->propertyFor(&stateFactory_))
            state->clearUndo();
    }
}

}

FCITX_ADDON_FACTORY(fcitx::LayoutlyFactory)
