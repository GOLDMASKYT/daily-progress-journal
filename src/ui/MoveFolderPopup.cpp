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

void addMoveCard(
    CCNode* parent,
    float x,
    float y,
    float width,
    float height,
    ccColor3B color,
    GLubyte opacity,
    int zOrder = 0
) {
    if (auto* card = NineSlice::create("square02b_001.png")) {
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
    std::string const& text,
    float scale,
    ccColor3B color,
    CCPoint position,
    CCPoint anchor = {0.5f, 0.5f}
) {
    auto* label = Label::create(text, "bigFont.fnt");
    if (!label) return nullptr;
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

} // namespace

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
    this->setTitle("Move Folder");

    m_moveOptions = std::move(options);
    m_onSelect = std::move(onSelect);

    auto* subtitle = addMoveLabel(
        m_mainLayer,
        fmt::format("Move '{}' to:", truncateMoveText(folderName, 22)),
        0.32f,
        {240, 242, 250},
        {180.f, 203.f}
    );
    if (subtitle) {
        subtitle->setLimitLabelWidth(330.f, 0.32f, 0.22f);
    }

    constexpr float kListW = 320.f;
    constexpr float kListH = 148.f;

    addMoveCard(m_mainLayer, 20.f, 44.f, kListW, kListH, {0, 0, 0}, 75, 0);

    if (m_moveOptions.empty()) {
        addMoveLabel(m_mainLayer, "No folders available.", 0.34f, {230, 234, 246}, {180.f, 118.f});
    } else {
        const float rowW = 308.f;
        const float rowH = 30.f;
        const float gap = 4.f;
        const float rowX = 6.f;

        auto* scroll = ScrollLayer::create({kListW, kListH});
        scroll->setPosition({180.f, 118.f});
        m_mainLayer->addChild(scroll, 2);

        size_t count = m_moveOptions.size();
        float total = count * rowH + (count > 1 ? (count - 1) * gap : 0.f);
        float contentH = std::max(kListH, total);
        scroll->m_contentLayer->setContentSize({kListW, contentH});

        auto* rowMenu = CCMenu::create();
        rowMenu->setPosition({0.f, 0.f});
        rowMenu->setContentSize({kListW, contentH});
        rowMenu->setZOrder(5);

        for (size_t pos = 0; pos < count; ++pos) {
            auto const& option = m_moveOptions[pos];
            float rowBottom = contentH - static_cast<float>(pos) * (rowH + gap) - rowH;
            float rowCenterY = rowBottom + rowH * 0.5f;
            bool isRoot = option.id.empty();

            addMoveCard(
                scroll->m_contentLayer,
                rowX,
                rowBottom,
                rowW,
                rowH,
                isRoot ? ccColor3B{22, 52, 38} : ccColor3B{26, 32, 52},
                230,
                0
            );

            if (auto* stripe = CCLayerColor::create({255, 214, 100, 220}, 3.f, rowH - 6.f)) {
                stripe->setPosition({rowX + 2.f, rowBottom + 3.f});
                scroll->m_contentLayer->addChild(stripe, 1);
            }

            auto* label = addMoveLabel(
                scroll->m_contentLayer,
                truncateMoveText(option.label, 26),
                0.32f,
                isRoot ? ccColor3B{140, 255, 170} : ccColor3B{255, 240, 200},
                {rowX + 12.f, rowCenterY},
                {0.f, 0.5f}
            );
            if (label) {
                float maxLabelW = option.path.empty() ? (rowW - 24.f) : 175.f;
                label->setLimitLabelWidth(maxLabelW, 0.32f, 0.20f);
            }

            if (!option.path.empty()) {
                auto* pathLabel = addMoveLabel(
                    scroll->m_contentLayer,
                    truncateMoveText(option.path, 22),
                    0.24f,
                    {170, 180, 205},
                    {rowX + rowW - 10.f, rowCenterY},
                    {1.f, 0.5f}
                );
                if (pathLabel) {
                    pathLabel->setLimitLabelWidth(112.f, 0.24f, 0.16f);
                }
            }

            auto* hit = CCNode::create();
            hit->setContentSize({rowW, rowH});
            auto* item = CCMenuItemSpriteExtra::create(hit, this, menu_selector(MoveFolderPopup::onPick));
            item->setTag(static_cast<int>(pos));
            item->setPosition({rowX + rowW * 0.5f, rowCenterY});
            rowMenu->addChild(item, 1);
        }

        scroll->m_contentLayer->addChild(rowMenu, 5);
        scroll->scrollToTop();
    }

    if (auto* cancelSpr = ButtonSprite::create("Cancel", "bigFont.fnt", "GJ_button_04.png", 0.5f)) {
        auto* cancelItem = CCMenuItemSpriteExtra::create(
            cancelSpr, this, menu_selector(MoveFolderPopup::onCancelClick)
        );
        cancelItem->setPosition({180.f, 24.f});
        m_buttonMenu->addChild(cancelItem, 2);
    }

    return true;
}

void MoveFolderPopup::onPick(CCObject* sender) {
    auto* item = typeinfo_cast<CCMenuItem*>(sender);
    if (!item) return;
    int index = item->getTag();
    if (index < 0 || index >= static_cast<int>(m_moveOptions.size())) return;

    std::string destinationId = m_moveOptions[index].id;
    if (m_onSelect) {
        m_onSelect(destinationId);
    }
    this->onClose(nullptr);
}

void MoveFolderPopup::onCancelClick(CCObject*) {
    this->onClose(nullptr);
}

} // namespace dpj
