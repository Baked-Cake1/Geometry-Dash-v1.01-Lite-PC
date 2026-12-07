#include "ClientScene.h"

#include "core/standard_cube_physics.h"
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
    }
    return 0;
}
#endif

void loadAvailableAtlases() {
    // Prefer one resolution variant per atlas. Missing extracted assets are
    // simply skipped; the scene keeps conservative visual fallbacks for mapped hazards.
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
    // A mapped hazard can use a generic visual fallback when its atlas frame
    // is missing; its shape is not an authoritative native hitbox. Unknown
    // non-hazard frames stay omitted rather than being guessed.
    if (object.native_type_code == 2) {
        return CCLayerColor::create(ccc4(238, 91, 112, 255), 34.0f, 34.0f);
    }
    if (object.native_type_code == 5) {
        return CCLayerColor::create(ccc4(95, 205, 255, 210), 28.0f, 64.0f);
    }
    if (object.native_type_code == 6) {
        return CCLayerColor::create(ccc4(185, 205, 235, 210), 28.0f, 64.0f);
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
        title = CCLabelBMFont::create("Stereo Madness", "bigFont.fnt");
    }
    if (title == nullptr) {
        title = CCLabelTTF::create("Stereo Madness", "Arial", 32.0f);
    }
    CCLabelBMFont* prompt = nullptr;
    if (hasAsset("bigFont.fnt") && hasAsset("bigFont.png")) {
        prompt = CCLabelBMFont::create("SPACE/UP/CLICK: JUMP | R: RETRY | ESC: PAUSE", "bigFont.fnt");
    }
    if (prompt == nullptr) {
        prompt = CCLabelTTF::create("SPACE/UP/CLICK: JUMP | R: RETRY | ESC: PAUSE",
                                    "Arial", 14.0f);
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

    loadLevelData();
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
        return true;
    } catch (const gd::core::LevelParseError&) {
        return false;
    }
}

void ClientSceneLayer::loadLevelData() {
    const auto metadata = gd::core::builtInLevel(1);
    if (!metadata) return;
    for (auto& obstacle : m_obstacles) {
        if (obstacle.visual != nullptr) obstacle.visual->removeFromParentAndCleanup(true);
    }
    m_obstacles.clear();
    m_levelObjects.clear();
    m_requestedMusic = metadata->audio_filename;

    // Only the APK-derived Stereo Madness string is accepted. Do not silently
    // substitute a compiled demo fixture when extraction or asset lookup fails.
    const bool loaded = tryLoadSerializedLevel(metadata->object_data_filename,
                                               metadata->title, metadata->audio_filename);
    if (!loaded) {
        m_levelName = "Stereo Madness data unavailable";
        m_levelSource = metadata->object_data_filename;
    }

    m_levelLength = 0.0f;
    for (const auto& object : m_levelObjects) {
        if (object.has_position) m_levelLength = std::max(m_levelLength, object.x);
    }
    m_levelVerticalOffset = m_groundCenterY;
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

void ClientSceneLayer::resetLevelAttempt() {
    gd::core::beginAttempt(m_runProgress);
    // Native resetLevel clears both independent gate bytes (+0x1c0/+0x1ec).
    gd::core::resetNativePlayLayerGates(m_nativePlayLayerGates);
    m_worldDistance = 0.0f;
    m_playerScreenX = 145.0F;
    m_snapState = gd::core::StandardSnapState{};
    m_playerState = gd::core::PlayerState{};
    m_shipState = gd::core::StandardShipState{};
    m_shipBounds.reset();
    m_shipMode = false;
    m_shipRotationAnchorAvailable = false;
    m_shipRotationDegrees = 0.0F;
    // Ground layer top is approximately groundCenterY - 12; center a 36px
    // player there. The exact native coordinate transform is unresolved.
    m_playerState.y = m_groundCenterY + 2.0f;
    m_playerState.grounded = true;
    m_cubeState = gd::core::StandardCubeState{};
    m_cubeState.y = gd::core::kStandardCubeFloorY;
    // Native init leaves the direct-jump gate clear; the first strict Y<105
    // outer-floor collision arms it through hitGround(false).
    m_jumpPressed = false;
    if (m_playerVisual != nullptr) {
        m_playerVisual->setPosition(ccp(m_playerScreenX, m_playerState.y));
        m_playerVisual->setRotation(0.0f);
    }
    for (auto& obstacle : m_obstacles) {
        obstacle.visual->setPosition(ccp(obstacle.initial_x, obstacle.world_y));
    }
    const std::string status = m_levelObjects.empty()
        ? "Stereo Madness unavailable: extract the v1.01 APK assets"
        : "Stereo Madness loaded from " + m_levelSource + "; gameplay details remain provisional";
    setStatus(status.c_str());
    updateProgressLabel();
}

void ClientSceneLayer::updateProgressLabel() {
    if (auto* label = dynamic_cast<CCLabelTTF*>(m_progressLabel)) {
        const char* state = m_runProgress.completed ? "COMPLETE" :
            (m_runProgress.alive ? "RUN" : "DEAD");
        const char* completion_note = m_runProgress.completed
            ? "(completion signaled)" : "(completion unverified)";
        const std::string text = "Stereo Madness | Attempt " +
            std::to_string(m_runProgress.attempts) + " | ~" +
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
    if (m_shipMode) {
        if (pressedEdge && m_playerState.alive) {
            gd::core::pushStandardShipButton(m_shipState, 1);
            setStatus("Ship thrust held; native motion, portal bounds, and rotation are active");
        } else if (!pressed && m_playerState.alive) {
            gd::core::releaseStandardShipButton(m_shipState, 1);
            setStatus("Ship thrust released");
        }
        return;
    }

    if (pressedEdge && m_playerState.alive) {
        const auto jumps_before = m_cubeState.jump_count;
        const bool accepted = gd::core::pushStandardCubeButton(m_cubeState, 1);
        if (accepted && m_cubeState.jump_count != jumps_before) {
            setStatus("Cube jump started; native input gate and impulse active");
            // The file is packaged; its semantic mapping to jump input is a desktop
            // placeholder, not a verified v1.01 sound-event association.
            playOptionalEffect("playSound_01.ogg");
        } else if (accepted) {
            setStatus("Jump held; waiting for native ground gate");
        }
    } else if (!pressed && m_playerState.alive) {
        gd::core::releaseStandardCubeButton(m_cubeState, 1);
        setStatus("Jump released; native held-input byte cleared");
    }
}

void ClientSceneLayer::enterShipMode(float portal_y) {
    if (m_shipMode) return;
    constexpr double native_dt_per_second = gd::core::kNativePlayerIntegratedDeltaScale;
    m_shipState = gd::core::StandardShipState{};
    const double desktop_to_native_y = static_cast<double>(m_groundCenterY + 2.0F - 105.0F);
    m_shipState.y = m_playerState.y - desktop_to_native_y;
    m_shipState.vertical_velocity = m_playerState.velocity_y / native_dt_per_second;
    gd::core::applyStandardShipModeTransition(m_shipState);
    if (m_jumpPressed) {
        m_shipState.thrust_held = true;
        m_shipState.input_active = true;
    }
    m_shipState.alive = m_playerState.alive;
    m_shipBounds = gd::core::standardShipBoundsForPortalY(portal_y - m_levelVerticalOffset);
    m_shipMode = m_shipBounds.has_value();
    if (!m_shipMode) return;

    m_playerState.grounded = false;
    m_playerState.mode = gd::core::PlayerMode::Fly;
    m_playerState.velocity_y = static_cast<float>(
        m_shipState.vertical_velocity * native_dt_per_second);
    m_shipRotationAnchorX = m_worldDistance + m_playerScreenX;
    m_shipRotationAnchorY = m_playerState.y;
    m_shipRotationAnchorAvailable = true;
    m_shipRotationDegrees = 0.0F;
    if (m_playerVisual != nullptr) m_playerVisual->setRotation(0.0F);
    setStatus("Ship portal entered; vertical screen scale remains provisional");
}

void ClientSceneLayer::exitShipMode() {
    if (!m_shipMode) return;
    gd::core::applyStandardShipModeTransition(m_shipState);
    constexpr double native_dt_per_second = gd::core::kNativePlayerIntegratedDeltaScale;
    const float native_to_desktop_y = m_groundCenterY + 2.0F - 105.0F;
    m_playerState.y = static_cast<float>(m_shipState.y) + native_to_desktop_y;
    m_playerState.velocity_y = static_cast<float>(
        m_shipState.vertical_velocity * native_dt_per_second);
    m_playerState.grounded = false;
    m_playerState.mode = gd::core::PlayerMode::Cube;
    constexpr double native_dt_per_second = gd::core::kNativePlayerIntegratedDeltaScale;
    const double native_y_offset =
        static_cast<double>(m_groundCenterY + 2.0F - 105.0F);
    m_cubeState.y = static_cast<double>(m_playerState.y) - native_y_offset + 105.0;
    m_cubeState.vertical_velocity =
        static_cast<double>(m_playerState.velocity_y) / native_dt_per_second;
    m_cubeState.jump_held = m_jumpPressed;
    m_cubeState.jump_input_active = m_jumpPressed;
    m_cubeState.alive = m_playerState.alive;
    m_shipMode = false;
    m_shipBounds.reset();
    m_shipRotationAnchorAvailable = false;
    setStatus("Ship exit portal; returning to Cube (contact and coordinate mapping provisional)");
}

void ClientSceneLayer::update(float deltaSeconds) {
    if (m_levelObjects.empty()) {
        return;
    }
    const auto plan = gd::core::makeNativeSubstepPlan(deltaSeconds);
    if (!plan) {
        return;
    }

    float previousPlayerY = m_playerState.y;
    const auto updatePlayer = [&](float nativeStepDelta, float nativeIntegratedDelta,
                                  float secondsPerStep) {
        (void)nativeStepDelta;
        previousPlayerY = m_playerState.y;
        if (m_shipMode) {
            gd::core::updateStandardShip(m_shipState, nativeIntegratedDelta);
            constexpr double native_dt_per_second = gd::core::kNativePlayerIntegratedDeltaScale;
            const float native_to_desktop_y = m_groundCenterY + 2.0F - 105.0F;
            m_playerState.y = static_cast<float>(m_shipState.y) + native_to_desktop_y;
            m_playerState.velocity_y = static_cast<float>(
                m_shipState.vertical_velocity * native_dt_per_second);
            m_playerState.grounded = m_shipState.on_ground;
            return;
        }
        (void)secondsPerStep;
        m_cubeState.alive = m_playerState.alive;
        gd::core::updateStandardCube(m_cubeState,
                                     static_cast<double>(nativeIntegratedDelta));
        m_playerState.y = static_cast<float>(m_cubeState.y + native_y_offset - 105.0);
        m_playerState.velocity_y = static_cast<float>(
            m_cubeState.vertical_velocity * native_dt_per_second);
        m_playerState.grounded = m_cubeState.on_ground;
    };
    const auto checkCollisions = [&](float nativeStepDelta) {
        (void)nativeStepDelta;
        if (!m_shipMode) {
            const auto boundary = gd::core::applyStandardCubeOuterBoundary(
                m_cubeState, false, false);
            constexpr double native_dt_per_second =
                gd::core::kNativePlayerIntegratedDeltaScale;
            const double native_y_offset =
                static_cast<double>(m_groundCenterY + 2.0F - 105.0F);
            m_playerState.y = static_cast<float>(m_cubeState.y + native_y_offset - 105.0);
            m_playerState.velocity_y = static_cast<float>(
                m_cubeState.vertical_velocity * native_dt_per_second);
            m_playerState.grounded = m_cubeState.on_ground;
            if (boundary == gd::core::CubeOuterBoundaryResult::DestroyPlayer &&
                m_playerState.alive) {
                gd::core::nativeDestroyPlayer(m_nativePlayLayerGates, false);
                m_playerState.alive = false;
                m_cubeState.alive = false;
                m_shipState.alive = false;
                gd::core::markAttemptDead(m_runProgress);
                setStatus("Outer Cube boundary death; press R to retry");
                playOptionalEffect("explode_11.ogg");
            }
        }

        // Relative world progress is advanced in the same substep cadence; the
        // sum remains the conditional 311.5801-units/s baseline when all steps run.
        m_worldDistance = std::min(
            m_levelLength,
            m_worldDistance + m_scrollSpeed * plan->scheduler_seconds_per_step);
        gd::core::updateEstimatedProgress(m_runProgress, m_worldDistance, m_levelLength);
        for (auto& obstacle : m_obstacles) {
            const float screen_x = obstacle.initial_x - m_worldDistance;
            obstacle.visual->setPosition(ccp(screen_x, obstacle.world_y));
        }

        if (m_playerVisual == nullptr) {
            return;
        }
        m_playerVisual->setPosition(ccp(m_playerScreenX, m_playerState.y));
        if (!m_shipMode) {
            // Cube-only desktop tilt placeholder; native Cube rotation actions
            // remain outside the current implementation.
            m_playerVisual->setRotation(m_playerState.grounded ? 0.0f : m_playerState.velocity_y * -0.035f);
        }
        CCRect player = nodeBounds(m_playerVisual);
        if (m_shipMode && m_shipBounds) {
            // Convert into native-local Y first; the chosen one-to-one screen
            // scale remains provisional even though the Y origin is aligned.
            const auto contact = gd::core::applyStandardShipBounds(
                m_shipState, *m_shipBounds, true);
            if (contact) {
                m_playerState.y = static_cast<float>(m_shipState.y) +
                    (m_groundCenterY + 2.0F - 105.0F);
                m_playerState.velocity_y = 0.0f;
                m_playerState.grounded = true;
                m_playerVisual->setPosition(ccp(m_playerScreenX, m_playerState.y));
                player = nodeBounds(m_playerVisual);
            }
        }
        const float previousBottom = previousPlayerY - player.size.height * 0.5f;
        const auto asCoreRect = [](const CCRect& rect) {
            return gd::core::AxisAlignedRect{
                rect.origin.x, rect.origin.y,
                rect.origin.x + rect.size.width, rect.origin.y + rect.size.height};
        };
        const auto currentPlayerRect = [&]() {
            return m_playerVisual == nullptr
                ? gd::core::AxisAlignedRect{}
                : asCoreRect(nodeBounds(m_playerVisual));
        };

        // Sprite bounds stand in for GameObject's stored size/getRealPosition
        // because the optional Cocos desktop does not instantiate native objects.
        // The core router below nevertheless preserves the verified type/phase
        // ordering and fetches player geometry again after each handler.
        std::vector<gd::core::StandardCollisionObject> collision_objects;
        collision_objects.reserve(m_obstacles.size());
        for (const auto& obstacle : m_obstacles) {
            collision_objects.push_back({
                obstacle.native_type_code.value_or(0),
                asCoreRect(nodeBounds(obstacle.visual))});
        }

        const auto markCollisionDeath = [&]() {
            // The client has no native PlayerObject lock state; this local
            // collision route is the unlocked destroyPlayer transition.
            gd::core::nativeDestroyPlayer(m_nativePlayLayerGates, false);
            m_playerState.alive = false;
            m_cubeState.alive = false;
            m_shipState.alive = false;
            gd::core::markAttemptDead(m_runProgress);
            setStatus("Collision death; press R to retry");
            playOptionalEffect("explode_11.ogg");
        };
        gd::core::runStandardCollisionPass(
            m_shipMode ? gd::core::PlayerMode::Fly : gd::core::PlayerMode::Cube,
            collision_objects, currentPlayerRect,
            [&](std::size_t index, int native_type) {
                auto& obstacle = m_obstacles[index];
                if (native_type == 5) {
                    if (!m_shipMode) {
                        enterShipMode(obstacle.world_y);
                        if (m_shipMode && m_playerVisual != nullptr) {
                            m_playerVisual->setRotation(0.0F);
                        }
                    }
                    return;
                }
                if (native_type == 6) {
                    if (m_shipMode) {
                        exitShipMode();
                        if (m_playerVisual != nullptr) m_playerVisual->setRotation(0.0F);
                    }
                    return;
                }

                // Native type 7/8 first calls collidedWithObject after full-rect
                // intersection. The exact state-selected T1/T2 contact predicates
                // remain partially opaque; this top-crossing gate is the desktop
                // safe-contact approximation, now shared by both standard modes.
                const auto object_rect = collision_objects[index].rect;
                auto player_rect = currentPlayerRect();
                const bool descending = m_shipMode
                    ? m_shipState.vertical_velocity <= 0.0
                    : m_playerState.velocity_y <= 0.0F;
                const bool horizontal_overlap = player_rect.left < object_rect.right &&
                    player_rect.right > object_rect.left;
                const float current_bottom = player_rect.bottom;
                if (descending && horizontal_overlap &&
                    previousBottom >= object_rect.top && current_bottom <= object_rect.top) {
                    const float player_height = player_rect.top - player_rect.bottom;
                    const float landed_center_y = object_rect.top + player_height * 0.5F;
                    if (m_shipMode) {
                        const float native_y_offset = m_groundCenterY + 2.0F - 105.0F;
                        m_shipState.y = landed_center_y - native_y_offset;
                        m_shipState.vertical_velocity = 0.0;
                        m_shipState.on_ground = true;
                        m_playerState.y = landed_center_y;
                        m_playerState.velocity_y = 0.0F;
                        m_playerState.grounded = true;
                    } else {
                        const double native_y_offset = static_cast<double>(
                            m_groundCenterY + 2.0F - 105.0F);
                        m_cubeState.y = static_cast<double>(landed_center_y) -
                            native_y_offset + 105.0;
                        gd::core::hitStandardCubeGround(m_cubeState, false);
                        constexpr double native_dt_per_second =
                            gd::core::kNativePlayerIntegratedDeltaScale;
                        m_playerState.y = landed_center_y;
                        m_playerState.velocity_y = static_cast<float>(
                            m_cubeState.vertical_velocity * native_dt_per_second);
                        m_playerState.grounded = m_cubeState.on_ground;
                    }
                    std::optional<gd::core::StandardSnapPoint> previous_object_position;
                    if (m_snapState.previous_object_identity &&
                        *m_snapState.previous_object_identity < m_obstacles.size()) {
                        const auto& previous_obstacle =
                            m_obstacles[*m_snapState.previous_object_identity];
                        previous_object_position = gd::core::StandardSnapPoint{
                            previous_obstacle.initial_x,
                            previous_obstacle.world_y - m_levelVerticalOffset};
                    }
                    const gd::core::StandardSnapPoint native_object_center{
                        obstacle.initial_x,
                        obstacle.world_y - m_levelVerticalOffset};
                    const auto snap = gd::core::checkStandardNonFlippedSnap(
                        m_snapState, index, native_object_center,
                        m_worldDistance + m_playerScreenX,
                        previous_object_position, false);
                    m_playerScreenX = snap.player_x - m_worldDistance;
                    m_playerVisual->setPosition(ccp(m_playerScreenX, m_playerState.y));
                } else {
                    // Every handler call advances checkSnapJumpToObject's saved
                    // object/delta state only in the actual snap route. Its native
                    // route gates are unresolved, so this client does not fabricate
                    // a save on non-contact intersections.
                }

                // collidedWithObject has a distinct getObjectRect(0.3,0.3)
                // overlap branch after its safe-contact work; it can destroy even
                // after a ground correction. Recompute the player rectangle after
                // any snap/ground callback, as native code does.
                player_rect = currentPlayerRect();
                const auto scaled_player_rect = gd::core::scaleCollisionRect(
                    player_rect, 0.3F, 0.3F);
                if (scaled_player_rect && gd::core::collisionRectBranch(
                        *scaled_player_rect, object_rect) ==
                        gd::core::CollisionRectBranch::DestroyPlayer) {
                    markCollisionDeath();
                }
            },
            [&](std::size_t) {
                // The native type-2 array is tested only after ordinary object
                // dispatch, using fresh full PlayerObject/GameObject rectangles.
                markCollisionDeath();
            });
    };
    // Native +0x1c0 is the substep stop gate. Keep it distinct from the
    // completion byte (+0x1ec), the progress UI, and director/scheduler pause.
    const auto shouldContinue = [&]() {
        return gd::core::nativeSubstepGateOpen(m_nativePlayLayerGates);
    };

    gd::core::runNativeSubsteps(*plan, updatePlayer, checkCollisions, shouldContinue);
    if (m_shipMode && m_playerVisual != nullptr && m_shipRotationAnchorAvailable) {
        gd::core::updateStandardShipRotation(
            m_worldDistance + m_playerScreenX, m_playerState.y,
            m_shipRotationAnchorX, m_shipRotationAnchorY,
            plan->scaled_delta, m_shipRotationDegrees);
        m_playerVisual->setRotation(m_shipRotationDegrees);
        // No writer for native +0x3fc/+0x400 was found in the bounded class
        // sweep. Refreshing a previous-frame anchor is a desktop-only substitute.
        m_shipRotationAnchorX = m_worldDistance + m_playerScreenX;
        m_shipRotationAnchorY = m_playerState.y;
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
