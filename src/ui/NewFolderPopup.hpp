#pragma once

#include <Geode/Geode.hpp>
#include <Geode/ui/TextInput.hpp>

#include <string>

namespace dpj {

class NewFolderPopup : public geode::Popup {
public:
    static NewFolderPopup* create(
        geode::Function<bool(std::string const&, bool)> onConfirm,
        std::string const& parentName = ""
    );

private:
    bool init(
        geode::Function<bool(std::string const&, bool)> onConfirm,
        std::string const& parentName
    );
    void focusInput(float);
    void tryConfirm(bool saveSession);

    geode::TextInput* m_input = nullptr;
    geode::Label* m_error = nullptr;
    geode::Function<bool(std::string const&, bool)> m_onConfirm;
};

}
