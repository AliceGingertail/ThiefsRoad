#include "scene.h"

#include "furnitures/furniture.h"
#include <raymath.h>

#include <algorithm>
#include <cmath>
#include <utility>

namespace thiefs_road::scene {
namespace {

constexpr Rectangle path{612, 253, 62, 138};
constexpr Rectangle walls[]{
    {310, 376, 302, 12}, {674, 376, 316, 12}, {310, 388, 12, 438},
    {978, 388, 12, 438}, {310, 826, 680, 12}, {322, 618, 139, 12},
    {517, 618, 213, 12}, {808, 618, 170, 12}, {639, 630, 12, 196},
};
constexpr Rectangle fence[]{
    {144, 305, 462, 7}, {680, 305, 476, 7}, {144, 312, 7, 628}, {1149, 312, 7, 628}, {151, 933, 998, 7},
};

void planks(Rectangle area, Color floor) {
    DrawRectangleRec(area, floor);
    const Color grain = ColorBrightness(floor, -.15F);
    const int left = static_cast<int>(area.x);
    const int right = static_cast<int>(area.x + area.width);
    for (int y = static_cast<int>(area.y) + 11; y < area.y + area.height; y += 11) {
        DrawLine(left, y, right, y, grain);
        for (int x = left + 8 + (y * 17) % 57; x < right; x += 69) {
            DrawLine(x, y - 10, x, y, grain);
        }
    }
}

void rug(Rectangle area, Color wool, Color thread) {
    DrawRectangleRec(area, wool);
    DrawRectangleLinesEx({area.x + 3, area.y + 3, area.width - 6, area.height - 6}, 2, thread);
    for (int y = static_cast<int>(area.y + 10); y < area.y + area.height - 8; y += 8) {
        DrawLine(static_cast<int>(area.x + 8), y, static_cast<int>(area.x + area.width - 8), y, ColorBrightness(wool, .09F));
    }
}

}  // namespace

Level::Level() : _windows{{
    {{777, 376, 84, 12}, {0, -1}},
    {{978, 430, 12, 72}, {1, 0}},
    {{978, 536, 12, 65}, {1, 0}},
    {{310, 695, 12, 64}, {-1, 0}},
    {{978, 701, 12, 67}, {1, 0}},
    {{486, 826, 72, 12}, {0, 1}},
    {{741, 826, 78, 12}, {0, 1}},
}} {
    constexpr unsigned fence_layers = engine::sight | engine::interaction;
    _blocks.reserve(64);
    _walls.reserve(std::size(walls) + _windows.size());
    for (const Rectangle wall : walls) add_wall(wall);
    auto aperture = _apertures.begin();
    for (const auto& window : _windows) {
        _blocks.push_back(window.collider());
        aperture = std::ranges::copy(window.apertures(), aperture).out;
    }
    for (const Rectangle railing : fence) _blocks.push_back({railing, fence_layers});
    for (const Rectangle edge : {Rectangle{0, 55, 1300, 20}, {0, 965, 1300, 20}, {0, 75, 20, 890}, {1280, 75, 20, 890}}) {
        _blocks.push_back({edge, fence_layers});
    }
    for (const auto& furniture : furnishings()) _blocks.push_back(furniture.collider());
    _car_index = _blocks.size();
    _blocks.push_back(_car.collider());
    _static_count = _blocks.size();
    update_colliders();
}

void Level::add_wall(Rectangle wall) {
    const bool horizontal = wall.width > wall.height;
    std::vector<std::pair<float, float>> openings;
    for (const auto& window : _windows) {
        const Rectangle cut = GetCollisionRec(wall, window.frame());
        if (cut.width > 0 && cut.height > 0) {
            openings.emplace_back(horizontal ? cut.x : cut.y, horizontal ? cut.x + cut.width : cut.y + cut.height);
        }
    }
    std::ranges::sort(openings);
    float cursor = horizontal ? wall.x : wall.y;
    const auto add_segment = [&](float end) {
        if (end <= cursor) return;
        const Rectangle segment = horizontal ? Rectangle{cursor, wall.y, end - cursor, wall.height}
                                             : Rectangle{wall.x, cursor, wall.width, end - cursor};
        _walls.push_back(segment);
        _blocks.push_back({segment});
    };
    for (const auto& [start, end] : openings) {
        add_segment(start);
        cursor = std::max(cursor, end);
    }
    add_segment(horizontal ? wall.x + wall.width : wall.y + wall.height);
}

void Level::reset() {
    _car.reset();
    _blocks[_car_index] = _car.collider();
    for (auto& door : _doors) door.reset();
    update_colliders();
}

void Level::update_car(float seconds, Vector2 player) {
    _car.update(seconds, player);
    // Тень движется за машиной и исчезает вместе с ней за краем кадра.
    _blocks[_car_index] = _car.collider();
}

OpenedDoors Level::update_doors(std::span<const Vector2> occupants, float seconds) {
    // Игрок и жилец могут открыть разные двери в одном кадре.
    auto& [entrance, bedroom_door] = _doors;
    OpenedDoors opened;
    if (entrance.update(seconds, occupants)) opened._entrance = entrance.doorway_center();
    if (bedroom_door.update(seconds, occupants)) opened._bedroom = bedroom_door.doorway_center();
    update_colliders();
    return opened;
}

void Level::update_colliders() {
    _blocks.resize(_static_count);
    for (const auto& door : _doors) _blocks.push_back(door.collider());
}

void Level::draw_floor() const {
    DrawRectangle(-700, -700, 2700, 2400, {30, 44, 57, 255});
    DrawRectangle(0, 75, 1300, 890, {45, 63, 75, 255});
    DrawRectangle(0, 103, 1300, 189, {96, 107, 122, 255});
    DrawRectangle(0, 130, 1300, 125, {60, 70, 86, 255});
    DrawRectangle(0, 128, 1300, 2, {138, 150, 155, 255});
    DrawRectangle(0, 255, 1300, 2, {138, 150, 155, 255});
    for (int x = 18; x < 1300; x += 92) DrawRectangle(x, 188, 50, 3, {176, 154, 120, 255});
    for (int x = 0; x < 1300; x += 39) {
        DrawLine(x, 108, x, 127, {76, 90, 107, 255});
        DrawLine(x, 260, x, 287, {76, 90, 107, 255});
    }
    for (int y = 142; y < 246; y += 17) DrawRectangle(756, y, 35, 7, {146, 153, 167, 255});
    DrawRectangle(151, 312, 998, 621, {65, 87, 93, 255});
    DrawRectangleLines(156, 318, 986, 609, {53, 76, 80, 255});
    DrawRectangle(286, 352, 728, 512, {83, 100, 105, 255});
    DrawRectangle(297, 363, 706, 490, {66, 83, 93, 255});
    DrawRectangleRec(path, {116, 128, 141, 255});
    for (int y = 262; y < 380; y += 19) DrawLine(612, y, 673, y, {83, 99, 110, 255});
    for (int i = 0; i < 310; ++i) {
        const int x = 153 + (i * 181) % 994;
        const int y = 313 + (i * 113) % 618;
        if ((x < 286 || x > 1014 || y < 352 || y > 864) && !CheckCollisionPointRec({float(x), float(y)}, path)) {
            DrawLine(x, y, x + 3 + i % 7, y - 2 - i % 3, i % 4 == 0 ? Color{80, 101, 98, 255} : Color{54, 76, 83, 255});
        }
    }
    constexpr Vector2 shrubs[]{{198, 359}, {245, 351}, {195, 514}, {231, 779}, {271, 884}, {568, 890},
                              {963, 890}, {1064, 817}, {1101, 675}, {1068, 396}, {1099, 360}, {520, 353}, {754, 346}, {789, 348}};
    for (const auto shrub : shrubs) {
        const float radius = 16 + float(int(shrub.x) % 14);
        DrawCircleV(Vector2Add(shrub, {5, 7}), radius, {37, 56, 64, 255});
        DrawCircleV(shrub, radius, {55, 87, 85, 255});
        for (int i = 0; i < 7; ++i) {
            const Vector2 offset = Vector2Rotate({radius * .55F, 0}, i * 2.4F);
            DrawCircleV(Vector2Add(shrub, offset), radius * (.26F + .03F * (i % 3)),
                        i % 2 == 0 ? Color{82, 110, 99, 255} : Color{66, 99, 93, 255});
        }
    }
    planks(lounge, {106, 87, 93, 255});
    planks(bedroom, {91, 81, 95, 255});
    DrawRectangleRec(kitchen, {91, 107, 117, 255});
    for (int x = 651; x < 978; x += 19) {
        for (int y = 630; y < 826; y += 19) {
            DrawRectangle(x + 1, y + 1, std::min(18, 977 - x), std::min(18, 825 - y),
                          ((x - 651 + y - 630) / 19) % 2 ? Color{113, 132, 145, 255} : Color{98, 117, 132, 255});
        }
    }
    rug({345, 479, 175, 109}, {115, 81, 103, 255}, {175, 120, 133, 255});
    rug({495, 743, 56, 70}, {85, 94, 120, 255}, {125, 133, 157, 255});
}

void Level::draw_objects() const {
    for (const auto& furnishing : furnishings()) furnishing.draw();
    for (const Rectangle wall : _walls) {
        DrawRectangleRec({wall.x + 3, wall.y + 5, wall.width, wall.height}, {38, 39, 53, 255});
        DrawRectangleRec(wall, {133, 131, 151, 255});
        DrawRectangleLinesEx(wall, 2, {82, 85, 108, 255});
    }
    for (const auto& window : _windows) window.draw();
    for (const Rectangle railing : fence) {
        DrawRectangleRec(railing, {89, 104, 117, 255});
        const bool horizontal = railing.width > railing.height;
        for (int i = 0; i < (horizontal ? railing.width : railing.height); i += 29) {
            DrawRectangleRec({railing.x + (horizontal ? i : -1), railing.y + (horizontal ? -1 : i), 9, 9},
                             {130, 136, 148, 255});
        }
    }
    for (const auto& door : _doors) door.draw();
    _car.draw();
}

}  // namespace thiefs_road::scene
