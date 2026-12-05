#include "AppDelegate.h"

#include "AssetPaths.h"
#include "ClientScene.h"
#include "platform/mobile_stubs.h"

#include "CCDirector.h"
#include "CCFileUtils.h"
#include "layers_scenes_transitions_nodes/CCScene.h"
#include "CCEGLView.h"

#include <vector>

using namespace cocos2d;

bool AppDelegate::applicationDidFinishLaunching() {
    CCEGLView* view = CCEGLView::sharedOpenGLView();
    if (view == nullptr) {
        return false;
    }
    view->setFrameSize(960.0f, 540.0f);

    CCDirector* director = CCDirector::sharedDirector();
    director->setOpenGLView(view);
    view->setDesignResolutionSize(960.0f, 540.0f, kResolutionShowAll);
    director->setDisplayStats(false);
    director->setAnimationInterval(1.0 / 60.0);

    CCFileUtils* fileUtils = CCFileUtils::sharedFileUtils();
    std::vector<std::string> paths = gd::client::makeCocosSearchPaths();
    const std::vector<std::string>& defaults = fileUtils->getSearchPaths();
    paths.insert(paths.end(), defaults.begin(), defaults.end());
    fileUtils->setSearchPaths(paths);

    // Mobile-only login, ads, analytics, purchases, and encrypted-save services
    // remain safe local no-ops; no Android/JNI ABI is exposed by this target.
    gd::platform::MobileStubs::onGameLaunch();

    CCScene* scene = CCScene::create();
    gd::client::ClientSceneLayer* layer = gd::client::ClientSceneLayer::create();
    if (scene == nullptr || layer == nullptr) {
        return false;
    }
    scene->addChild(layer);

    director->runWithScene(scene);
    return true;
}

void AppDelegate::applicationDidEnterBackground() {
    gd::platform::MobileStubs::onNativePause();
    CCDirector::sharedDirector()->stopAnimation();
}

void AppDelegate::applicationWillEnterForeground() {
    gd::platform::MobileStubs::onNativeResume();
    CCDirector::sharedDirector()->startAnimation();
    if (gd::platform::MobileStubs::shouldResumeSound()) {
        gd::platform::MobileStubs::resumeSound();
    }
}
