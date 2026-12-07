#pragma once

#include "core/level_catalog.h"
#include "core/level_data.h"
#include "core/native_motion.h"
#include "core/player_physics.h"  // PlayerState compatibility/render bridge
#include "core/run_progress.h"
#include "core/standard_cube_physics.h"
#include "core/standard_ship_physics.h"
#include "layers_scenes_transitions_nodes/CCLayer.h"

#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace cocos2d {
class CCLayerColor;
class CCNode;
}

namespace gd::client {

class ClientSceneLayer final : public cocos2d::CCLayer {
public:
    static ClientSceneLayer* create();
    ~ClientSceneLayer() override;
    bool init() override;
    void update(float delta_seconds) override;
    bool ccTouchBegan(cocos2d::CCTouch* touch, cocos2d::CCEvent* event) override;
    void ccTouchEnded(cocos2d::CCTouch* touch, cocos2d::CCEvent* event) override;
    void keyBackClicked() override;

    void setJumpPressed(bool pressed);
    void requestRetry();

private:
    struct SceneObstacle {
        cocos2d::CCNode* visual = nullptr;
        int object_id = 0;
        std::optional<int> native_type_code;
        float world_y = 0.0f;
        float initial_x = 0.0f;
    };

    void setStatus(const char* text);
    void togglePause();
    void loadLevelData();
    bool tryLoadSerializedLevel(const char* filename, const char* source_name,
                               const char* music_filename);
    void resetLevelAttempt();
    void updateProgressLabel();
    void applyLevelSettings();
    void playOptionalEffect(const char* filename);
    void enterShipMode(float portal_y);
    void exitShipMode();

    cocos2d::CCLayerColor* m_backgroundLayer = nullptr;
    cocos2d::CCLayerColor* m_groundLayer = nullptr;
    cocos2d::CCNode* m_statusLabel = nullptr;
    cocos2d::CCNode* m_progressLabel = nullptr;
    cocos2d::CCNode* m_playerVisual = nullptr;
    std::vector<gd::core::ObjectRecord> m_levelObjects;
    std::vector<SceneObstacle> m_obstacles;
    gd::core::PlayerState m_playerState{};
    gd::core::StandardCubeState m_cubeState{};
    gd::core::StandardShipState m_shipState{};
    gd::core::StandardSnapState m_snapState{};
    std::optional<gd::core::StandardShipVerticalBounds> m_shipBounds;
    gd::core::RunProgress m_runProgress{};
    gd::core::NativePlayLayerGates m_nativePlayLayerGates{};
    std::string m_levelName{"unloaded level"};
    std::string m_levelSource{"none"};
    std::string m_requestedMusic;
    float m_levelLength = 0.0f;
    float m_worldDistance = 0.0f;
    float m_playerScreenX = 145.0F;
    float m_levelVerticalOffset = 0.0f;
    float m_groundCenterY = 132.0f;
    // World-progress rate, not a pixel/camera velocity; conditional native baseline.
    float m_scrollSpeed = static_cast<float>(gd::core::nativeBaseHorizontalProgressRate());
    bool m_jumpPressed = false;
    bool m_shipMode = false;
    bool m_shipRotationAnchorAvailable = false;
    float m_shipRotationAnchorX = 0.0F;
    float m_shipRotationAnchorY = 0.0F;
    float m_shipRotationDegrees = 0.0F;
    bool m_paused = false;
};

}  // namespace gd::client
