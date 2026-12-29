#pragma once

#include <Geode/Geode.hpp>

#include <string>

namespace dpj {

class NewFolderPopup : public geode::Popup {
protected:
    geode::TextInput* m_input = nullptr;
    geode::Label* m_error = nullptr;
    geode::Function<bool(std::string const&, bool)> m_onConfirm;

    bool init(
        geode::Function<bool(std::string const&, bool)> onConfirm,
        std::string const& parentName
    );
    void focusInput(float);
    void onConfirmClick(CCObject* sender);
    void tryConfirm(bool saveSession);

public:
    static NewFolderPopup* create(
        geode::Function<bool(std::string const&, bool)> onConfirm,
        std::string const& parentName = ""
    );
};

} // namespace dpj
