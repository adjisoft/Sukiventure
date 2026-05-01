#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include <raylib.h>

struct UnitSpawnManifest {
    std::string unitId;
    Vector2 position {};
    std::string facing = "down";
};

struct WorldTileset {
    int firstGid = 0;
    int tileWidth = 0;
    int tileHeight = 0;
    int columns = 0;
    int tileCount = 0;
    Texture2D texture {};
    std::filesystem::path sourcePath;
};

struct WorldLayer {
    std::string name;
    int width = 0;
    int height = 0;
    std::vector<int> gids;
};

struct WorldData {
    int tileWidth = 0;
    int tileHeight = 0;
    int width = 0;
    int height = 0;
    int minTileX = 0;
    int minTileY = 0;
    Rectangle bounds {};
    std::vector<WorldTileset> tilesets;
    std::vector<WorldLayer> layers;
    std::vector<Rectangle> blockingRects;
    Vector2 playerSpawn {};
    std::vector<UnitSpawnManifest> units;
};
