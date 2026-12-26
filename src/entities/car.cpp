#include "car.h"

#include <raymath.h>
#include <rlgl.h>

#include <algorithm>
#include <cmath>

namespace thiefs_road::scene {
namespace {

constexpr float half_width = 28;
constexpr float door_time = .55F;
constexpr float acceleration = 490.F;
constexpr Color outline{36, 36, 47, 255};
constexpr Color rubber{48, 49, 60, 255};
constexpr Color trim{78, 84, 98, 255};
constexpr Color steel{154, 164, 177, 255};
constexpr Color edge{192, 201, 209, 255};

// Все размеры заданы относительно центра машины, нос направлен вправо.
// При отражении детали на другой борт меняется порядок обхода вершин.
void panel(Vector2 a, Vector2 b, Vector2 c, Vector2 d, Color color) {
    if ((b.x - a.x) * (c.y - a.y) > (b.y - a.y) * (c.x - a.x)) std::swap(b, d);
    const Vector2 points[]{a, b, c, d};
    DrawTriangleFan(points, 4, color);
}

void body() {
    DrawRectangleRounded({-64, -22, 135, 54}, .44F, 6, {23, 26, 40, 145});
    for (float side : {-1.F, 1.F}) {
        for (float axle : {-43.F, 43.F}) {
            DrawRectangleRounded({axle - 10, side * 24 - 4, 20, 8}, .55F, 4, outline);
        }
    }

    DrawRectangleRounded({-67, -25, 134, 50}, .36F, 6, outline);
    DrawRectangleRounded({-65, -23, 130, 46}, .32F, 6, trim);
    DrawRectangleRounded({-61, -22, 122, 44}, .25F, 5, steel);
    for (float s : {-1.F, 1.F}) {
        // Узкая поясная линия и отогнутые кромки передних крыльев.
        panel({-60, 19 * s}, {-54, 25 * s}, {50, 25 * s}, {62, 19 * s}, trim);
        panel({-59, 18 * s}, {-53, 23 * s}, {49, 23 * s}, {61, 18 * s}, s < 0 ? edge : steel);
        DrawLineEx({-51, 24 * s}, {50, 24 * s}, 1, rubber);
        DrawLineEx({32, 19 * s}, {59, 18 * s}, 1, trim);
        DrawLineEx({32, 18 * s}, {58, 17 * s}, .8F, edge);
        DrawLineEx({-58, 18 * s}, {-24, 21 * s}, 1, trim);

        // Две пары фар в общей чёрной рамке и секционные задние фонари.
        DrawRectangleRounded({61, 12 * s - 8, 5, 16}, .32F, 3, outline);
        for (float y : {8.5F, 15.5F}) {
            DrawRectangleRec({62, y * s - 2.9F, 3, 5.8F}, {222, 215, 187, 255});
        }
        DrawRectangleRec({-66, 12 * s - 8, 5, 16}, outline);
        for (float y : {7.F, 12.F, 17.F}) {
            DrawRectangleRec({-65, y * s - 2, 3, 4}, y == 17 ? Color{201, 134, 83, 255} : Color{169, 68, 70, 255});
        }
    }
    DrawRectangleRec({-65, -3, 3, 6}, {173, 168, 146, 255});
    // Две грани капота, лючок и тонкие стыки панелей.
    panel({28, -17}, {59, -16}, {59, -8}, {29, -4}, {169, 179, 191, 255});
    panel({28, 13}, {59, 9}, {59, 16}, {28, 17}, {141, 152, 167, 255});
    DrawRectangleLinesEx({40, -15, 11, 6}, .8F, {119, 130, 145, 255});
    DrawLineEx({59, -16}, {59, 16}, .8F, trim);

    // Задние жалюзи расширяются к корме.
    panel({-57, -17}, {-24, -14}, {-24, 14}, {-57, 17}, outline);
    for (int i = 0; i < 7; ++i) {
        const float x = -55 + 4.5F * i;
        const float h = 15.5F - .4F * i;
        DrawRectangleRec({x, -h, 3.2F, h * 2}, rubber);
        DrawLineEx({x, -h}, {x, h}, 1.15F, trim);
    }
    DrawLineEx({-56, 0}, {-24, 0}, 1.2F, outline);
    DrawRectangleRounded({-24, -21, 39, 42}, .2F, 5, outline);
    for (float s : {-1.F, 1.F}) {
        DrawRectangleRounded({-20, 10 * s - 6, 22, 12}, .48F, 4, {73, 71, 79, 255});
        DrawRectangleRounded({-19, 10 * s - 5, 6, 10}, .48F, 4, {102, 98, 102, 255});
        DrawLineEx({-10, 10 * s}, {0, 10 * s}, 1, trim);
    }
    DrawCircleLinesV({6, -10}, 4.5F, trim);
    DrawRectangleRec({-24, -2, 38, 4}, trim);
    DrawRectangleRec({-23, -1, 36, 2}, steel);
}

void windshield(bool night) {
    if (!night) panel({9, -15}, {29, -20}, {29, 20}, {9, 15}, outline);
    const unsigned char shade = night ? 39 : 83;
    panel({11, -13}, {27, -18}, {27, 18}, {11, 13}, {shade, shade, shade, 255});
    panel({11, 2}, {23, -16.5F}, {26, -17.5F}, {11, 6}, {204, 207, 210, 41});
    DrawLineEx({12, 10}, {26, -12}, .9F, {212, 216, 218, 48});
    DrawLineEx({26, -15}, {24, 4}, .9F, {24, 25, 31, 175});
}

float sill_position(float lift) { return 23 + 15 * lift; }

// Свет на свободной полосе дороги появляется только после посадки.
// У фары пучок узкий и яркий, к краям и вдаль плавно затухает.
void headlight(float side) {
    const auto vertex = [side](float distance, float cross) {
        const float strength = (1 - distance) * (1 - distance) * (1 - std::abs(cross));
        rlColor4ub(255, 232, 181, static_cast<unsigned char>(115 * strength));
        rlVertex2f(65 + distance * 190, side * (12 + distance * 11) + cross * (8 + 39 * distance));
    };
    rlBegin(RL_TRIANGLES);
    // Секции вдоль луча сохраняют его яркую ось при расширении пучка.
    constexpr int sections = 12;
    for (int i = 0; i < sections; ++i) {
        const float a = float(i) / sections;
        const float b = float(i + 1) / sections;
        for (float cross : {-1.F, 0.F}) {
            vertex(a, cross);
            vertex(a, cross + 1);
            vertex(b, cross + 1);
            vertex(a, cross);
            vertex(b, cross + 1);
            vertex(b, cross);
        }
    }
    rlEnd();
}

void wing(float side, float lift, bool night) {
    // При подъёме наружная часть двери выходит за борт. Верхняя панель
    // видна под более острым углом и укорачивается в проекции.
    const float inner = 2 + 19 * lift;
    const float roof = 13 + 13 * lift;
    const float sill = sill_position(lift);
    const auto p = [side](float x, float y) { return Vector2{x, side * y}; };
    if (!night) {
        for (float x : {-18.F, 5.F}) {
            DrawLineEx(p(x, 2), p(x - 2 * lift, inner), 2.5F, rubber);
            DrawLineEx(p(x, 3), p(x - 2 * lift, inner), 1, steel);
        }
        panel(p(-24, inner), p(10, inner), p(10, roof), p(-24, roof), trim);
        panel(p(-22, inner), p(9, inner), p(9, roof), p(-22, roof), side < 0 ? Color{171, 181, 193, 255} : steel);
        DrawLineEx(p(-21, inner + .8F), p(8, inner + .8F), .8F, edge);
        panel(p(-24, roof), p(10, roof), p(26, sill), p(-27, sill), outline);
        DrawLineEx(p(-26, sill), p(26, sill), 2, steel);
        DrawLineEx(p(-21, sill), p(-14, sill), 1.4F, rubber);
        DrawLineEx(p(20, sill - 1), p(19, sill + 5), 2, outline);
        DrawRectangleRounded({15, side * (sill + 5) - 2, 8, 4}, .8F, 4, outline);
        DrawRectangleRounded({16, side * (sill + 5) - 1, 6, 2}, .8F, 4, steel);
    }
    const unsigned char shade = night ? 33 : 68;
    panel(p(-22, roof + 1), p(9, roof + 1), p(20, sill - 2), p(-24, sill - 2), {shade, shade, shade, 255});
    DrawLineEx(p(5, roof + 1), p(11, sill - 2), 1.35F, rubber);
    DrawLineEx(p(-20, sill - 4), p(9, sill - 4), .75F, {164, 164, 164, 105});
}

}  // namespace

Car::Car(Vector2 parking_spot) : SolidEntity(parking_spot), _parking_spot(parking_spot) {}

engine::Block Car::collider() const {
    // Поднятые двери находятся над персонажами и проход не перекрывают.
    return {{_position.x - 64, _position.y - 24, 128, 48}, engine::sight | engine::shadow, 0, 60};
}

void Car::reset() {
    _position = _parking_spot;
    _stage = Stage::parked;
    _side = 0;
    _lift = 0;
    _drive_time = 0;
}

void Car::update(float seconds, Vector2 player) {
    if (_stage == Stage::parked) {
        const Vector2 offset = Vector2Subtract(player, _position);
        const float side = std::copysign(1.F, offset.y);
        const Vector2 from_door{offset.x, offset.y - side * half_width};
        _side = Vector2LengthSqr(from_door) <= 51 * 51 ? side : 0.F;
    }
    // Знак подъёма задаёт сторону машины. При смене стороны первая
    // дверь обязательно пройдёт через ноль до подъёма второй.
    const float target = inside() ? 0.F : _side;
    const float step = seconds / door_time;
    _lift += std::clamp(target - _lift, -step, step);

    if (_stage == Stage::boarding && _lift == _side && Vector2DistanceSqr(player, seat()) < 1) {
        _stage = Stage::closing;
    } else if (_stage == Stage::closing && _lift == 0) {
        _stage = Stage::driving;
    } else if (_stage == Stage::driving) {
        // Разгон от стоянки с постоянным ускорением, без зависимости от FPS.
        _drive_time += seconds;
        _position.x = _parking_spot.x + .5F * acceleration * _drive_time * _drive_time;
    }
}

bool Car::near_door() const {
    return _stage == Stage::parked && _side != 0;
}

bool Car::door_at(Vector2 cursor) const {
    if (!near_door() || _side * _lift < 0) return false;
    const Vector2 offset = Vector2Subtract(cursor, _position);
    const float y = offset.y * _side;
    const float lift = door_lift(_side);
    const float roof = 13 + 13 * lift;
    const float sill = sill_position(lift);
    // В проём тоже можно нажать. Контур стекла расширяется к порогу,
    // поэтому лобовое стекло, капот и вторая дверь остаются вне цели.
    const float t = std::clamp((y - roof) / (sill - roof), 0.F, 1.F);
    return y >= 2 && y <= sill + 2 && offset.x >= Lerp(-24, -27, t) && offset.x <= Lerp(10, 26, t);
}

bool Car::try_board(Vector2 cursor) {
    if (!door_at(cursor)) return false;
    _stage = Stage::boarding;
    return true;
}

Vector2 Car::seat() const {
    return Vector2Add(_position, {-6, _side * 10});
}

std::optional<Vector2> Car::boarding_target() const {
    if (_stage == Stage::boarding && _lift == _side) return seat();
    return std::nullopt;
}

bool Car::inside() const {
    return _stage == Stage::closing || _stage == Stage::driving;
}

bool Car::extraction_complete(float right_edge) const {
    return _stage == Stage::driving && _position.x - 85 > right_edge;
}

float Car::door_lift(float side) const {
    const float lift = std::max(0.F, side * _lift);
    return lift * lift * (3 - 2 * lift);
}

void Car::draw_door_hint() const {
    if (!near_door()) return;
    const float y = _position.y + _side * sill_position(door_lift(_side));
    DrawLineEx({_position.x - 25, y}, {_position.x + 25, y}, 2, {103, 226, 195, 255});
}

void Car::draw() const {
    rlPushMatrix();
    rlTranslatef(_position.x, _position.y, 0);
    body();
    windshield(false);
    if (inside()) {
        const Vector2 passenger = Vector2Subtract(seat(), _position);
        DrawCircleV(passenger, 7, {33, 42, 59, 255});
        DrawCircleV(passenger, 5, {75, 96, 125, 255});
    }
    for (float side : {-1.F, 1.F}) wing(side, door_lift(side), false);
    rlPopMatrix();
}

void Car::draw_glow() const {
    rlPushMatrix();
    rlTranslatef(_position.x, _position.y, 0);
    windshield(true);
    for (float side : {-1.F, 1.F}) {
        wing(side, door_lift(side), true);
        const int y = int(side * 12);
        if (inside()) {
            headlight(side);
            DrawCircleGradient(65, y, 24, {255, 239, 195, 115}, BLANK);
            DrawCircleGradient(-65, y, 22, {255, 49, 42, 94}, BLANK);
        }
        DrawCircleGradient(64, y, 13, {254, 228, 174, 48}, BLANK);
        DrawCircleGradient(-64, y, 11, {220, 75, 65, 48}, BLANK);
        for (float offset : {-3.5F, 3.5F}) {
            DrawRectangleRec({62.5F, y + offset - 2.5F, 2, 5}, {222, 213, 176, 255});
        }
        for (float offset : {-5.F, 0.F, 5.F}) {
            DrawRectangleRec({-65, y + offset - 1.6F, 2, 3.2F},
                             inside() ? Color{255, 90, 68, 255} : Color{165, 62, 59, 255});
        }
    }
    rlPopMatrix();
}

}  // namespace thiefs_road::scene
