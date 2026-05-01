#include "logic/unit.hh"

#include <algorithm>
#include <cctype>

namespace {

std::string Normalize(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char character) {
        return static_cast<char>(std::tolower(character));
    });
    return value;
}

}

const char* DirectionToString(Direction direction) {
    switch (direction) {
    case Direction::Down:
        return "down";
    case Direction::Up:
        return "up";
    case Direction::Left:
        return "left";
    case Direction::Right:
        return "right";
    }

    return "down";
}

Direction DirectionFromString(const std::string& value) {
    const std::string normalized = Normalize(value);
    if (normalized == "up" || normalized == "back") {
        return Direction::Up;
    }

    if (normalized == "left") {
        return Direction::Left;
    }

    if (normalized == "right") {
        return Direction::Right;
    }

    return Direction::Down;
}

int DirectionToRow(Direction direction) {
    switch (direction) {
    case Direction::Down:
        return 0;
    case Direction::Up:
        return 1;
    case Direction::Left:
        return 2;
    case Direction::Right:
        return 3;
    }

    return 0;
}
