#pragma once

#include "CCApplication.h"

class AppDelegate final : public cocos2d::CCApplication {
public:
    AppDelegate() = default;
    ~AppDelegate() override = default;

    bool applicationDidFinishLaunching() override;
    void applicationDidEnterBackground() override;
    void applicationWillEnterForeground() override;
};
