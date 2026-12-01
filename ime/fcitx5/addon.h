#pragma once

#include <fcitx/addonfactory.h>
#include <fcitx/addonmanager.h>
#include <fcitx/inputcontext.h>
#include <fcitx/inputcontextproperty.h>
#include <fcitx/inputmethodengine.h>
#include <fcitx/inputpanel.h>
#include <fcitx/instance.h>

#include <string>

namespace fcitx {

class LayoutlyState : public InputContextProperty {
public:
    void process(InputContext &context, KeyEvent &event);
    void flush(InputContext &context);
    void discard(InputContext &context);
    void clearUndo();
    bool undo(InputContext &context, KeyEvent &event);

private:
    bool hotkey(InputContext &context, KeyEvent &event);
    bool correctSpellingAtCursor(InputContext &context);
    void updatePreedit(InputContext &context);
    bool commitWord(InputContext &context, const std::string &delimiter);
    std::string buffer_;
    std::string undoOriginal_;
    std::string undoSuffix_;
};

class LayoutlyEngine : public InputMethodEngineV3 {
public:
    explicit LayoutlyEngine(Instance *instance);

    void keyEvent(const InputMethodEntry &entry, KeyEvent &event) override;
    void activate(const InputMethodEntry &entry, InputContextEvent &event) override;
    void deactivate(const InputMethodEntry &entry, InputContextEvent &event) override;
    void reset(const InputMethodEntry &entry, InputContextEvent &event) override;

private:
    Instance *instance_;
    FactoryFor<LayoutlyState> stateFactory_;
};

class LayoutlyFactory : public AddonFactory {
public:
    AddonInstance *create(AddonManager *manager) override {
        return new LayoutlyEngine(manager->instance());
    }
};

}
