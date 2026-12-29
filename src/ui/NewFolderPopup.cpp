#include "NewFolderPopup.hpp"

#include "../Journal.hpp"

#include <string>
#include <utility>

using namespace geode::prelude;

namespace dpj {
namespace {
constexpr float kInputWidth = 266.f;
constexpr float kInputCenterX = 165.f;
}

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
    this->setID("new-folder-popup"_spr);

    bool isSubfolder = !parentName.empty();
    this->setTitle(isSubfolder ? "New Subfolder" : "New Folder");

    m_onConfirm = std::move(onConfirm);

    if (auto* card = CCScale9Sprite::create("square02b_001.png")) {
        card->setID("input-card"_spr);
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
        info->setID("info-label"_spr);
        info->setScale(0.32f);
        info->setColor({255, 224, 130});
        info->setAnchorPoint({0.f, 0.5f});
        info->setPosition({32.f, 140.f});
        info->setLimitLabelWidth(266.f, 0.32f, 0.22f);
        m_mainLayer->addChild(info, 2);
    }

    m_input = TextInput::create(kInputWidth, "e.g. Bloodbath", "bigFont.fnt");
    if (m_input) {
        m_input->setID("name-input"_spr);
        m_input->setPosition({kInputCenterX, 111.f});
        m_input->setMaxCharCount(32);
        m_input->setEnterCallback([this](std::string const&) {
            this->tryConfirm(false);
        });
        m_mainLayer->addChild(m_input, 2);
    }

    auto* hint = Label::create(std::string("Create only or also save the current session:"), "bigFont.fnt");
    if (hint) {
        hint->setID("hint-label"_spr);
        hint->setScale(0.28f);
        hint->setColor({190, 196, 214});
        hint->setPosition({kInputCenterX, 68.f});
        m_mainLayer->addChild(hint);
    }

    m_error = Label::create(std::string(""), "bigFont.fnt");
    if (m_error) {
        m_error->setID("error-label"_spr);
        m_error->setScale(0.30f);
        m_error->setColor({255, 90, 90});
        m_error->setPosition({kInputCenterX, 53.f});
        m_mainLayer->addChild(m_error);
    }

    auto addButton = [this](char const* text, char const* background, float x, bool saveSession, std::string const& id) {
        auto* sprite = ButtonSprite::create(text, "bigFont.fnt", background, 0.55f);
        sprite->setID(id + "-sprite");
        auto* item = CCMenuItemExt::createSpriteExtra(sprite, [this, saveSession](CCMenuItemSpriteExtra*) {
            this->tryConfirm(saveSession);
        });
        item->setID(id);
        item->setPosition({x, 27.f});
        m_buttonMenu->addChild(item, 2);
    };

    addButton("Create", "GJ_button_04.png", 80.f, false, "create-button"_spr);
    addButton("Create + Save", "GJ_button_01.png", 216.f, true, "create-save-button"_spr);

    this->scheduleOnce(schedule_selector(NewFolderPopup::focusInput), 0.1f);
    return true;
}

void NewFolderPopup::focusInput(float) {
    if (m_input) {
        m_input->focus();
    }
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

}
