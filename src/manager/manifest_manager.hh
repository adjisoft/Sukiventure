#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include <raylib.h>

#include "logic/world.hh"

struct AnimationManifest {
    std::filesystem::path texture;
    int frameWidth = 0;
    int frameHeight = 0;
    int frames = 0;
    int fps = 0;
    bool loop = true;
    std::unordered_map<std::string, std::filesystem::path> directionalTextures;
    std::unordered_map<std::string, int> rowsByDirection;
};

struct HitboxManifest {
    float width = 0.0f;
    float height = 0.0f;
};

struct UnitBlueprint {
    std::string id;
    std::string displayName;
    std::string kind;
    std::string controller;
    float moveSpeed = 0.0f;
    int maxHp = 0;
    int contactDamage = 0;
    float attackRange = 0.0f;
    float attackCooldown = 0.0f;
    float attackWindup = 0.0f;
    float hitStunDuration = 0.0f;
    float invulnerabilityDuration = 0.0f;
    float drawScale = 1.0f;
    HitboxManifest hitbox;
    std::unordered_map<std::string, AnimationManifest> animations;
    std::filesystem::path sourcePath;
};

struct WorldManifest {
    std::string id;
    std::string name;
    std::filesystem::path directory;
    std::filesystem::path tmxPath;
    int tileSize = 16;
    std::vector<std::string> blockingLayers;
    UnitSpawnManifest playerSpawn;
    std::vector<UnitSpawnManifest> units;
};

class ManifestManager {
public:
    void LoadAll(const std::filesystem::path& assetsRoot);

    const WorldManifest& GetWorld(const std::string& worldId) const;
    const UnitBlueprint& GetUnit(const std::string& unitId) const;

    const std::unordered_map<std::string, WorldManifest>& GetWorlds() const;
    const std::unordered_map<std::string, UnitBlueprint>& GetUnits() const;

private:
    void LoadWorldManifests(const std::filesystem::path& worldsRoot);
    void LoadUnitManifests(const std::filesystem::path& assetsRoot);

    std::unordered_map<std::string, WorldManifest> worlds_;
    std::unordered_map<std::string, UnitBlueprint> units_;
};
