#pragma once

#include "core/level_catalog.h"
#include "core/level_data.h"
#include "core/player_physics.h"
#include "core/run_progress.h"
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
    bool selectLevel(int level_number);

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
    void loadLevelData(int level_number, bool allow_external_level);
    bool tryLoadSerializedLevel(const char* filename, const char* source_name,
                               const char* music_filename);
    void resetLevelAttempt();
    void updateProgressLabel();
    void applyLevelSettings();
    void playOptionalEffect(const char* filename);

    cocos2d::CCLayerColor* m_backgroundLayer = nullptr;
    cocos2d::CCLayerColor* m_groundLayer = nullptr;
    cocos2d::CCNode* m_statusLabel = nullptr;
    cocos2d::CCNode* m_progressLabel = nullptr;
    cocos2d::CCNode* m_playerVisual = nullptr;
    std::vector<gd::core::ObjectRecord> m_levelObjects;
    std::vector<SceneObstacle> m_obstacles;
    std::unique_ptr<gd::core::PlayerPhysics> m_physics;
    gd::core::PlayerState m_playerState{};
    gd::core::RunProgress m_runProgress{};
    std::string m_levelName{"unloaded level"};
    std::string m_levelSource{"none"};
    std::string m_requestedMusic;
    int m_selectedLevelNumber = 1;
    float m_levelLength = 0.0f;
    float m_worldDistance = 0.0f;
    float m_levelVerticalOffset = 0.0f;
    float m_groundCenterY = 132.0f;
    float m_scrollSpeed = 220.0f;
    bool m_usingFixture = false;
    bool m_jumpPressed = false;
    bool m_paused = false;
};

}  // namespace gd::client
