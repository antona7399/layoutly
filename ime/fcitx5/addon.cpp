#include "addon.h"

#include "c_api.h"

#include <fcitx-utils/key.h>
#include <fcitx/text.h>

namespace fcitx {
namespace {

bool hasUnsupportedModifier(const Key &key) {
    const auto states = key.states();
    return states.test(KeyState::Ctrl) || states.test(KeyState::Alt) ||
           states.test(KeyState::Super) || states.test(KeyState::Meta);
}

}

void LayoutlyState::updatePreedit(InputContext &context) {
    Text text(buffer_, TextFormatFlag::Underline);
    context.inputPanel().setClientPreedit(text);
    context.updatePreedit();
}

void LayoutlyState::flush(InputContext &context) {
    if (!buffer_.empty()) {
        context.commitString(buffer_);
        buffer_.clear();
    }
    context.inputPanel().setClientPreedit(Text());
    context.updatePreedit();
}

void LayoutlyState::discard(InputContext &context) {
    buffer_.clear();
    context.inputPanel().setClientPreedit(Text());
    context.updatePreedit();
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
    if (hasUnsupportedModifier(key)) {
        flush(context);
        return;
    }

    if (!layoutly_is_enabled()) {
        flush(context);
        return;
    }

    if (key.sym() == FcitxKey_BackSpace) {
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
        const std::string character = Key::keySymToUTF8(key.sym());
        if (buffer_.size() + character.size() > 256)
            flush(context);
        buffer_ += character;
        updatePreedit(context);
        event.filterAndAccept();
        return;
    }

    if (!buffer_.empty() && codepoint != 0) {
        char output[1024] = {};
        if (!layoutly_correct_word(buffer_.c_str(), output, sizeof(output)))
            return;
        context.commitString(std::string(output) + Key::keySymToUTF8(key.sym()));
        buffer_.clear();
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
    }
}

void LayoutlyEngine::deactivate(const InputMethodEntry &, InputContextEvent &event) {
    if (auto *context = event.inputContext()) {
        if (auto *state = context->propertyFor(&stateFactory_))
            state->flush(*context);
    }
}

void LayoutlyEngine::reset(const InputMethodEntry &, InputContextEvent &event) {
    if (auto *context = event.inputContext()) {
        if (auto *state = context->propertyFor(&stateFactory_))
            state->flush(*context);
    }
}

}

FCITX_ADDON_FACTORY(fcitx::LayoutlyFactory)
