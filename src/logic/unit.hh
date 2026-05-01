#pragma once

#include <cstdint>
#include <string>

#include <raylib.h>

struct UnitBlueprint;

enum class Direction {
    Down,
    Up,
    Left,
    Right
};

enum class UnitState {
    Idle,
    Move,
    Attack,
    Hurt,
    Dead
};

struct UnitInstance {
    const UnitBlueprint* blueprint = nullptr;
    Vector2 position {};
    Direction facing = Direction::Down;
    UnitState state = UnitState::Idle;
    int hp = 0;
    float attackCooldownRemaining = 0.0f;
    float attackTimer = 0.0f;
    float hurtTimer = 0.0f;
    float invulnerabilityTimer = 0.0f;
    float animationTimer = 0.0f;
    float deathTimer = 0.0f;
    bool attackApplied = false;
    bool alternateAttack = false;
    bool active = true;
    bool isPlayer = false;
    std::uint64_t attackSerial = 0;
};

const char* DirectionToString(Direction direction);
Direction DirectionFromString(const std::string& value);
int DirectionToRow(Direction direction);
