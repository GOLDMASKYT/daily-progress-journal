#pragma once

#include <Geode/Geode.hpp>

#include <string>
#include <vector>

namespace dpj {

struct MoveFolderOption {
    std::string id;
    std::string label;
    std::string path;
};

class MoveFolderPopup : public geode::Popup {
public:
    static MoveFolderPopup* create(
        std::string const& folderName,
        std::vector<MoveFolderOption> options,
        geode::Function<void(std::string const&)> onSelect
    );

private:
    bool init(
        std::string const& folderName,
        std::vector<MoveFolderOption> options,
        geode::Function<void(std::string const&)> onSelect
    );

    std::vector<MoveFolderOption> m_moveOptions;
    geode::Function<void(std::string const&)> m_onSelect;
};

}
