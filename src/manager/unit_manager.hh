#pragma once

#include <string>
#include <unordered_map>
#include <vector>

#include <raylib.h>

#include "logic/unit.hh"

struct AnimationManifest;
struct UnitBlueprint;
struct UnitSpawnManifest;
struct WorldManifest;
class ManifestManager;

class UnitManager {
public:
    UnitManager() = default;
    ~UnitManager();

    void SpawnFromWorld(const WorldManifest& worldManifest, const ManifestManager& manifestManager);
    void Update(float dt, const std::vector<Rectangle>& worldCollision);
    void Draw(const Camera2D& camera) const;

    const UnitInstance& GetPlayer() const;
    bool IsVictory() const;
    bool IsDefeat() const;

private:
    struct CachedTexture {
        Texture2D texture {};
        std::string key;
    };

    void Reset();
    UnitInstance CreateInstance(const UnitBlueprint& blueprint, const UnitSpawnManifest& spawn, bool isPlayer) const;
    Rectangle GetHitbox(const UnitInstance& unit) const;
    Vector2 GetCenter(const UnitInstance& unit) const;
    Vector2 FacingVector(Direction facing) const;
    const AnimationManifest& SelectAnimation(const UnitInstance& unit) const;
    const Texture2D& ResolveTexture(const UnitInstance& unit, const AnimationManifest& animation) const;
    int ResolveAnimationRow(const UnitInstance& unit, const AnimationManifest& animation) const;
    int ResolveAnimationFrame(const UnitInstance& unit, const AnimationManifest& animation) const;
    float GetAnimationDuration(const AnimationManifest& animation) const;
    void UpdateTimers(UnitInstance& unit, float dt);
    void UpdatePlayer(UnitInstance& player, float dt, const std::vector<Rectangle>& worldCollision);
    void UpdateEnemy(UnitInstance& enemy, float dt, const std::vector<Rectangle>& worldCollision);
    void ResolveUnitCollisions();
    void TryApplyAttack(UnitInstance& attacker, UnitInstance& target);
    void ApplyDamage(UnitInstance& target, int amount);
    void StartAttack(UnitInstance& unit);
    void MoveUnit(UnitInstance& unit, Vector2 desiredMovement, const std::vector<Rectangle>& worldCollision);
    void AdvanceState(UnitInstance& unit, float dt);
    CachedTexture& LoadTextureCached(const std::string& path);

    const ManifestManager* manifestManager_ = nullptr;
    const WorldManifest* worldManifest_ = nullptr;
    std::unordered_map<std::string, CachedTexture> textures_;
    UnitInstance player_ {};
    std::vector<UnitInstance> enemies_;
    bool hasPlayer_ = false;
    bool victory_ = false;
    bool defeat_ = false;
    std::uint64_t nextAttackSerial_ = 1;
};
