#pragma once

#include <string>
#include <vector>

#include <raylib.h>

#include "logic/world.hh"

class ManifestManager;
struct WorldManifest;
struct UnitSpawnManifest;

class WorldManager {
public:
    WorldManager() = default;
    ~WorldManager();

    void LoadWorld(const std::string& worldId, const ManifestManager& manifestManager);
    void Update(float dt);
    void Draw(const Camera2D& camera) const;

    const std::vector<Rectangle>& GetBlockingRects() const;
    Rectangle GetWorldBounds() const;
    Vector2 GetPlayerSpawn() const;
    const std::vector<UnitSpawnManifest>& GetUnitSpawns() const;
    const WorldData& GetWorldData() const;

private:
    WorldData ParseWorld(const WorldManifest& manifest) const;
    void UnloadWorld();

    WorldData world_;
    bool loaded_ = false;
};
