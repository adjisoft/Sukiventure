#pragma once

#include <vector>

#include <raylib.h>

namespace collision {

bool CheckOverlap(const Rectangle& a, const Rectangle& b);
Rectangle MakeRectangle(Vector2 position, float width, float height);
Vector2 ResolveMovement(Vector2 currentPosition, const Rectangle& movingBounds, Vector2 delta,
    const std::vector<Rectangle>& obstacles);
void SeparateDynamic(Rectangle& a, Rectangle& b, Vector2& aPosition, Vector2& bPosition);
Rectangle ExpandForward(const Rectangle& source, float range, Vector2 direction);
Vector2 ClampPointToRect(Vector2 point, const Rectangle& bounds);

}
