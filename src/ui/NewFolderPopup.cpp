#include "NewFolderPopup.hpp"

#include "../Journal.hpp"

#include <string>
#include <utility>

using namespace geode::prelude;

namespace dpj {

NewFolderPopup* NewFolderPopup::create(
    geode::Function<bool(std::string const&, bool)> onConfirm,
    std::string const& parentName
) {
    auto* ret = new NewFolderPopup();
    if (ret->init(std::move(onConfirm), parentName)) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool NewFolderPopup::init(
    geode::Function<bool(std::string const&, bool)> onConfirm,
    std::string const& parentName
) {
    if (!Popup::init(330.f, 190.f, "GJ_square01.png")) return false;

    bool isSubfolder = !parentName.empty();
    this->setTitle(isSubfolder ? "New Subfolder" : "New Folder");

    m_onConfirm = std::move(onConfirm);

    // Rounded dark card behind the folder-name input.
    if (auto* card = CCScale9Sprite::create("square02b_001.png")) {
        card->setContentSize({290.f, 70.f});
        card->setAnchorPoint({0.f, 0.f});
        card->setPosition({20.f, 82.f});
        card->setColor({0, 0, 0});
        card->setOpacity(75);
        m_mainLayer->addChild(card, 1);
    }

    std::string infoText = isSubfolder
        ? ("Folder name (inside " + parentName + "):")
        : std::string("Folder name:");
    auto* info = Label::create(infoText, "bigFont.fnt");
    if (info) {
        info->setScale(0.32f);
        info->setColor({255, 224, 130});
        info->setAnchorPoint({0.f, 0.5f});
        info->setPosition({32.f, 140.f});
        info->setLimitLabelWidth(266.f, 0.32f, 0.22f);
        m_mainLayer->addChild(info, 2);
    }

    m_input = TextInput::create(266.f, "e.g. Bloodbath", "bigFont.fnt");
    if (m_input) {
        m_input->setPosition({165.f, 111.f});
        m_input->setMaxCharCount(32);
        m_input->setEnterCallback([this](std::string const&) {
            this->tryConfirm(false);
        });
        m_mainLayer->addChild(m_input, 2);
    }

    auto* hint = Label::create(std::string("Create only or also save the current session:"), "bigFont.fnt");
    if (hint) {
        hint->setScale(0.28f);
        hint->setColor({190, 196, 214});
        hint->setPosition({165.f, 68.f});
        m_mainLayer->addChild(hint);
    }

    m_error = Label::create(std::string(""), "bigFont.fnt");
    if (m_error) {
        m_error->setScale(0.30f);
        m_error->setColor({255, 90, 90});
        m_error->setPosition({165.f, 53.f});
        m_mainLayer->addChild(m_error);
    }

    auto makeButton = [this](char const* text, char const* bg, float x, cocos2d::SEL_MenuHandler callback, int tag) {
        auto* spr = ButtonSprite::create(text, "bigFont.fnt", bg, 0.55f);
        auto* item = CCMenuItemSpriteExtra::create(spr, this, callback);
        item->setPosition({x, 27.f});
        item->setTag(tag);
        m_buttonMenu->addChild(item, 2);
    };

    makeButton("Create", "GJ_button_04.png", 80.f, menu_selector(NewFolderPopup::onConfirmClick), 0);
    makeButton("Create + Save", "GJ_button_01.png", 216.f, menu_selector(NewFolderPopup::onConfirmClick), 1);

    this->scheduleOnce(schedule_selector(NewFolderPopup::focusInput), 0.1f);
    return true;
}

void NewFolderPopup::focusInput(float) {
    if (m_input) {
        m_input->focus();
    }
}

void NewFolderPopup::onConfirmClick(CCObject* sender) {
    auto* item = typeinfo_cast<CCMenuItem*>(sender);
    bool saveSession = item && item->getTag() == 1;
    this->tryConfirm(saveSession);
}

void NewFolderPopup::tryConfirm(bool saveSession) {
    std::string name = m_input ? trimText(m_input->getString()) : std::string();

    if (name.empty()) {
        if (m_error) m_error->setString("Enter a folder name.");
        return;
    }
    if (name.size() > 32) {
        name = name.substr(0, 32);
    }

    if (m_onConfirm && !m_onConfirm(name, saveSession)) {
        if (m_error) m_error->setString("Invalid name or folder already exists.");
        return;
    }

    this->onClose(nullptr);
}

} // namespace dpj
