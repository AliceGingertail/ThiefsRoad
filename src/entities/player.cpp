#include "player.h"

#include "../scene.h"
#include <raymath.h>

#include <algorithm>
#include <cmath>

namespace thiefs_road::scene {
namespace {

constexpr float roll_duration = .42F;

}  // namespace

Player::Player() : Entity(spawn) {}

void Player::reset() { *this = Player{}; }

void Player::look_at(Vector2 point) {
    const Vector2 offset = Vector2Subtract(point, _position);
    // В центре фигурки направление не определено. Во время кувырка
    // фиксируем угол до приземления, даже если мышь переместилась.
    if (!rolling() && Vector2LengthSqr(offset) > 1) _direction = std::atan2(offset.y, offset.x);
}

void Player::update(Vector2 input, bool roll, float seconds, int weight, std::span<const engine::Block> blocks) {
    _stamina = std::min(1.F, _stamina + seconds / (3.F + .1F * weight));
    if (roll && !rolling() && _stamina >= 1) {
        if (Vector2LengthSqr(input) > 0) _direction = std::atan2(input.y, input.x);
        _stamina = 0;
        _roll_time = roll_duration;
    }
    const float scale = std::max(.4F, 1.F - float(std::max(0, weight - 20)) * .02F);
    const bool tumbling = rolling();
    const float speed = tumbling ? 319.F : 155.F;
    const float elapsed = tumbling ? std::min(_roll_time, seconds) : seconds;
    const Vector2 step = Vector2Scale(tumbling ? facing() : Vector2Normalize(input), speed * scale * elapsed);
    step_to(engine::move(_position, step, 10, blocks));
    _roll_time = std::max(0.F, _roll_time - elapsed);
}

void Player::board(Vector2 seat, float seconds) {
    // Сначала подходим к проёму вдоль борта, затем пригибаемся
    // и садимся. Только при посадке можно пересекать коллайдер машины.
    const Vector2 offset = Vector2Subtract(_position, seat);
    const Vector2 threshold{seat.x, seat.y + std::copysign(26.F, offset.y)};
    const Vector2 goal = std::abs(offset.x) > 1 ? threshold : seat;
    look_at(goal);
    step_to(Vector2MoveTowards(_position, goal, seconds * 120));
    _boarding = 1 - std::clamp(Vector2Distance(_position, seat) / 26.F, 0.F, 1.F);
}

void Player::step_to(Vector2 next) {
    // Ноги шагают вдоль фактического перемещения даже при движении
    // боком или спиной к курсору.
    const Vector2 delta = Vector2Subtract(next, _position);
    _position = next;
    const float moved = Vector2Length(delta);
    _stride = moved > .01F ? _stride + moved * .14F : 0;
    _foot_step = Vector2Scale(Vector2Normalize(delta), std::sin(_stride) * 4);
}

Vector2 Player::facing() const { return {std::cos(_direction), std::sin(_direction)}; }

void Player::draw() const { draw(0); }

void Player::draw(float fall) const {
    constexpr Color coat{75, 96, 125, 255};
    constexpr Color seam{129, 148, 178, 255};
    constexpr Color outline{33, 42, 59, 255};
    if (_boarding == 0) DrawEllipse(int(_position.x + 2), int(_position.y + 4), 15, 11, {20, 25, 39, 165});

    const float roll = rolling() ? 1 - _roll_time / roll_duration : 0;
    const float tuck = std::sin(roll * PI);
    const Vector2 position{_position.x, _position.y - tuck * 4 + fall * 7};
    const float heading = _direction + fall * 1.12F;
    const auto at = [&](Vector2 offset) { return Vector2Add(position, Vector2Rotate(offset, heading)); };
    if (_boarding > .4F) {
        DrawCircleV(position, 10 - 3 * _boarding, outline);
        DrawCircleV(position, 8 - 3 * _boarding, coat);
        return;
    }
    if (tuck > .4F) {
        const float turn = std::cos(roll * 2 * PI);
        DrawCircleV(position, 12, outline);
        DrawCircleV(position, 10, coat);
        DrawCircleV(at({7 * turn, 0}), 4.7F, outline);
        DrawCircleV(at({-5 * turn, 4}), 3.8F, seam);
        return;
    }

    for (int side : {-1, 1}) {
        const Vector2 foot = at({-9 + tuck * 4, side * 6.F});
        DrawCircleV(Vector2Add(foot, Vector2Scale(_foot_step, side)), 4.4F, outline);
        DrawCircleV(at({-2, side * 7.F}), 6.4F, coat);
    }
    DrawCircleV(at({-3, 0}), 10, outline);
    DrawCircleV(at({-1, 0}), 9, coat);
    DrawLineEx(at({-10, -5}), at({-10, 5}), 3, outline);
    DrawCircleV(at({6, 0}), 8, outline);
    DrawCircleV(at({6, 0}), 6.8F, seam);
    DrawCircleV(at({6, 0}), 5.2F, coat);
    DrawLineEx(at({10, -4}), at({10, 4}), 1.5F, outline);
}

}  // namespace thiefs_road::scene
