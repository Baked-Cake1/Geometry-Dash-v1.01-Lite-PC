#include "ClientScene.h"

#include "CCDirector.h"
#include "CCFileUtils.h"
#include "sprite_nodes/CCSprite.h"
#include "sprite_nodes/CCSpriteFrameCache.h"
#include "label_nodes/CCLabelBMFont.h"
#include "label_nodes/CCLabelTTF.h"
#include "SimpleAudioEngine.h"

#include <algorithm>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#ifdef _WIN32
#include "platform/win32/CCEGLView.h"
#include <windows.h>
#endif

using namespace cocos2d;

namespace gd::client {
namespace {
ClientSceneLayer* g_activeLayer = nullptr;

bool hasAsset(const char* filename) {
    return filename != nullptr && CCFileUtils::sharedFileUtils()->isFileExist(filename);
}

#ifdef _WIN32
LRESULT clientWindowProc(UINT message, WPARAM wParam, LPARAM lParam, BOOL* processed) {
    if (processed == nullptr) {
        return 0;
    }
    if (message == WM_KEYDOWN || message == WM_KEYUP) {
        const bool down = message == WM_KEYDOWN;
        const bool firstDown = down && (static_cast<unsigned long long>(lParam) & (1ull << 30)) == 0;
        if ((wParam == VK_SPACE || wParam == VK_UP) && g_activeLayer != nullptr) {
            if (firstDown || !down) {
                g_activeLayer->setJumpPressed(down);
            }
            *processed = TRUE;
            return 0;
        }
        if (firstDown && wParam == 'R' && g_activeLayer != nullptr) {
            g_activeLayer->requestRetry();
            *processed = TRUE;
            return 0;
        }
        if (firstDown && g_activeLayer != nullptr && wParam >= '0' && wParam <= '9') {
            const int level_number = wParam == '0' ? 10 : static_cast<int>(wParam - '0');
            if (g_activeLayer->selectLevel(level_number)) {
                *processed = TRUE;
                return 0;
            }
        }
    }
    return 0;
}
#endif

void loadAvailableAtlases() {
    // Prefer one resolution variant per atlas. Missing extracted assets are
    // simply skipped; the scene has colored-node fallbacks for its demo objects.
    constexpr const char* atlasVariants[][4] = {
        {"GJ_GameSheet.plist", "GJ_GameSheet.png", "GJ_GameSheet-hd.plist", "GJ_GameSheet-hd.png"},
        {"GJ_LaunchSheet.plist", "GJ_LaunchSheet.png", "GJ_LaunchSheet-hd.plist", "GJ_LaunchSheet-hd.png"},
        {"GJ_popup.plist", "GJ_popup.png", "GJ_popup-hd.plist", "GJ_popup-hd.png"},
        {"CCControlColourPickerSpriteSheet.plist", "CCControlColourPickerSpriteSheet.png",
         "CCControlColourPickerSpriteSheet-hd.plist", "CCControlColourPickerSpriteSheet-hd.png"}};
    CCSpriteFrameCache* cache = CCSpriteFrameCache::sharedSpriteFrameCache();
    for (const auto& variants : atlasVariants) {
        const char* selectedPlist = nullptr;
        if (hasAsset(variants[2]) && hasAsset(variants[3])) {
            selectedPlist = variants[2];
        } else if (hasAsset(variants[0]) && hasAsset(variants[1])) {
            selectedPlist = variants[0];
        }
        if (selectedPlist != nullptr) {
            cache->addSpriteFramesWithFile(selectedPlist);
        }
    }
}

bool startOptionalAudio(const std::string& requestedTrack) {
    const bool requestAvailable = !requestedTrack.empty() && hasAsset(requestedTrack.c_str());
    const auto selection = gd::core::selectAudioTrack(
        requestedTrack, requestAvailable, hasAsset("menuLoop.mp3"));
    if (auto* audio = CocosDenshion::SimpleAudioEngine::sharedEngine()) {
        if (selection.status == gd::core::AudioSelectionStatus::Silent) {
            audio->stopBackgroundMusic();
        } else {
            const std::string filename(selection.filename);
            audio->playBackgroundMusic(filename.c_str(), true);
        }
    }
    return selection.status == gd::core::AudioSelectionStatus::MenuLoopFallback;
}

CCSprite* spriteForFrame(const char* frameName) {
    if (frameName == nullptr) {
        return nullptr;
    }
    CCSpriteFrame* frame = CCSpriteFrameCache::sharedSpriteFrameCache()->spriteFrameByName(frameName);
    return frame == nullptr ? nullptr : CCSprite::createWithSpriteFrame(frame);
}

CCNode* makeObjectVisual(const gd::core::ObjectRecord& object,
                         const gd::core::SpritePlacement* placement) {
    if (CCSprite* sprite = spriteForFrame(placement == nullptr ? nullptr : placement->frame_name.data())) {
        if (placement != nullptr) {
            sprite->setFlipX(placement->flip_x);
            sprite->setFlipY(placement->flip_y);
            if (placement->tint_rgb) {
                const auto& tint = *placement->tint_rgb;
                sprite->setColor(ccc3(tint[0], tint[1], tint[2]));
            }
        }
        return sprite;
    }
    // Only the small fallback fixture gets a generic colored spike; its shape
    // is not an authoritative native hitbox. Unknown real frames stay omitted.
    if (object.native_type_code == 2) {
        return CCLayerColor::create(ccc4(238, 91, 112, 255), 34.0f, 34.0f);
    }
    return nullptr;
}

std::optional<std::string> readTextAsset(const char* filename) {
    if (!hasAsset(filename)) return std::nullopt;
    unsigned long size = 0;
    unsigned char* raw = CCFileUtils::sharedFileUtils()->getFileData(filename, "rb", &size);
    if (raw == nullptr || size == 0) {
        delete[] raw;
        return std::nullopt;
    }
    std::unique_ptr<unsigned char[]> bytes(raw);
    return std::string(reinterpret_cast<const char*>(bytes.get()), static_cast<std::size_t>(size));
}

CCRect nodeBounds(CCNode* node) {
    if (node == nullptr) {
        return CCRectZero;
    }
    return node->boundingBox();
}

}  // namespace

ClientSceneLayer::~ClientSceneLayer() {
    // The Win32 window procedure can outlive a scene layer during teardown.
    // Keep its process-global callback target from becoming a dangling pointer.
    if (g_activeLayer == this) {
        g_activeLayer = nullptr;
    }
}

ClientSceneLayer* ClientSceneLayer::create() {
    ClientSceneLayer* layer = new ClientSceneLayer();
    if (layer != nullptr && layer->init()) {
        layer->autorelease();
        return layer;
    }
    CC_SAFE_DELETE(layer);
    return nullptr;
}

bool ClientSceneLayer::init() {
    if (!CCLayer::init()) {
        return false;
    }
    g_activeLayer = this;
    setTouchEnabled(true);
    setKeypadEnabled(true);

    loadAvailableAtlases();
    m_physics = std::make_unique<gd::core::PlayerPhysics>(gd::core::PhysicsConfig{
        760.0f, 360.0f, 800.0f}); // Provisional demo values; not recovered v1.01 constants.

    const CCSize visible = CCDirector::sharedDirector()->getWinSize();
    m_backgroundLayer = CCLayerColor::create(ccc4(20, 24, 40, 255), visible.width, visible.height);
    if (m_backgroundLayer != nullptr) {
        m_backgroundLayer->setPosition(ccp(0.0f, 0.0f));
        addChild(m_backgroundLayer, -2);
    }
    m_groundLayer = CCLayerColor::create(ccc4(42, 49, 66, 255), visible.width, 8.0f);
    if (m_groundLayer != nullptr) {
        m_groundLayer->setPosition(ccp(0.0f, m_groundCenterY - 20.0f));
        addChild(m_groundLayer, 0);
    }

    CCNode* title = nullptr;
    if (hasAsset("bigFont.fnt") && hasAsset("bigFont.png")) {
        title = CCLabelBMFont::create("Geometry Dash Lite", "bigFont.fnt");
    }
    if (title == nullptr) {
        title = CCLabelTTF::create("Geometry Dash Lite", "Arial", 32.0f);
    }
    CCLabelBMFont* prompt = nullptr;
    if (hasAsset("bigFont.fnt") && hasAsset("bigFont.png")) {
        prompt = CCLabelBMFont::create("SPACE/UP/CLICK: JUMP | 1-0: LEVEL", "bigFont.fnt");
    }
    CCNode* status = nullptr;
    if (hasAsset("chatFont.fnt") && hasAsset("chatFont.png")) {
        status = CCLabelBMFont::create("Loading embedded level data...", "chatFont.fnt");
    }
    if (status == nullptr) {
        status = CCLabelTTF::create("Loading level data...", "Arial", 17.0f);
    }
    CCNode* progress = CCLabelTTF::create("Attempt 0 | estimated progress 0%", "Arial", 15.0f);
    if (title == nullptr || status == nullptr || progress == nullptr) {
        return false;
    }
    title->setPosition(ccp(visible.width * 0.5f, visible.height * 0.83f));
    addChild(title);
    if (prompt != nullptr) {
        prompt->setPosition(ccp(visible.width * 0.5f, visible.height * 0.68f));
        addChild(prompt);
    }
    status->setPosition(ccp(visible.width * 0.5f, visible.height * 0.56f));
    addChild(status);
    m_statusLabel = status;
    progress->setPosition(ccp(visible.width * 0.5f, visible.height * 0.09f));
    addChild(progress);
    m_progressLabel = progress;

    loadLevelData(1, true);
    const bool musicFallback = startOptionalAudio(m_requestedMusic);
    if (musicFallback) {
        setStatus("Selected music track is absent; using menuLoop.mp3 when available");
    }
    updateProgressLabel();
#ifdef _WIN32
    if (auto* view = dynamic_cast<CCEGLView*>(CCDirector::sharedDirector()->getOpenGLView())) {
        view->setWndProc(clientWindowProc);
    }
#endif
    scheduleUpdate();
    return true;
}

bool ClientSceneLayer::tryLoadSerializedLevel(const char* filename, const char* source_name,
                                                   const char* music_filename) {
    const auto encoded = readTextAsset(filename);
    if (!encoded) return false;
    try {
        auto parsed = gd::core::parseLevelObjects(*encoded);
        const bool hasPositionedObject = std::any_of(
            parsed.begin(), parsed.end(), [](const auto& object) { return object.has_position; });
        if (parsed.empty() || !hasPositionedObject) return false;
        m_levelObjects = std::move(parsed);
        m_levelName = source_name;
        m_levelSource = filename;
        m_requestedMusic = music_filename != nullptr ? music_filename : "";
        m_usingFixture = false;
        return true;
    } catch (const gd::core::LevelParseError&) {
        return false;
    }
}

void ClientSceneLayer::loadLevelData(int level_number, bool allow_external_level) {
    const auto metadata = gd::core::builtInLevel(level_number);
    if (!metadata) return;
    m_selectedLevelNumber = level_number;
    for (auto& obstacle : m_obstacles) {
        if (obstacle.visual != nullptr) obstacle.visual->removeFromParentAndCleanup(true);
    }
    m_obstacles.clear();
    m_levelObjects.clear();
    m_requestedMusic = metadata->audio_filename;

    bool loaded = allow_external_level &&
        tryLoadSerializedLevel("level.txt", "External level string", "levelMusic.mp3");
    if (!loaded) {
        // The exact level ID and object-string pointer are recovered from the
        // LevelTools::getLevel switch and materialized by extract_assets.py.
        loaded = tryLoadSerializedLevel(metadata->object_data_filename,
                                         metadata->title, metadata->audio_filename);
    }
    if (!loaded) {
        // A fixture remains available when extraction output is absent/bad.
        constexpr std::string_view fixture = "1,8,2,430,3,132;1,8,2,760,3,132";
        try {
            m_levelObjects = gd::core::parseLevelObjects(fixture);
            m_levelName = std::string(metadata->title) + " (fixture fallback)";
            m_levelSource = "compiled fallback";
            m_usingFixture = true;
        } catch (const gd::core::LevelParseError&) {
            m_levelObjects.clear();
        }
    }

    m_levelLength = 0.0f;
    for (const auto& object : m_levelObjects) {
        if (object.has_position) m_levelLength = std::max(m_levelLength, object.x);
    }
    if (m_levelLength <= 0.0f) m_levelLength = 1.0f;
    m_levelVerticalOffset = m_usingFixture ? 0.0f : m_groundCenterY;
    applyLevelSettings();

    if (m_playerVisual == nullptr) {
        m_playerVisual = spriteForFrame("square_01_001.png");
        if (m_playerVisual == nullptr && hasAsset("GJ_square01.png")) {
            m_playerVisual = CCSprite::create("GJ_square01.png");
        }
        if (m_playerVisual == nullptr) {
            m_playerVisual = CCLayerColor::create(ccc4(94, 211, 246, 255), 36.0f, 36.0f);
        }
        if (m_playerVisual != nullptr) addChild(m_playerVisual, 2);
    }

    m_obstacles.clear();
    for (const auto& object : m_levelObjects) {
        const auto placement = gd::core::spritePlacementForObject(object);
        if (!placement) continue;
        CCNode* visual = makeObjectVisual(object, &*placement);
        if (visual == nullptr) continue;
        visual->setRotation(placement->rotation_degrees);
        const float y = placement->y + m_levelVerticalOffset;
        visual->setPosition(ccp(placement->x, y));
        addChild(visual, 1);
        m_obstacles.push_back({visual, object.object_id,
                               object.native_type_code, y, placement->x});
    }
    resetLevelAttempt();
}

void ClientSceneLayer::applyLevelSettings() {
    if (m_backgroundLayer != nullptr) {
        m_backgroundLayer->setColor(ccc3(20, 24, 40));
    }
    if (m_groundLayer != nullptr) {
        m_groundLayer->setColor(ccc3(42, 49, 66));
    }

    for (const auto& object : m_levelObjects) {
        if (!object.level_settings) continue;
        const auto& settings = *object.level_settings;
        if (m_backgroundLayer != nullptr && settings.start_background_rgb) {
            const auto& rgb = *settings.start_background_rgb;
            m_backgroundLayer->setColor(ccc3(rgb[0], rgb[1], rgb[2]));
        }
        if (m_groundLayer != nullptr && settings.start_ground_rgb) {
            const auto& rgb = *settings.start_ground_rgb;
            m_groundLayer->setColor(ccc3(rgb[0], rgb[1], rgb[2]));
        }
        if (settings.audio_track) {
            if (const auto filename = gd::core::builtInAudioFilename(*settings.audio_track)) {
                m_requestedMusic.assign(filename->data(), filename->size());
            }
        }
        break;
    }
}

bool ClientSceneLayer::selectLevel(int level_number) {
    if (!gd::core::builtInLevel(level_number)) return false;
    if (m_paused) {
        m_paused = false;
        CCDirector::sharedDirector()->resume();
        if (auto* audio = CocosDenshion::SimpleAudioEngine::sharedEngine()) {
            audio->resumeBackgroundMusic();
        }
    }
    m_runProgress = gd::core::RunProgress{};
    loadLevelData(level_number, false);
    const bool musicFallback = startOptionalAudio(m_requestedMusic);
    if (musicFallback) {
        setStatus("Level track missing; playing menuLoop.mp3 fallback");
    }
    updateProgressLabel();
    return true;
}

void ClientSceneLayer::resetLevelAttempt() {
    gd::core::beginAttempt(m_runProgress);
    m_worldDistance = 0.0f;
    m_playerState = gd::core::PlayerState{};
    m_playerState.y = m_groundCenterY + 18.0f;
    m_playerState.grounded = true;
    m_jumpPressed = false;
    if (m_playerVisual != nullptr) {
        m_playerVisual->setPosition(ccp(145.0f, m_playerState.y));
        m_playerVisual->setRotation(0.0f);
    }
    for (auto& obstacle : m_obstacles) {
        obstacle.visual->setPosition(ccp(obstacle.initial_x, obstacle.world_y));
    }
    const std::string status = "Loaded level " + std::to_string(m_selectedLevelNumber) + ": " + m_levelName +
        " (" + m_levelSource + "); physics/collision remain provisional";
    setStatus(status.c_str());
    updateProgressLabel();
}

void ClientSceneLayer::updateProgressLabel() {
    if (auto* label = dynamic_cast<CCLabelTTF*>(m_progressLabel)) {
        const char* state = m_runProgress.completed ? "COMPLETE" :
            (m_runProgress.alive ? "RUN" : "DEAD");
        const char* completion_note = m_runProgress.completed
            ? "(completion signaled)" : "(completion unverified)";
        const std::string text = "Level " + std::to_string(m_selectedLevelNumber) +
            " | Attempt " + std::to_string(m_runProgress.attempts) + " | ~" +
            std::to_string(m_runProgress.estimated_percent) + "% | " + state +
            " " + completion_note;
        label->setString(text.c_str());
    }
}

void ClientSceneLayer::playOptionalEffect(const char* filename) {
    if (hasAsset(filename)) {
        if (auto* audio = CocosDenshion::SimpleAudioEngine::sharedEngine()) {
            audio->playEffect(filename);
        }
    }
}

bool ClientSceneLayer::ccTouchBegan(CCTouch* touch, CCEvent* event) {
    (void)touch;
    (void)event;
    setJumpPressed(true);
    return true;
}

void ClientSceneLayer::ccTouchEnded(CCTouch* touch, CCEvent* event) {
    (void)touch;
    (void)event;
    setJumpPressed(false);
}

void ClientSceneLayer::setJumpPressed(bool pressed) {
    const bool pressedEdge = pressed && !m_jumpPressed;
    m_jumpPressed = pressed;
    if (pressedEdge && m_playerState.alive && m_physics != nullptr) {
        if (m_physics->jump(m_playerState)) {
            setStatus("Jump started (provisional desktop physics)");
            // The file is packaged; its semantic mapping to jump input is a desktop
            // placeholder, not a verified v1.01 sound-event association.
            playOptionalEffect("playSound_01.ogg");
        } else {
            setStatus("Jump input received; player is airborne");
        }
    } else if (!pressed && m_playerState.alive) {
        setStatus("Jump released; simulation remains provisional");
    }
}

void ClientSceneLayer::update(float deltaSeconds) {
    if (m_physics == nullptr || !m_playerState.alive) {
        return;
    }
    try {
        m_physics->advance(m_playerState, deltaSeconds);
    } catch (const std::invalid_argument&) {
        return;
    }
    if (!m_playerState.grounded && m_playerState.y <= m_groundCenterY + 18.0f &&
        m_playerState.velocity_y <= 0.0f) {
        m_physics->land(m_playerState, m_groundCenterY + 18.0f);
    }

    m_worldDistance = std::min(m_levelLength, m_worldDistance + m_scrollSpeed * deltaSeconds);
    gd::core::updateEstimatedProgress(m_runProgress, m_worldDistance, m_levelLength);
    for (auto& obstacle : m_obstacles) {
        const float screen_x = obstacle.initial_x - m_worldDistance;
        obstacle.visual->setPosition(ccp(screen_x, obstacle.world_y));
    }
    if (m_playerVisual != nullptr) {
        m_playerVisual->setPosition(ccp(145.0f, m_playerState.y));
        // Temporary desktop-only tilt visualization; this coefficient is not a
        // recovered Cube animation/rotation rate and must not be tuned as native.
        m_playerVisual->setRotation(m_playerState.grounded ? 0.0f : m_playerState.velocity_y * -0.035f);
        const CCRect player = nodeBounds(m_playerVisual);
        for (const auto& obstacle : m_obstacles) {
            // Only native type 2 is known to route through collidedWithObject's
            // generic collision handler. This scene's AABB death rule is still provisional.
            if (obstacle.native_type_code != 2) continue;
            const CCRect hit = nodeBounds(obstacle.visual);
            const gd::core::AxisAlignedRect playerRect{
                player.origin.x, player.origin.y,
                player.origin.x + player.size.width, player.origin.y + player.size.height};
            const gd::core::AxisAlignedRect obstacleRect{
                hit.origin.x, hit.origin.y,
                hit.origin.x + hit.size.width, hit.origin.y + hit.size.height};
            if (gd::core::overlaps(playerRect, obstacleRect)) {
                m_physics->kill(m_playerState);
                gd::core::markAttemptDead(m_runProgress);
                setStatus("Provisional AABB death; press R to retry");
                // Packaged effect lookup is safe; the death-event association
                // remains a desktop placeholder pending a binary call-site trace.
                playOptionalEffect("explode_11.ogg");
                break;
            }
        }
    }
    updateProgressLabel();
}

void ClientSceneLayer::requestRetry() {
    if (m_paused) {
        m_paused = false;
        CCDirector::sharedDirector()->resume();
        if (auto* audio = CocosDenshion::SimpleAudioEngine::sharedEngine()) {
            audio->resumeBackgroundMusic();
        }
    }
    resetLevelAttempt();
    const bool musicFallback = startOptionalAudio(m_requestedMusic);
    if (musicFallback) {
        setStatus("Selected music track is absent; using menuLoop.mp3 when available");
    }
}

void ClientSceneLayer::keyBackClicked() {
    togglePause();
}

void ClientSceneLayer::togglePause() {
    CCDirector* director = CCDirector::sharedDirector();
    if (m_paused) {
        m_paused = false;
        director->resume();
        if (auto* audio = CocosDenshion::SimpleAudioEngine::sharedEngine()) {
            audio->resumeBackgroundMusic();
        }
        setStatus("Resumed; physics and collision remain provisional");
    } else {
        m_paused = true;
        if (auto* audio = CocosDenshion::SimpleAudioEngine::sharedEngine()) {
            audio->pauseBackgroundMusic();
        }
        setStatus("Paused; press Escape to resume");
        director->pause();
    }
}

void ClientSceneLayer::setStatus(const char* text) {
    if (m_statusLabel != nullptr) {
        if (auto* bmFont = dynamic_cast<CCLabelBMFont*>(m_statusLabel)) {
            bmFont->setString(text);
        } else if (auto* ttf = dynamic_cast<CCLabelTTF*>(m_statusLabel)) {
            ttf->setString(text);
        }
    }
}

}  // namespace gd::client
