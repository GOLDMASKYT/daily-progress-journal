#pragma once

#include <Geode/Geode.hpp>

#include <string>
#include <vector>

namespace dpj {

struct MoveFolderOption {
    std::string id;    // empty = Main Root (Top Level)
    std::string label; // primary label shown in the list
    std::string path;  // optional parent path for nested destinations
};

class MoveFolderPopup : public geode::Popup {
protected:
    std::vector<MoveFolderOption> m_moveOptions;
    geode::Function<void(std::string const&)> m_onSelect;

    bool init(
        std::string const& folderName,
        std::vector<MoveFolderOption> options,
        geode::Function<void(std::string const&)> onSelect
    );
    void onPick(CCObject* sender);
    void onCancelClick(CCObject* sender);

public:
    static MoveFolderPopup* create(
        std::string const& folderName,
        std::vector<MoveFolderOption> options,
        geode::Function<void(std::string const&)> onSelect
    );
};

} // namespace dpj
