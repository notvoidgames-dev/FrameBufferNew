#pragma once

#include <Geode/ui/Popup.hpp>

namespace cocos2d { class CCLabelBMFont; }
class PlayLayer;

// Uses the safely tracked 2.2091 PlayLayer pointer; PlayLayer::get() is unsafe here.
PlayLayer* getFrameBufferPlayLayer();

class FrameBufferPopup : public geode::Popup {
protected:
    cocos2d::CCLabelBMFont* m_bufferValue = nullptr;
    cocos2d::CCLabelBMFont* m_maximumValue = nullptr;
    cocos2d::CCLabelBMFont* m_jumpValue = nullptr;
    cocos2d::CCLabelBMFont* m_holdValue = nullptr;
    cocos2d::CCLabelBMFont* m_bufferState = nullptr;
    cocos2d::CCLabelBMFont* m_releaseState = nullptr;
    cocos2d::CCLabelBMFont* m_loggingState = nullptr;
    cocos2d::CCLabelBMFont* m_hudState = nullptr;
    cocos2d::CCLabelBMFont* m_selfCheckState = nullptr;
    cocos2d::CCLabelBMFont* m_mobileControlsState = nullptr;
    float m_uiScale = 1.f;

    ~FrameBufferPopup() override;
    bool init() override;
    void onAction(cocos2d::CCObject* sender);
    void refreshValues();
    void addActionButton(cocos2d::CCMenu* menu, char const* text, int tag, cocos2d::CCPoint position);

public:
    static FrameBufferPopup* create();
    static void toggle();
    void onClose(cocos2d::CCObject* sender) override;
};
