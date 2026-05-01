#include "logic/collision.hh"

#include <algorithm>
#include <cmath>

namespace collision {

bool CheckOverlap(const Rectangle& a, const Rectangle& b) {
    return CheckCollisionRecs(a, b);
}

Rectangle MakeRectangle(Vector2 position, float width, float height) {
    return Rectangle { position.x, position.y, width, height };
}

Vector2 ResolveMovement(Vector2 currentPosition, const Rectangle& movingBounds, Vector2 delta,
    const std::vector<Rectangle>& obstacles) {
    Vector2 resolved = currentPosition;
    Rectangle trial = movingBounds;

    trial.x += delta.x;
    for (const Rectangle& obstacle : obstacles) {
        if (!CheckOverlap(trial, obstacle)) {
            continue;
        }

        if (delta.x > 0.0f) {
            trial.x = obstacle.x - trial.width;
        } else if (delta.x < 0.0f) {
            trial.x = obstacle.x + obstacle.width;
        }
    }

    resolved.x = trial.x;
    trial.y += delta.y;
    for (const Rectangle& obstacle : obstacles) {
        if (!CheckOverlap(trial, obstacle)) {
            continue;
        }

        if (delta.y > 0.0f) {
            trial.y = obstacle.y - trial.height;
        } else if (delta.y < 0.0f) {
            trial.y = obstacle.y + obstacle.height;
        }
    }

    resolved.y = trial.y;
    return resolved;
}

void SeparateDynamic(Rectangle& a, Rectangle& b, Vector2& aPosition, Vector2& bPosition) {
    if (!CheckOverlap(a, b)) {
        return;
    }

    const float overlapLeft = (a.x + a.width) - b.x;
    const float overlapRight = (b.x + b.width) - a.x;
    const float overlapTop = (a.y + a.height) - b.y;
    const float overlapBottom = (b.y + b.height) - a.y;

    const float moveX = std::min(overlapLeft, overlapRight);
    const float moveY = std::min(overlapTop, overlapBottom);

    if (moveX < moveY) {
        const float direction = (a.x < b.x) ? -1.0f : 1.0f;
        a.x += direction * moveX * 0.5f;
        b.x -= direction * moveX * 0.5f;
        aPosition.x = a.x;
        bPosition.x = b.x;
    } else {
        const float direction = (a.y < b.y) ? -1.0f : 1.0f;
        a.y += direction * moveY * 0.5f;
        b.y -= direction * moveY * 0.5f;
        aPosition.y = a.y;
        bPosition.y = b.y;
    }
}

Rectangle ExpandForward(const Rectangle& source, float range, Vector2 direction) {
    Rectangle attack = source;

    if (std::fabs(direction.x) > std::fabs(direction.y)) {
        if (direction.x >= 0.0f) {
            attack.x += source.width;
        } else {
            attack.x -= range;
        }
        attack.width = range;
        attack.height = std::max(source.height, range * 0.75f);
        attack.y -= (attack.height - source.height) * 0.5f;
        return attack;
    }

    if (direction.y >= 0.0f) {
        attack.y += source.height;
    } else {
        attack.y -= range;
    }
    attack.height = range;
    attack.width = std::max(source.width, range * 0.75f);
    attack.x -= (attack.width - source.width) * 0.5f;
    return attack;
}

Vector2 ClampPointToRect(Vector2 point, const Rectangle& bounds) {
    return Vector2 {
        std::clamp(point.x, bounds.x, bounds.x + bounds.width),
        std::clamp(point.y, bounds.y, bounds.y + bounds.height)
    };
}

}
