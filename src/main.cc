#include <algorithm>
#include <cmath>
#include <iostream>
#include <exception>
#include <string>

#include <raylib.h>

#include "constants.hh"
#include "manager/manifest_manager.hh"
#include "manager/unit_manager.hh"
#include "manager/world_manager.hh"

namespace {

float Approach(float current, float target, float maxDelta) {
    if (current < target) {
        return std::min(current + maxDelta, target);
    }

    return std::max(current - maxDelta, target);
}

void DrawOverlay(const std::string& title, const std::string& subtitle) {
    const int width = GetScreenWidth();
    const int height = GetScreenHeight();

    DrawRectangle(0, 0, width, height, Fade(BLACK, 0.55f));

    const int titleSize = 48;
    const int subtitleSize = 24;
    const int titleWidth = MeasureText(title.c_str(), titleSize);
    const int subtitleWidth = MeasureText(subtitle.c_str(), subtitleSize);

    DrawText(title.c_str(), (width - titleWidth) / 2, height / 2 - 56, titleSize, RAYWHITE);
    DrawText(subtitle.c_str(), (width - subtitleWidth) / 2, height / 2 + 8, subtitleSize, Fade(RAYWHITE, 0.85f));
}

Camera2D BuildCamera(const UnitManager& unitManager, Rectangle worldBounds, Camera2D current, float dt) {
    const UnitInstance& player = unitManager.GetPlayer();
    const float playerCenterX = player.position.x + player.blueprint->hitbox.width * 0.5f;
    const float playerCenterY = player.position.y + player.blueprint->hitbox.height * 0.5f;
    const Vector2 desiredTarget { playerCenterX, playerCenterY };

    current.target.x = Approach(current.target.x, desiredTarget.x, kCameraLerp * dt * 60.0f);
    current.target.y = Approach(current.target.y, desiredTarget.y, kCameraLerp * dt * 60.0f);
    current.offset = { static_cast<float>(GetScreenWidth()) * 0.5f, static_cast<float>(GetScreenHeight()) * 0.5f };
    current.zoom = 2.2f;

    const float halfViewWidth = current.offset.x / current.zoom;
    const float halfViewHeight = current.offset.y / current.zoom;
    const float left = worldBounds.x + halfViewWidth;
    const float right = worldBounds.x + worldBounds.width - halfViewWidth;
    const float top = worldBounds.y + halfViewHeight;
    const float bottom = worldBounds.y + worldBounds.height - halfViewHeight;

    if (worldBounds.width <= halfViewWidth * 2.0f) {
        current.target.x = worldBounds.x + worldBounds.width * 0.5f;
    } else {
        current.target.x = std::clamp(current.target.x, left, right);
    }

    if (worldBounds.height <= halfViewHeight * 2.0f) {
        current.target.y = worldBounds.y + worldBounds.height * 0.5f;
    } else {
        current.target.y = std::clamp(current.target.y, top, bottom);
    }

    return current;
}

}

int main() {
    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT);
    InitWindow(kWindowWidth, kWindowHeight, kWindowTitle);
    SetTargetFPS(60);

    int exitCode = 0;

    {
        ManifestManager manifestManager;
        WorldManager worldManager;
        UnitManager unitManager;
        Camera2D camera {};
        camera.zoom = 2.2f;

        auto loadScene = [&]() {
            TraceLog(LOG_INFO, "Loading manifests and world...");
            manifestManager.LoadAll("assets");
            TraceLog(LOG_INFO, "Manifest registry loaded.");
            worldManager.LoadWorld("forest", manifestManager);
            TraceLog(LOG_INFO, "World loaded.");
            unitManager.SpawnFromWorld(manifestManager.GetWorld("forest"), manifestManager);
            TraceLog(LOG_INFO, "Units spawned.");
            camera.target = worldManager.GetPlayerSpawn();
            TraceLog(LOG_INFO, "Scene ready.");
        };

        try {
            loadScene();
        } catch (const std::exception& exception) {
            TraceLog(LOG_ERROR, "Fatal startup error: %s", exception.what());
            std::cerr << "Fatal startup error: " << exception.what() << std::endl;
            exitCode = 1;
        }

        while (exitCode == 0 && !WindowShouldClose()) {
            try {
                const float dt = GetFrameTime();
                static bool firstFrame = true;
                if (firstFrame) {
                    TraceLog(LOG_INFO, "Entering first frame.");
                    firstFrame = false;
                }

                if ((unitManager.IsVictory() || unitManager.IsDefeat()) && IsKeyPressed(KEY_R)) {
                    try {
                        loadScene();
                    } catch (const std::exception& exception) {
                        TraceLog(LOG_ERROR, "Reload failed: %s", exception.what());
                        std::cerr << "Reload failed: " << exception.what() << std::endl;
                    }
                }

                worldManager.Update(dt);
                if (!unitManager.IsVictory() && !unitManager.IsDefeat()) {
                    unitManager.Update(dt, worldManager.GetBlockingRects());
                }

                camera = BuildCamera(unitManager, worldManager.GetWorldBounds(), camera, dt);

                BeginDrawing();
                ClearBackground(Color { 24, 28, 30, 255 });

                BeginMode2D(camera);
                worldManager.Draw(camera);
                unitManager.Draw(camera);
                EndMode2D();

                DrawRectangle(16, 16, 264, 78, Fade(BLACK, 0.45f));
                const UnitInstance& player = unitManager.GetPlayer();
                DrawText(TextFormat("HP: %i / %i", player.hp, player.blueprint->maxHp), 28, 28, 24, RAYWHITE);
                DrawText("Move: WASD / Arrows", 28, 56, 18, Fade(RAYWHITE, 0.8f));
                DrawText("Attack: Space", 28, 78, 18, Fade(RAYWHITE, 0.8f));

                if (unitManager.IsVictory()) {
                    DrawOverlay("Victory", "Orc boss defeated. Press R to fight again.");
                } else if (unitManager.IsDefeat()) {
                    DrawOverlay("Defeat", "The orc boss won. Press R to restart.");
                }

                EndDrawing();
            } catch (const std::exception& exception) {
                TraceLog(LOG_ERROR, "Runtime error: %s", exception.what());
                std::cerr << "Runtime error: " << exception.what() << std::endl;
                exitCode = 1;
            }
        }
    }

    CloseWindow();
    return exitCode;
}
