#include "manager/manifest_manager.hh"

#include <fstream>
#include <stdexcept>

#include <nlohmann/json.hpp>

namespace fs = std::filesystem;
using json = nlohmann::json;

namespace {

template <typename T>
T Required(const json& node, const char* key) {
    if (!node.contains(key)) {
        throw std::runtime_error(std::string("Missing required key: ") + key);
    }

    return node.at(key).get<T>();
}

Vector2 ReadVector2(const json& node) {
    return Vector2 { Required<float>(node, "x"), Required<float>(node, "y") };
}

AnimationManifest ReadAnimation(const json& node, const fs::path& basePath) {
    AnimationManifest animation;
    if (node.contains("texture")) {
        animation.texture = basePath / node.at("texture").get<std::string>();
    }
    animation.frameWidth = Required<int>(node, "frameWidth");
    animation.frameHeight = Required<int>(node, "frameHeight");
    animation.frames = Required<int>(node, "frames");
    animation.fps = Required<int>(node, "fps");
    animation.loop = node.value("loop", true);

    if (node.contains("directionalTextures")) {
        for (const auto& [direction, value] : node.at("directionalTextures").items()) {
            animation.directionalTextures.emplace(direction, basePath / value.get<std::string>());
        }
    }

    if (node.contains("rowsByDirection")) {
        for (const auto& [direction, value] : node.at("rowsByDirection").items()) {
            animation.rowsByDirection.emplace(direction, value.get<int>());
        }
    }

    if (animation.texture.empty() && animation.directionalTextures.empty()) {
        throw std::runtime_error("Animation must define texture or directionalTextures.");
    }

    return animation;
}

UnitBlueprint ReadBlueprint(const fs::path& unitFile, const std::string& kind) {
    std::ifstream stream(unitFile);
    if (!stream) {
        throw std::runtime_error("Unable to open unit blueprint: " + unitFile.string());
    }

    json root = json::parse(stream);
    UnitBlueprint blueprint;
    blueprint.id = Required<std::string>(root, "id");
    blueprint.displayName = Required<std::string>(root, "displayName");
    blueprint.kind = kind;
    blueprint.controller = Required<std::string>(root, "controller");
    blueprint.moveSpeed = Required<float>(root, "moveSpeed");
    blueprint.maxHp = Required<int>(root, "maxHp");
    blueprint.contactDamage = Required<int>(root, "contactDamage");
    blueprint.attackRange = Required<float>(root, "attackRange");
    blueprint.attackCooldown = Required<float>(root, "attackCooldown");
    blueprint.attackWindup = root.value("attackWindup", 0.18f);
    blueprint.hitStunDuration = root.value("hitStunDuration", 0.22f);
    blueprint.invulnerabilityDuration = root.value("invulnerabilityDuration", 0.35f);
    blueprint.drawScale = root.value("drawScale", 1.0f);
    blueprint.sourcePath = unitFile;

    const json& hitboxNode = root.at("hitbox");
    blueprint.hitbox.width = Required<float>(hitboxNode, "width");
    blueprint.hitbox.height = Required<float>(hitboxNode, "height");

    const fs::path basePath = unitFile.parent_path();
    for (const auto& [name, animationNode] : root.at("animations").items()) {
        blueprint.animations.emplace(name, ReadAnimation(animationNode, basePath));
    }

    return blueprint;
}

}

void ManifestManager::LoadAll(const fs::path& assetsRoot) {
    worlds_.clear();
    units_.clear();

    const fs::path worldsRoot = assetsRoot / "worlds";
    if (!fs::exists(worldsRoot)) {
        throw std::runtime_error("World assets folder not found: " + worldsRoot.string());
    }

    LoadWorldManifests(worldsRoot);
    LoadUnitManifests(assetsRoot);
}

const WorldManifest& ManifestManager::GetWorld(const std::string& worldId) const {
    const auto iterator = worlds_.find(worldId);
    if (iterator == worlds_.end()) {
        throw std::runtime_error("Unknown world id: " + worldId);
    }

    return iterator->second;
}

const UnitBlueprint& ManifestManager::GetUnit(const std::string& unitId) const {
    const auto iterator = units_.find(unitId);
    if (iterator == units_.end()) {
        throw std::runtime_error("Unknown unit id: " + unitId);
    }

    return iterator->second;
}

const std::unordered_map<std::string, WorldManifest>& ManifestManager::GetWorlds() const {
    return worlds_;
}

const std::unordered_map<std::string, UnitBlueprint>& ManifestManager::GetUnits() const {
    return units_;
}

void ManifestManager::LoadWorldManifests(const fs::path& worldsRoot) {
    for (const fs::directory_entry& entry : fs::directory_iterator(worldsRoot)) {
        if (!entry.is_directory()) {
            continue;
        }

        const fs::path manifestPath = entry.path() / "manifest.json";
        if (!fs::exists(manifestPath)) {
            continue;
        }

        std::ifstream stream(manifestPath);
        if (!stream) {
            throw std::runtime_error("Unable to open world manifest: " + manifestPath.string());
        }

        json root = json::parse(stream);
        WorldManifest manifest;
        manifest.id = Required<std::string>(root, "id");
        manifest.name = Required<std::string>(root, "name");
        manifest.directory = entry.path();
        manifest.tmxPath = manifest.directory / Required<std::string>(root, "tmx");
        manifest.tileSize = root.value("tileSize", 16);
        manifest.blockingLayers = root.value("blockingLayers",
            std::vector<std::string> { "Decor", "Mountain", "Tree", "Lake" });

        const json& playerSpawn = root.at("playerSpawn");
        manifest.playerSpawn.unitId = Required<std::string>(playerSpawn, "unitId");
        manifest.playerSpawn.position = ReadVector2(playerSpawn.at("position"));
        manifest.playerSpawn.facing = playerSpawn.value("facing", "down");

        for (const json& unitNode : root.value("units", json::array())) {
            UnitSpawnManifest spawn;
            spawn.unitId = Required<std::string>(unitNode, "unitId");
            spawn.position = ReadVector2(unitNode.at("position"));
            spawn.facing = unitNode.value("facing", "down");
            manifest.units.push_back(spawn);
        }

        if (!fs::exists(manifest.tmxPath)) {
            throw std::runtime_error("World TMX file not found: " + manifest.tmxPath.string());
        }

        if (!worlds_.emplace(manifest.id, manifest).second) {
            throw std::runtime_error("Duplicate world id found: " + manifest.id);
        }
    }

    if (worlds_.empty()) {
        throw std::runtime_error("No world manifests were loaded.");
    }
}

void ManifestManager::LoadUnitManifests(const fs::path& assetsRoot) {
    for (const fs::directory_entry& entry : fs::recursive_directory_iterator(assetsRoot)) {
        if (!entry.is_regular_file() || entry.path().filename() != "manifest.json") {
            continue;
        }

        if (entry.path().parent_path().parent_path() == assetsRoot / "worlds") {
            continue;
        }

        std::ifstream stream(entry.path());
        if (!stream) {
            throw std::runtime_error("Unable to open unit manifest: " + entry.path().string());
        }

        json root = json::parse(stream);
        const std::string kind = Required<std::string>(root, "kind");
        const fs::path basePath = entry.path().parent_path();

        for (const json& definition : root.at("definitions")) {
            const fs::path unitFile = basePath / definition.get<std::string>();
            if (!fs::exists(unitFile)) {
                throw std::runtime_error("Unit blueprint file missing: " + unitFile.string());
            }

            UnitBlueprint blueprint = ReadBlueprint(unitFile, kind);
            if (!units_.emplace(blueprint.id, blueprint).second) {
                throw std::runtime_error("Duplicate unit id found: " + blueprint.id);
            }
        }
    }

    if (units_.empty()) {
        throw std::runtime_error("No unit blueprints were loaded.");
    }
}
