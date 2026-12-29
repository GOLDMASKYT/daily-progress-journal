#include "MoveFolderPopup.hpp"

#include <algorithm>
#include <string>
#include <utility>

#include <fmt/format.h>

#include <Geode/ui/NineSlice.hpp>
#include <Geode/ui/ScrollLayer.hpp>

using namespace geode::prelude;

namespace dpj {
namespace {

constexpr float kListWidth = 320.f;
constexpr float kListHeight = 148.f;
constexpr float kRowWidth = 308.f;
constexpr float kRowHeight = 30.f;
constexpr float kRowGap = 4.f;
constexpr float kRowX = 6.f;

void addMoveCard(
    CCNode* parent,
    std::string const& id,
    float x,
    float y,
    float width,
    float height,
    ccColor3B color,
    GLubyte opacity,
    int zOrder = 0
) {
    if (auto* card = NineSlice::create("square02b_001.png")) {
        card->setID(id);
        card->setContentSize({width, height});
        card->setAnchorPoint({0.f, 0.f});
        card->setPosition({x, y});
        card->setColor(color);
        card->setOpacity(opacity);
        parent->addChild(card, zOrder);
    }
}

Label* addMoveLabel(
    CCNode* parent,
    std::string const& id,
    std::string const& text,
    float scale,
    ccColor3B color,
    CCPoint position,
    CCPoint anchor = {0.5f, 0.5f}
) {
    auto* label = Label::create(text, "bigFont.fnt");
    if (!label) return nullptr;
    label->setID(id);
    label->setScale(scale);
    label->setColor(color);
    label->setAnchorPoint(anchor);
    label->setPosition(position);
    parent->addChild(label);
    return label;
}

std::string truncateMoveText(std::string const& text, size_t maxLength) {
    if (text.size() <= maxLength) return text;
    if (maxLength <= 3) return text.substr(0, maxLength);
    return text.substr(0, maxLength - 3) + "...";
}

}

MoveFolderPopup* MoveFolderPopup::create(
    std::string const& folderName,
    std::vector<MoveFolderOption> options,
    geode::Function<void(std::string const&)> onSelect
) {
    auto* ret = new MoveFolderPopup();
    if (ret->init(folderName, std::move(options), std::move(onSelect))) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool MoveFolderPopup::init(
    std::string const& folderName,
    std::vector<MoveFolderOption> options,
    geode::Function<void(std::string const&)> onSelect
) {
    if (!Popup::init(360.f, 250.f, "GJ_square01.png")) return false;
    this->setID("move-folder-popup"_spr);
    this->setTitle("Move Folder");

    m_moveOptions = std::move(options);
    m_onSelect = std::move(onSelect);

    auto* subtitle = addMoveLabel(
        m_mainLayer,
        "subtitle"_spr,
        fmt::format("Move '{}' to:", truncateMoveText(folderName, 22)),
        0.32f,
        {240, 242, 250},
        {180.f, 203.f}
    );
    if (subtitle) {
        subtitle->setLimitLabelWidth(330.f, 0.32f, 0.22f);
    }

    addMoveCard(m_mainLayer, "list-card"_spr, 20.f, 44.f, kListWidth, kListHeight, {0, 0, 0}, 75, 0);

    if (m_moveOptions.empty()) {
        addMoveLabel(m_mainLayer, "empty-label"_spr, "No folders available.", 0.34f, {230, 234, 246}, {180.f, 118.f});
    } else {
        auto* scroll = ScrollLayer::create({kListWidth, kListHeight});
        scroll->setID("destination-scroll"_spr);
        scroll->setPosition({180.f, 118.f});
        m_mainLayer->addChild(scroll, 2);

        size_t count = m_moveOptions.size();
        float total = static_cast<float>(count) * kRowHeight + (count > 1 ? static_cast<float>(count - 1) * kRowGap : 0.f);
        float contentHeight = std::max(kListHeight, total);
        auto* content = scroll->m_contentLayer;
        content->setContentSize({kListWidth, contentHeight});
        content->setID("destination-content"_spr);

        auto* rowMenu = CCMenu::create();
        rowMenu->setID("destination-menu"_spr);
        rowMenu->setPosition({0.f, 0.f});
        rowMenu->setContentSize({kListWidth, contentHeight});
        rowMenu->setZOrder(5);

        for (size_t pos = 0; pos < count; ++pos) {
            auto const& option = m_moveOptions[pos];
            float rowBottom = contentHeight - static_cast<float>(pos) * (kRowHeight + kRowGap) - kRowHeight;
            float rowCenterY = rowBottom + kRowHeight * 0.5f;
            bool isRoot = option.id.empty();

            addMoveCard(
                content,
                fmt::format("{}-{}", "row-card"_spr, pos),
                kRowX,
                rowBottom,
                kRowWidth,
                kRowHeight,
                isRoot ? ccColor3B{22, 52, 38} : ccColor3B{26, 32, 52},
                230,
                0
            );

            if (auto* stripe = CCLayerColor::create({255, 214, 100, 220}, 3.f, kRowHeight - 6.f)) {
                stripe->setID(fmt::format("{}-{}", "row-stripe"_spr, pos));
                stripe->setPosition({kRowX + 2.f, rowBottom + 3.f});
                content->addChild(stripe, 1);
            }

            auto* label = addMoveLabel(
                content,
                fmt::format("{}-{}", "row-label"_spr, pos),
                truncateMoveText(option.label, 26),
                0.32f,
                isRoot ? ccColor3B{140, 255, 170} : ccColor3B{255, 240, 200},
                {kRowX + 12.f, rowCenterY},
                {0.f, 0.5f}
            );
            if (label) {
                float maxLabelW = option.path.empty() ? (kRowWidth - 24.f) : 175.f;
                label->setLimitLabelWidth(maxLabelW, 0.32f, 0.20f);
            }

            if (!option.path.empty()) {
                auto* pathLabel = addMoveLabel(
                    content,
                    fmt::format("{}-{}", "row-path"_spr, pos),
                    truncateMoveText(option.path, 22),
                    0.24f,
                    {170, 180, 205},
                    {kRowX + kRowWidth - 10.f, rowCenterY},
                    {1.f, 0.5f}
                );
                if (pathLabel) {
                    pathLabel->setLimitLabelWidth(112.f, 0.24f, 0.16f);
                }
            }

            auto* hit = CCNode::create();
            hit->setID(fmt::format("{}-{}", "destination-hit"_spr, pos));
            hit->setContentSize({kRowWidth, kRowHeight});
            auto* item = CCMenuItemExt::createSpriteExtra(hit, [this, destination = option.id](CCMenuItemSpriteExtra*) {
                if (m_onSelect) m_onSelect(destination);
                this->onClose(nullptr);
            });
            item->setID(fmt::format("{}-{}", "destination-button"_spr, pos));
            item->setPosition({kRowX + kRowWidth * 0.5f, rowCenterY});
            rowMenu->addChild(item, 1);
        }

        content->addChild(rowMenu, 5);
        scroll->scrollToTop();
    }

    if (auto* cancelSpr = ButtonSprite::create("Cancel", "bigFont.fnt", "GJ_button_04.png", 0.5f)) {
        cancelSpr->setID("cancel-button-sprite"_spr);
        auto* cancelItem = CCMenuItemExt::createSpriteExtra(cancelSpr, [this](CCMenuItemSpriteExtra*) {
            this->onClose(nullptr);
        });
        cancelItem->setID("cancel-button"_spr);
        cancelItem->setPosition({180.f, 24.f});
        m_buttonMenu->addChild(cancelItem, 2);
    }

    return true;
}

}
