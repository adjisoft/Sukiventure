#include "manager/unit_manager.hh"

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include "constants.hh"
#include "logic/collision.hh"
#include "manager/manifest_manager.hh"

namespace {

Color DamageBlinkTint(float timeLeft) {
    const float phase = std::fmod(timeLeft, kBlinkIntervalSeconds * 2.0f);
    return phase < kBlinkIntervalSeconds ? WHITE : Fade(WHITE, 0.45f);
}

Vector2 NormalizeOrZero(Vector2 vector) {
    const float length = std::sqrt(vector.x * vector.x + vector.y * vector.y);
    if (length <= 0.0001f) {
        return Vector2 {};
    }

    return Vector2 { vector.x / length, vector.y / length };
}

Direction FacingFromVector(Vector2 vector, Direction fallback) {
    if (std::fabs(vector.x) < 0.001f && std::fabs(vector.y) < 0.001f) {
        return fallback;
    }

    if (std::fabs(vector.x) > std::fabs(vector.y)) {
        return vector.x >= 0.0f ? Direction::Right : Direction::Left;
    }

    return vector.y >= 0.0f ? Direction::Down : Direction::Up;
}

}

UnitManager::~UnitManager() {
    Reset();
}

void UnitManager::SpawnFromWorld(const WorldManifest& worldManifest, const ManifestManager& manifestManager) {
    Reset();
    manifestManager_ = &manifestManager;
    worldManifest_ = &worldManifest;

    TraceLog(LOG_INFO, "Spawning player unit '%s'...", worldManifest.playerSpawn.unitId.c_str());
    player_ = CreateInstance(manifestManager.GetUnit(worldManifest.playerSpawn.unitId), worldManifest.playerSpawn, true);
    hasPlayer_ = true;

    for (const UnitSpawnManifest& spawn : worldManifest.units) {
        TraceLog(LOG_INFO, "Spawning enemy unit '%s'...", spawn.unitId.c_str());
        enemies_.push_back(CreateInstance(manifestManager.GetUnit(spawn.unitId), spawn, false));
    }

    TraceLog(LOG_INFO, "Spawn complete: %zu enemies.", enemies_.size());
}

void UnitManager::Update(float dt, const std::vector<Rectangle>& worldCollision) {
    if (!hasPlayer_) {
        return;
    }

    victory_ = false;
    defeat_ = false;

    UpdatePlayer(player_, dt, worldCollision);
    for (UnitInstance& enemy : enemies_) {
        UpdateEnemy(enemy, dt, worldCollision);
    }

    ResolveUnitCollisions();

    bool anyAliveEnemy = false;
    for (UnitInstance& enemy : enemies_) {
        if (enemy.state != UnitState::Dead) {
            anyAliveEnemy = true;
        }
    }

    victory_ = !anyAliveEnemy;
    defeat_ = player_.state == UnitState::Dead;
}

void UnitManager::Draw(const Camera2D& camera) const {
    (void)camera;
    if (!hasPlayer_) {
        return;
    }

    auto drawUnit = [&](const UnitInstance& unit) {
        const AnimationManifest& animation = SelectAnimation(unit);
        const Texture2D& texture = ResolveTexture(unit, animation);
        const int frame = ResolveAnimationFrame(unit, animation);
        const int row = ResolveAnimationRow(unit, animation);
        const Rectangle source {
            static_cast<float>(frame * animation.frameWidth),
            static_cast<float>(row * animation.frameHeight),
            static_cast<float>(animation.frameWidth),
            static_cast<float>(animation.frameHeight)
        };

        const float drawWidth = animation.frameWidth * unit.blueprint->drawScale;
        const float drawHeight = animation.frameHeight * unit.blueprint->drawScale;
        const Rectangle hitbox = GetHitbox(unit);
        const Vector2 position {
            hitbox.x + (hitbox.width - drawWidth) * 0.5f,
            hitbox.y + hitbox.height - drawHeight
        };

        const Color tint = unit.invulnerabilityTimer > 0.0f ? DamageBlinkTint(unit.invulnerabilityTimer) : WHITE;
        DrawTexturePro(texture, source, Rectangle { position.x, position.y, drawWidth, drawHeight }, Vector2 {}, 0.0f, tint);

        if (unit.state != UnitState::Dead) {
            const float healthRatio = static_cast<float>(unit.hp) / static_cast<float>(unit.blueprint->maxHp);
            const float barWidth = std::max(hitbox.width + 12.0f, 36.0f);
            const Vector2 barPos { hitbox.x + hitbox.width * 0.5f - barWidth * 0.5f, hitbox.y - 10.0f };
            DrawRectangleRounded(Rectangle { barPos.x, barPos.y, barWidth, 5.0f }, 0.4f, 4, Fade(BLACK, 0.55f));
            DrawRectangleRounded(Rectangle { barPos.x, barPos.y, barWidth * healthRatio, 5.0f }, 0.4f, 4,
                unit.isPlayer ? Color { 77, 199, 103, 255 } : Color { 220, 72, 63, 255 });
        }
    };

    drawUnit(player_);
    for (const UnitInstance& enemy : enemies_) {
        drawUnit(enemy);
    }
}

const UnitInstance& UnitManager::GetPlayer() const {
    return player_;
}

bool UnitManager::IsVictory() const {
    return victory_;
}

bool UnitManager::IsDefeat() const {
    return defeat_;
}

void UnitManager::Reset() {
    for (auto& [key, cached] : textures_) {
        (void)key;
        if (cached.texture.id != 0) {
            UnloadTexture(cached.texture);
        }
    }

    textures_.clear();
    player_ = UnitInstance {};
    enemies_.clear();
    hasPlayer_ = false;
    victory_ = false;
    defeat_ = false;
    manifestManager_ = nullptr;
    worldManifest_ = nullptr;
    nextAttackSerial_ = 1;
}

UnitInstance UnitManager::CreateInstance(const UnitBlueprint& blueprint, const UnitSpawnManifest& spawn, bool isPlayer) const {
    UnitInstance unit;
    unit.blueprint = &blueprint;
    unit.position = spawn.position;
    unit.facing = DirectionFromString(spawn.facing);
    unit.state = UnitState::Idle;
    unit.hp = blueprint.maxHp;
    unit.isPlayer = isPlayer;
    return unit;
}

Rectangle UnitManager::GetHitbox(const UnitInstance& unit) const {
    return collision::MakeRectangle(unit.position, unit.blueprint->hitbox.width, unit.blueprint->hitbox.height);
}

Vector2 UnitManager::GetCenter(const UnitInstance& unit) const {
    return Vector2 {
        unit.position.x + unit.blueprint->hitbox.width * 0.5f,
        unit.position.y + unit.blueprint->hitbox.height * 0.5f
    };
}

Vector2 UnitManager::FacingVector(Direction facing) const {
    switch (facing) {
    case Direction::Down:
        return Vector2 { 0.0f, 1.0f };
    case Direction::Up:
        return Vector2 { 0.0f, -1.0f };
    case Direction::Left:
        return Vector2 { -1.0f, 0.0f };
    case Direction::Right:
        return Vector2 { 1.0f, 0.0f };
    }

    return Vector2 { 0.0f, 1.0f };
}

const AnimationManifest& UnitManager::SelectAnimation(const UnitInstance& unit) const {
    const auto& animations = unit.blueprint->animations;

    switch (unit.state) {
    case UnitState::Move:
        return animations.at("run");
    case UnitState::Attack:
        if (unit.isPlayer) {
            return animations.at(unit.alternateAttack ? "attack1" : "attack2");
        }
        return animations.at("attack");
    case UnitState::Hurt:
        if (animations.contains("hurt")) {
            return animations.at("hurt");
        }
        return animations.at("idle");
    case UnitState::Dead:
        if (animations.contains("death")) {
            return animations.at("death");
        }
        return animations.at("idle");
    case UnitState::Idle:
    default:
        return animations.at("idle");
    }
}

const Texture2D& UnitManager::ResolveTexture(const UnitInstance& unit, const AnimationManifest& animation) const {
    if (!animation.directionalTextures.empty()) {
        const auto iterator = animation.directionalTextures.find(DirectionToString(unit.facing));
        if (iterator == animation.directionalTextures.end()) {
            throw std::runtime_error("Directional texture missing for " + std::string(DirectionToString(unit.facing)));
        }

        return const_cast<UnitManager*>(this)->LoadTextureCached(iterator->second.string()).texture;
    }

    return const_cast<UnitManager*>(this)->LoadTextureCached(animation.texture.string()).texture;
}

int UnitManager::ResolveAnimationRow(const UnitInstance& unit, const AnimationManifest& animation) const {
    if (animation.rowsByDirection.empty()) {
        return 0;
    }

    const auto iterator = animation.rowsByDirection.find(DirectionToString(unit.facing));
    if (iterator == animation.rowsByDirection.end()) {
        return DirectionToRow(unit.facing);
    }

    return iterator->second;
}

int UnitManager::ResolveAnimationFrame(const UnitInstance& unit, const AnimationManifest& animation) const {
    if (animation.frames <= 1 || animation.fps <= 0) {
        return 0;
    }

    const int frame = static_cast<int>(unit.animationTimer * static_cast<float>(animation.fps));
    if (animation.loop) {
        return frame % animation.frames;
    }

    return std::min(frame, animation.frames - 1);
}

float UnitManager::GetAnimationDuration(const AnimationManifest& animation) const {
    if (animation.fps <= 0) {
        return 0.0f;
    }

    return static_cast<float>(animation.frames) / static_cast<float>(animation.fps);
}

void UnitManager::UpdateTimers(UnitInstance& unit, float dt) {
    unit.animationTimer += dt;
    unit.attackCooldownRemaining = std::max(0.0f, unit.attackCooldownRemaining - dt);
    unit.invulnerabilityTimer = std::max(0.0f, unit.invulnerabilityTimer - dt);
}

void UnitManager::UpdatePlayer(UnitInstance& player, float dt, const std::vector<Rectangle>& worldCollision) {
    UpdateTimers(player, dt);
    AdvanceState(player, dt);

    if (player.state == UnitState::Dead) {
        return;
    }

    Vector2 movement {};
    if (player.state != UnitState::Attack && player.state != UnitState::Hurt) {
        if (IsKeyDown(KEY_W) || IsKeyDown(KEY_UP)) {
            movement.y -= 1.0f;
        }
        if (IsKeyDown(KEY_S) || IsKeyDown(KEY_DOWN)) {
            movement.y += 1.0f;
        }
        if (IsKeyDown(KEY_A) || IsKeyDown(KEY_LEFT)) {
            movement.x -= 1.0f;
        }
        if (IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT)) {
            movement.x += 1.0f;
        }

        movement = NormalizeOrZero(movement);
        if (movement.x != 0.0f || movement.y != 0.0f) {
            player.facing = FacingFromVector(movement, player.facing);
            MoveUnit(player, Vector2 { movement.x * player.blueprint->moveSpeed * dt, movement.y * player.blueprint->moveSpeed * dt },
                worldCollision);
            if (player.state == UnitState::Idle) {
                player.state = UnitState::Move;
            }
        } else if (player.state == UnitState::Move) {
            player.state = UnitState::Idle;
            player.animationTimer = 0.0f;
        }
    }

    if (IsKeyPressed(KEY_SPACE) && player.attackCooldownRemaining <= 0.0f
        && player.state != UnitState::Attack && player.state != UnitState::Hurt) {
        StartAttack(player);
    }

    for (UnitInstance& enemy : enemies_) {
        TryApplyAttack(player, enemy);
    }
}

void UnitManager::UpdateEnemy(UnitInstance& enemy, float dt, const std::vector<Rectangle>& worldCollision) {
    UpdateTimers(enemy, dt);
    AdvanceState(enemy, dt);

    if (enemy.state == UnitState::Dead || player_.state == UnitState::Dead) {
        return;
    }

    const Vector2 toPlayer { GetCenter(player_).x - GetCenter(enemy).x, GetCenter(player_).y - GetCenter(enemy).y };
    const Vector2 direction = NormalizeOrZero(toPlayer);
    const float distance = std::sqrt(toPlayer.x * toPlayer.x + toPlayer.y * toPlayer.y);

    if (enemy.state != UnitState::Attack && enemy.state != UnitState::Hurt) {
        enemy.facing = FacingFromVector(direction, enemy.facing);
        const float attackThreshold = enemy.blueprint->attackRange + player_.blueprint->hitbox.width * 0.5f;

        if (distance <= attackThreshold && enemy.attackCooldownRemaining <= 0.0f) {
            StartAttack(enemy);
        } else if (distance > attackThreshold * 0.8f) {
            MoveUnit(enemy,
                Vector2 { direction.x * enemy.blueprint->moveSpeed * dt, direction.y * enemy.blueprint->moveSpeed * dt },
                worldCollision);
            if (enemy.state == UnitState::Idle) {
                enemy.state = UnitState::Move;
            }
        } else if (enemy.state == UnitState::Move) {
            enemy.state = UnitState::Idle;
            enemy.animationTimer = 0.0f;
        }
    }

    TryApplyAttack(enemy, player_);
}

void UnitManager::ResolveUnitCollisions() {
    Rectangle playerHitbox = GetHitbox(player_);
    for (UnitInstance& enemy : enemies_) {
        if (enemy.state == UnitState::Dead) {
            continue;
        }

        Rectangle enemyHitbox = GetHitbox(enemy);
        collision::SeparateDynamic(playerHitbox, enemyHitbox, player_.position, enemy.position);
        playerHitbox = GetHitbox(player_);
    }
}

void UnitManager::TryApplyAttack(UnitInstance& attacker, UnitInstance& target) {
    if (attacker.state != UnitState::Attack || attacker.attackApplied || target.state == UnitState::Dead) {
        return;
    }

    if (attacker.attackTimer < attacker.blueprint->attackWindup) {
        return;
    }

    const Rectangle attackHitbox = collision::ExpandForward(
        GetHitbox(attacker),
        attacker.blueprint->attackRange,
        FacingVector(attacker.facing));

    if (collision::CheckOverlap(attackHitbox, GetHitbox(target))) {
        ApplyDamage(target, attacker.blueprint->contactDamage);
    }

    attacker.attackApplied = true;
}

void UnitManager::ApplyDamage(UnitInstance& target, int amount) {
    if (target.invulnerabilityTimer > 0.0f || target.state == UnitState::Dead) {
        return;
    }

    target.hp = std::max(0, target.hp - amount);
    target.invulnerabilityTimer = target.blueprint->invulnerabilityDuration;
    target.animationTimer = 0.0f;

    if (target.hp == 0) {
        target.state = UnitState::Dead;
        target.deathTimer = 0.0f;
        return;
    }

    if (!target.isPlayer && target.blueprint->animations.contains("hurt")) {
        target.state = UnitState::Hurt;
        target.hurtTimer = target.blueprint->hitStunDuration;
    }
}

void UnitManager::StartAttack(UnitInstance& unit) {
    unit.state = UnitState::Attack;
    unit.attackTimer = 0.0f;
    unit.attackCooldownRemaining = unit.blueprint->attackCooldown;
    unit.attackApplied = false;
    unit.animationTimer = 0.0f;
    if (unit.isPlayer) {
        unit.alternateAttack = !unit.alternateAttack;
    }
}

void UnitManager::MoveUnit(UnitInstance& unit, Vector2 desiredMovement, const std::vector<Rectangle>& worldCollision) {
    const Rectangle hitbox = GetHitbox(unit);
    unit.position = collision::ResolveMovement(unit.position, hitbox, desiredMovement, worldCollision);
}

void UnitManager::AdvanceState(UnitInstance& unit, float dt) {
    if (unit.state == UnitState::Attack) {
        unit.attackTimer += dt;
        if (unit.attackTimer >= GetAnimationDuration(SelectAnimation(unit))) {
            unit.state = UnitState::Idle;
            unit.animationTimer = 0.0f;
            unit.attackTimer = 0.0f;
            unit.attackApplied = false;
        }
        return;
    }

    if (unit.state == UnitState::Hurt) {
        unit.hurtTimer = std::max(0.0f, unit.hurtTimer - dt);
        if (unit.hurtTimer <= 0.0f) {
            unit.state = UnitState::Idle;
            unit.animationTimer = 0.0f;
        }
        return;
    }

    if (unit.state == UnitState::Dead) {
        unit.deathTimer += dt;
    }
}

UnitManager::CachedTexture& UnitManager::LoadTextureCached(const std::string& path) {
    auto iterator = textures_.find(path);
    if (iterator != textures_.end()) {
        return iterator->second;
    }

    if (!FileExists(path.c_str())) {
        throw std::runtime_error("Texture not found: " + path);
    }

    CachedTexture cached;
    cached.key = path;
    cached.texture = LoadTexture(path.c_str());
    SetTextureFilter(cached.texture, TEXTURE_FILTER_POINT);

    auto [inserted, success] = textures_.emplace(path, cached);
    (void)success;
    return inserted->second;
}
