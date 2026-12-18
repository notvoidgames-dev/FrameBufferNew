#pragma once

#include <Geode/ui/Popup.hpp>

class CCLabelBMFont;

class FrameBufferPopup : public geode::Popup {
protected:
    CCLabelBMFont* m_bufferValue = nullptr;
    CCLabelBMFont* m_maximumValue = nullptr;
    CCLabelBMFont* m_jumpValue = nullptr;
    CCLabelBMFont* m_holdValue = nullptr;
    CCLabelBMFont* m_bufferState = nullptr;
    CCLabelBMFont* m_releaseState = nullptr;
    CCLabelBMFont* m_hudState = nullptr;
    CCLabelBMFont* m_selfCheckState = nullptr;

    ~FrameBufferPopup() override;
    bool init() override;
    void pauseDirectorForMenu();
    void onAction(cocos2d::CCObject* sender);
    void refreshValues();
    void addActionButton(cocos2d::CCMenu* menu, char const* text, int tag, cocos2d::CCPoint position);

public:
    static FrameBufferPopup* create();
    static void toggle();
    void onClose(cocos2d::CCObject* sender) override;
};
