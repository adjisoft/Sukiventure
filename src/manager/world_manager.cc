#include "manager/world_manager.hh"

#include <algorithm>
#include <cctype>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_set>

#include <tinyxml2.h>

#include "manager/manifest_manager.hh"

namespace fs = std::filesystem;
using namespace tinyxml2;

namespace {

struct ChunkData {
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
    std::vector<int> gids;
};

struct ParsedLayer {
    std::string name;
    std::vector<ChunkData> chunks;
};

std::string Normalize(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char character) {
        return static_cast<char>(std::tolower(character));
    });
    return value;
}

std::vector<int> ParseCsv(const std::string& csv) {
    std::vector<int> values;
    std::stringstream stream(csv);
    std::string token;

    while (std::getline(stream, token, ',')) {
        std::string trimmed;
        for (char character : token) {
            if (!std::isspace(static_cast<unsigned char>(character))) {
                trimmed.push_back(character);
            }
        }

        if (!trimmed.empty()) {
            try {
                values.push_back(std::stoi(trimmed));
            } catch (const std::exception& exception) {
                throw std::runtime_error("Failed to parse TMX gid token '" + trimmed + "': " + exception.what());
            }
        }
    }

    return values;
}

std::vector<ChunkData> ParseChunks(const XMLElement* layerElement) {
    const XMLElement* dataElement = layerElement->FirstChildElement("data");
    const char* encoding = dataElement ? dataElement->Attribute("encoding") : nullptr;
    if (!dataElement || !encoding || std::string(encoding) != "csv") {
        throw std::runtime_error("Only CSV encoded TMX layers are supported.");
    }

    std::vector<ChunkData> chunks;
    if (const XMLElement* chunkElement = dataElement->FirstChildElement("chunk")) {
        for (const XMLElement* current = chunkElement; current; current = current->NextSiblingElement("chunk")) {
            ChunkData chunk;
            chunk.x = current->IntAttribute("x");
            chunk.y = current->IntAttribute("y");
            chunk.width = current->IntAttribute("width");
            chunk.height = current->IntAttribute("height");
            chunk.gids = ParseCsv(current->GetText() ? current->GetText() : "");
            chunks.push_back(chunk);
        }
    } else {
        ChunkData chunk;
        chunk.width = layerElement->IntAttribute("width");
        chunk.height = layerElement->IntAttribute("height");
        chunk.gids = ParseCsv(dataElement->GetText() ? dataElement->GetText() : "");
        chunks.push_back(chunk);
    }

    return chunks;
}

WorldTileset LoadTileset(const fs::path& mapDirectory, const XMLElement* tilesetElement) {
    const int firstGid = tilesetElement->IntAttribute("firstgid");
    const fs::path tsxPath = mapDirectory / tilesetElement->Attribute("source");

    XMLDocument document;
    if (document.LoadFile(tsxPath.string().c_str()) != XML_SUCCESS) {
        throw std::runtime_error("Failed to load TSX: " + tsxPath.string());
    }

    const XMLElement* root = document.FirstChildElement("tileset");
    if (!root) {
        throw std::runtime_error("Invalid TSX root: " + tsxPath.string());
    }

    const XMLElement* imageElement = root->FirstChildElement("image");
    if (!imageElement || !imageElement->Attribute("source")) {
        throw std::runtime_error("TSX image missing in: " + tsxPath.string());
    }

    WorldTileset tileset;
    tileset.firstGid = firstGid;
    tileset.tileWidth = root->IntAttribute("tilewidth");
    tileset.tileHeight = root->IntAttribute("tileheight");
    tileset.columns = root->IntAttribute("columns");
    tileset.tileCount = root->IntAttribute("tilecount");
    tileset.sourcePath = mapDirectory / imageElement->Attribute("source");

    if (!fs::exists(tileset.sourcePath)) {
        throw std::runtime_error("Tileset texture missing: " + tileset.sourcePath.string());
    }

    tileset.texture = LoadTexture(tileset.sourcePath.string().c_str());
    SetTextureFilter(tileset.texture, TEXTURE_FILTER_POINT);
    return tileset;
}

const WorldTileset& FindTileset(const std::vector<WorldTileset>& tilesets, int gid) {
    for (auto iterator = tilesets.rbegin(); iterator != tilesets.rend(); ++iterator) {
        if (gid >= iterator->firstGid) {
            return *iterator;
        }
    }

    throw std::runtime_error("Unable to resolve tileset for gid: " + std::to_string(gid));
}

}

WorldManager::~WorldManager() {
    UnloadWorld();
}

void WorldManager::LoadWorld(const std::string& worldId, const ManifestManager& manifestManager) {
    UnloadWorld();
    TraceLog(LOG_INFO, "Parsing world '%s'...", worldId.c_str());
    try {
        world_ = ParseWorld(manifestManager.GetWorld(worldId));
    } catch (const std::exception& exception) {
        TraceLog(LOG_ERROR, "World parse failed: %s", exception.what());
        throw;
    }
    loaded_ = true;
    TraceLog(LOG_INFO, "World parsed: %ix%i tiles, %zu layers, %zu blocking rects.",
        world_.width, world_.height, world_.layers.size(), world_.blockingRects.size());
}

void WorldManager::Update(float dt) {
    (void)dt;
}

void WorldManager::Draw(const Camera2D& camera) const {
    (void)camera;
    if (!loaded_) {
        return;
    }

    for (const WorldLayer& layer : world_.layers) {
        for (int y = 0; y < layer.height; ++y) {
            for (int x = 0; x < layer.width; ++x) {
                const int gid = layer.gids[static_cast<std::size_t>(y * layer.width + x)];
                if (gid <= 0) {
                    continue;
                }

                const WorldTileset& tileset = FindTileset(world_.tilesets, gid);
                const int localGid = gid - tileset.firstGid;
                const int sourceColumn = localGid % tileset.columns;
                const int sourceRow = localGid / tileset.columns;
                const Rectangle source {
                    static_cast<float>(sourceColumn * tileset.tileWidth),
                    static_cast<float>(sourceRow * tileset.tileHeight),
                    static_cast<float>(tileset.tileWidth),
                    static_cast<float>(tileset.tileHeight)
                };
                const Rectangle destination {
                    static_cast<float>((world_.minTileX + x) * world_.tileWidth),
                    static_cast<float>((world_.minTileY + y) * world_.tileHeight),
                    static_cast<float>(world_.tileWidth),
                    static_cast<float>(world_.tileHeight)
                };

                DrawTexturePro(tileset.texture, source, destination, Vector2 {}, 0.0f, WHITE);
            }
        }
    }
}

const std::vector<Rectangle>& WorldManager::GetBlockingRects() const {
    return world_.blockingRects;
}

Rectangle WorldManager::GetWorldBounds() const {
    return world_.bounds;
}

Vector2 WorldManager::GetPlayerSpawn() const {
    return world_.playerSpawn;
}

const std::vector<UnitSpawnManifest>& WorldManager::GetUnitSpawns() const {
    return world_.units;
}

const WorldData& WorldManager::GetWorldData() const {
    return world_;
}

WorldData WorldManager::ParseWorld(const WorldManifest& manifest) const {
    TraceLog(LOG_INFO, "Loading TMX: %s", manifest.tmxPath.string().c_str());
    XMLDocument document;
    if (document.LoadFile(manifest.tmxPath.string().c_str()) != XML_SUCCESS) {
        throw std::runtime_error("Failed to load TMX: " + manifest.tmxPath.string());
    }

    const XMLElement* mapElement = document.FirstChildElement("map");
    if (!mapElement) {
        throw std::runtime_error("Invalid TMX root in: " + manifest.tmxPath.string());
    }

    WorldData world;
    world.tileWidth = mapElement->IntAttribute("tilewidth");
    world.tileHeight = mapElement->IntAttribute("tileheight");
    world.playerSpawn = manifest.playerSpawn.position;
    world.units = manifest.units;

    const fs::path mapDirectory = manifest.tmxPath.parent_path();
    for (const XMLElement* tilesetElement = mapElement->FirstChildElement("tileset");
         tilesetElement;
         tilesetElement = tilesetElement->NextSiblingElement("tileset")) {
        world.tilesets.push_back(LoadTileset(mapDirectory, tilesetElement));
    }
    TraceLog(LOG_INFO, "Loaded %zu tilesets.", world.tilesets.size());

    std::vector<ParsedLayer> parsedLayers;
    int minTileX = std::numeric_limits<int>::max();
    int minTileY = std::numeric_limits<int>::max();
    int maxTileX = std::numeric_limits<int>::min();
    int maxTileY = std::numeric_limits<int>::min();

    for (const XMLElement* layerElement = mapElement->FirstChildElement("layer");
         layerElement;
         layerElement = layerElement->NextSiblingElement("layer")) {
        ParsedLayer parsed;
        parsed.name = layerElement->Attribute("name") ? layerElement->Attribute("name") : "";
        TraceLog(LOG_INFO, "Parsing layer '%s'...", parsed.name.c_str());
        parsed.chunks = ParseChunks(layerElement);
        TraceLog(LOG_INFO, "Layer '%s' has %zu chunks.", parsed.name.c_str(), parsed.chunks.size());

        for (const ChunkData& chunk : parsed.chunks) {
            minTileX = std::min(minTileX, chunk.x);
            minTileY = std::min(minTileY, chunk.y);
            maxTileX = std::max(maxTileX, chunk.x + chunk.width);
            maxTileY = std::max(maxTileY, chunk.y + chunk.height);
        }

        parsedLayers.push_back(std::move(parsed));
    }

    if (parsedLayers.empty()) {
        throw std::runtime_error("TMX contains no tile layers: " + manifest.tmxPath.string());
    }

    world.minTileX = minTileX;
    world.minTileY = minTileY;
    world.width = maxTileX - minTileX;
    world.height = maxTileY - minTileY;
    world.bounds = Rectangle {
        static_cast<float>(minTileX * world.tileWidth),
        static_cast<float>(minTileY * world.tileHeight),
        static_cast<float>(world.width * world.tileWidth),
        static_cast<float>(world.height * world.tileHeight)
    };
    TraceLog(LOG_INFO, "World bounds computed: min(%i,%i) size(%i,%i).",
        world.minTileX, world.minTileY, world.width, world.height);

    std::unordered_set<std::string> blocking;
    for (const std::string& layerName : manifest.blockingLayers) {
        blocking.insert(Normalize(layerName));
    }

    for (const ParsedLayer& parsed : parsedLayers) {
        WorldLayer layer;
        layer.name = parsed.name;
        layer.width = world.width;
        layer.height = world.height;
        layer.gids.assign(static_cast<std::size_t>(layer.width * layer.height), 0);

        for (const ChunkData& chunk : parsed.chunks) {
            for (int index = 0; index < static_cast<int>(chunk.gids.size()); ++index) {
                const int localX = index % chunk.width;
                const int localY = index / chunk.width;
                const int targetX = chunk.x - minTileX + localX;
                const int targetY = chunk.y - minTileY + localY;
                if (targetX < 0 || targetX >= layer.width || targetY < 0 || targetY >= layer.height) {
                    continue;
                }

                const std::size_t writeIndex = static_cast<std::size_t>(targetY * layer.width + targetX);
                layer.gids[writeIndex] = chunk.gids[static_cast<std::size_t>(index)];
            }
        }

        if (blocking.contains(Normalize(layer.name))) {
            for (int y = 0; y < layer.height; ++y) {
                for (int x = 0; x < layer.width; ++x) {
                    if (layer.gids[static_cast<std::size_t>(y * layer.width + x)] <= 0) {
                        continue;
                    }

                    world.blockingRects.push_back(Rectangle {
                        static_cast<float>((world.minTileX + x) * world.tileWidth),
                        static_cast<float>((world.minTileY + y) * world.tileHeight),
                        static_cast<float>(world.tileWidth),
                        static_cast<float>(world.tileHeight)
                    });
                }
            }
        }

        world.layers.push_back(std::move(layer));
    }

    TraceLog(LOG_INFO, "World parse finished.");

    return world;
}

void WorldManager::UnloadWorld() {
    for (WorldTileset& tileset : world_.tilesets) {
        if (tileset.texture.id != 0) {
            UnloadTexture(tileset.texture);
            tileset.texture = Texture2D {};
        }
    }

    world_ = WorldData {};
    loaded_ = false;
}
