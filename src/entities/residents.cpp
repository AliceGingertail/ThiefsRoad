#include "residents.h"

#include "../scene.h"
#include <raymath.h>

#include <algorithm>
#include <array>
#include <cmath>

namespace thiefs_road::scene {
namespace {

struct Stop {
    Vector2 _position;
    float _pause;
    float _heading;
};

constexpr Vector2 seat{computer_chair.x + computer_chair.width * .5F, computer_chair.y + 7};
constexpr Stop computer_stop{{computer_chair.x - 16, computer_chair.y + 19}, 0, -PI * .5F - .10F};
constexpr Stop bedroom_stop{{498, 684}, 1.8F, 2.25F};
constexpr float sit_duration = .56F;
constexpr float rise_duration = .42F;
constexpr float cola_duration = 6.F;
enum Destination : std::size_t { desk, cabinet, kitchen_entry, counter, couch };
constexpr std::array stops{
    computer_stop,
    Stop{{842, 540}, .55F, .35F},
    Stop{{802, 716}, 0, 0},
    Stop{{890, 708}, cola_duration, -PI * .5F},
    Stop{{506, 501}, 1.F, -2.25F},
};
constexpr float sleep_period = 2.6F;
constexpr float walking_speed = 83.F;
constexpr float running_speed = 205.F;
constexpr float resident_radius = 9.F;

float ease(float progress) {
    const float t = std::clamp(progress, 0.F, 1.F);
    return t * t * (3 - 2 * t);
}

bool clear_run(Vector2 from, Vector2 to, std::span<const engine::Block> blocks) {
    const Vector2 direction = Vector2Normalize(Vector2Subtract(to, from));
    const Vector2 side{-direction.y * resident_radius, direction.x * resident_radius};
    return engine::clear(from, to, blocks) &&
        engine::clear(Vector2Add(from, side), Vector2Add(to, side), blocks) &&
        engine::clear(Vector2Subtract(from, side), Vector2Subtract(to, side), blocks);
}

}  // namespace

SleepingResident::SleepingResident() : Entity(pillow) {}

void SleepingResident::reset() {
    _sleep_clock = 0;
    _lift = 0;
    _occupied = true;
}

void SleepingResident::update(float seconds, bool warned, bool occupied) {
    _occupied = occupied;
    if (!occupied) {
        _lift = 0;
        return;
    }
    // Жена приподнимается, когда муж уже остановился у изголовья.
    _lift = std::clamp(_lift + seconds * (warned ? 2.F : -2.F), 0.F, 1.F);
    _sleep_clock = std::fmod(_sleep_clock + seconds, sleep_period);
}

void SleepingResident::draw() const {
    const float x = _position.x + 5 * _lift;
    const float y = _position.y + 6 * _lift;
    const float breath = .6F * std::sin(_sleep_clock / sleep_period * 2 * PI) * (1 - _lift);
    constexpr Color hair{73, 43, 42, 255};
    constexpr Color skin{227, 170, 140, 255};
    constexpr Color blanket{129, 83, 113, 255};

    DrawRectangleRounded({x - 22, y + 11, 48, 71}, .38F, 9, {77, 52, 77, 255});
    DrawRectangleRounded({x - 20, y + 9 - breath, 43, 69 + breath}, .40F, 9, blanket);
    DrawLineEx({x - 15, y + 28}, {x + 19, y + 27}, 2, {157, 105, 133, 255});
    DrawLineEx({x - 9, y + 66}, {x + 12, y + 68}, 1, {102, 69, 97, 255});
    if (!_occupied) return;

    DrawLineEx({x - 9, y + 2}, {x - 12, y + 23}, 11, hair);
    DrawCircleV({x - 3, y - 1}, 13, hair);
    DrawCircleV({x + 1, y + 2}, 9.5F, skin);
    DrawLineEx({x - 8, y - 3}, {x + 4, y - 7}, 4, hair);
    if (_lift > .5F) {
        DrawCircleV({x + 2, y}, 1.4F, {67, 45, 50, 255});
        DrawCircleV({x + 6, y + 3}, 1.4F, {67, 45, 50, 255});
    } else {
        DrawLineEx({x + 1, y + 1}, {x + 6, y + 2}, 1.1F, {94, 58, 59, 255});
    }
    DrawLineEx({x + 12, y + 12}, {x + 8, y + 23 - breath}, 5, skin);
    DrawCircleV({x + 6, y + 24 - breath}, 3, skin);
}

void SleepingResident::draw_sleep_hint(Camera2D camera) const {
    if (!_occupied) return;
    if (_lift > 0) {
        const auto anchor = GetWorldToScreen2D({_position.x + 19, _position.y - 17}, camera);
        DrawText("!", int(anchor.x), int(anchor.y), 18, Fade({245, 204, 124, 255}, _lift));
        return;
    }
    const float progress = _sleep_clock / sleep_period;
    const float opacity = std::min({1.F, progress * 5, (1 - progress) * 4});
    const Vector2 anchor = GetWorldToScreen2D({_position.x + 17, _position.y - 7}, camera);
    const int x = static_cast<int>(anchor.x + progress * 17);
    const int y = static_cast<int>(anchor.y - progress * 23);
    DrawText("Zzz...", x + 1, y + 1, 16, Fade({17, 26, 42, 255}, opacity));
    DrawText("Zzz...", x, y, 16, Fade({183, 212, 233, 255}, opacity));
}

WalkingResident::WalkingResident(std::span<const engine::Block> navigation_obstacles, Role role)
    : Entity(seat), _role(role), _navigation({14, 72, 1272, 896}, 8, 13, navigation_obstacles) {
    reset();
}

void WalkingResident::reset(Start start) {
    _position = _role == Role::wife ? pillow : bedroom_stop._position;
    _bed_progress = 0;
    _window.reset();
    _window_memory = 0;
    _path.clear();
    _waypoint = 0;
    _destination = kitchen_entry;
    _attention = _role == Role::wife ? Attention::sleeping : Attention::routine;
    _wait = bedroom_stop._pause;
    _rest_heading = bedroom_stop._heading;
    _pouring = false;
    _visit_sofa = true;
    _desk_time = 0;
    _look_in = static_cast<float>(GetRandomValue(55, 65));
    _head_turn = 0;
    _at_computer = false;
    _seat_progress = 0;
    _heading = bedroom_stop._heading;
    _stride = 0;
    _turn_remaining = 0;
    _search = {};
    _pending_site.reset();
    _clue.reset();
    _noticed_missing.clear();
    _theft_to_report.reset();
    _full_sweep = false;
    _suspicion = 0;
    _glance_in = 0;
    _escape_direction = {};
    _last_seen = {};
    _confirmation = 0;
    if (_role == Role::husband && start == Start::computer) {
        sit_down();
        _position = seat;
        _seat_progress = 1;
        _heading = computer_stop._heading;
    }
}

void WalkingResident::pursue(float seconds, std::span<const engine::Block> blocks) {
    if (clear_run(_position, _last_seen, blocks)) {
        _path.clear();
        _replan = 0;
        move_toward(_last_seen, running_speed, seconds, blocks);
        return;
    }

    _replan -= seconds;
    if (_replan <= 0 && (_waypoint >= _path.size() || Vector2DistanceSqr(_path_goal, _last_seen) > 144)) {
        set_path(_last_seen);
        _replan = .22F;
    }
    follow_path(running_speed, seconds, blocks);
}

void WalkingResident::update_routine(float seconds, std::span<const engine::Block> blocks, bool computer_powered) {
    if (_wait > 0) {
        _wait = std::max(0.F, _wait - seconds);
        const float turn = std::remainder(_rest_heading - _heading, 2 * PI);
        _heading += turn * std::min(1.F, seconds * 7);
        if (_wait == 0) _pouring = false;
        return;
    }
    const Stop& stop = stops[_destination];
    if (_path.empty()) {
        set_path(stop._position);
        if (_path.empty()) {
            _wait = .5F;
            return;
        }
    }

    // Перед остановкой замедляем шаг. Через промежуточную точку на
    // кухне проходим без паузы и без резкого разворота к столешнице.
    const float speed = _destination == kitchen_entry ? walking_speed :
        std::clamp(Vector2Distance(_position, stop._position) * 4, 30.F, walking_speed);
    if (!follow_path(speed, seconds, blocks)) return;
    _path.clear();
    _wait = stop._pause;
    _rest_heading = stop._heading;
    if (_destination != kitchen_entry) _stride = 0;
    if (_destination == desk && computer_powered && _attention == Attention::routine) {
        sit_down();
    } else if (_destination == counter) {
        _pouring = _attention == Attention::routine;
        // Иногда после кухни идём через гостиную. Это даёт возможность
        // заметить пропажу вещей на диване без постоянного патрулирования.
        _destination = _visit_sofa ? couch : desk;
        _visit_sofa = !_visit_sofa;
    } else {
        _destination = (_destination + 1) % stops.size();
    }
}

void WalkingResident::sit_down() {
    _at_computer = true;
    _desk_time = 0;
    _wait = static_cast<float>(GetRandomValue(78, 108));
    _destination = cabinet;
}

void WalkingResident::update_glance(float seconds) {
    // Считаем время за компьютером, сохраняя остаток таймера на время
    // похода за напитком. Поворот головы не прерывает работу за ПК.
    _look_in -= seconds;
    if (_look_in > 0) {
        // Если движение на периферии не подтвердилось, возвращаем
        // взгляд к экрану, не дожидаясь следующего планового осмотра.
        _head_turn = Lerp(_head_turn, 0, std::min(1.F, seconds * 12));
        return;
    }
    const float t = -_look_in;
    const float across = ease((t - 1.4F) / 1.2F);
    _head_turn = Lerp(-72.F, 64.F, across) * DEG2RAD * ease(t / .6F) * ease((4.1F - t) / .65F);
    if (t >= 4.1F) _look_in = static_cast<float>(GetRandomValue(55, 65)) - 4.1F;
}

void WalkingResident::update_seat(float seconds, bool computer_powered) {
    const bool interrupted = _attention != Attention::routine || !computer_powered;
    _wait = interrupted ? 0.F : std::max(0.F, _wait - seconds);
    if (_wait > rise_duration) {
        _seat_progress = std::min(1.F, _seat_progress + seconds / sit_duration);
        const float turn = std::remainder(computer_stop._heading - _heading, 2 * PI);
        _heading += turn * std::min(1.F, seconds * 12);
        _desk_time += seconds;
    } else {
        const float duration = interrupted ? .25F : rise_duration;
        _seat_progress = std::max(0.F, _seat_progress - seconds / duration);
        _head_turn *= _seat_progress;
        if (_look_in <= 0) _look_in = static_cast<float>(GetRandomValue(55, 65));
        if (_seat_progress == 0) {
            _at_computer = false;
            if (interrupted && computer_powered) _destination = desk;
        }
    }

    // Встаём со стороны прохода, откуда уже можно идти по сетке.
    _position.x = Lerp(computer_stop._position.x, seat.x, ease(_seat_progress));
    _position.y = Lerp(computer_stop._position.y, seat.y, ease(_seat_progress * 2));
}

void WalkingResident::set_path(Vector2 goal, float snap_distance) {
    // Обнаружение через окно может произойти прямо в кресле.
    const Vector2 start = _at_computer ? computer_stop._position : _position;
    _path = _navigation.path(start, goal, snap_distance);
    _path_goal = goal;
    _waypoint = 0;
}

bool WalkingResident::follow_path(float speed, float seconds, std::span<const engine::Block> blocks) {
    while (_waypoint < _path.size() && Vector2DistanceSqr(_position, _path[_waypoint]) < .04F) ++_waypoint;
    if (_waypoint == _path.size()) return true;
    move_toward(_path[_waypoint], speed, seconds, blocks);
    return false;
}

void WalkingResident::move_toward(Vector2 goal, float speed, float seconds, std::span<const engine::Block> blocks) {
    const Vector2 offset = Vector2Subtract(goal, _position);
    const float distance = Vector2Length(offset);
    if (distance < .01F) return;
    const Vector2 step = Vector2Scale(offset, std::min(1.F, speed * seconds / distance));
    const Vector2 previous = _position;
    _position = engine::move(_position, step, resident_radius, blocks);
    const float moved = Vector2Distance(previous, _position);
    const float turn = std::remainder(std::atan2(offset.y, offset.x) - _heading, 2 * PI);
    _heading += turn * std::min(1.F, seconds * 12);
    _stride = moved > .01F ? _stride + moved * .18F : 0;
}

void WalkingResident::draw_alert(Camera2D camera) const {
    if (_attention == Attention::routine || _attention == Attention::alert ||
        _attention == Attention::sleeping || _attention == Attention::returning ||
        _attention == Attention::lying_down) return;
    const bool chasing = _attention == Attention::chasing;
    const Vector2 anchor = GetWorldToScreen2D({_position.x, _position.y - 23}, camera);
    const char* text = chasing ? "!" : "?";
    const int x = static_cast<int>(anchor.x) - MeasureText(text, 20) / 2;
    const int y = static_cast<int>(anchor.y) - 17;
    DrawText(text, x + 1, y + 1, 20, {18, 19, 30, 255});
    DrawText(text, x, y, 20, chasing ? Color{255, 112, 103, 255} : Color{245, 204, 124, 255});
}

void WalkingResident::draw_cola(float time) const {
    // У столешницы персонаж стоит лицом вверх. Левая рука держит
    // стакан, правая наклоняет бутылку горлышком к краю стакана.
    constexpr Color skin{203, 147, 112, 255};
    constexpr Color cola{70, 32, 24, 255};
    constexpr Color rim{184, 218, 222, 255};
    const float reach = ease((time - .35F) / .65F) * ease((cola_duration - time) / .6F);
    const float tilt = ease((time - 1) / .55F) * ease((3.45F - time) / .55F);
    const float sip = ease((time - 3.55F) / .65F) * ease((5.4F - time) / .65F);
    const float fill = ease((time - 1.55F) / 1.35F) * (1 - ease((time - 4.2F) / .55F));
    const Vector2 glass = Vector2Add(_position, Vector2Lerp({-8, -30}, {-3, -12}, sip));
    const Vector2 bottle = Vector2Add(_position, {13 - 3 * tilt, -30 + 4 * tilt});
    const Vector2 neck = Vector2Add(bottle, Vector2Rotate({0, -13}, -1.32F * tilt));
    DrawCircleV(Vector2Lerp(Vector2Add(_position, {-9, 0}), Vector2Add(glass, {-4, 3}), reach), 2.8F, skin);
    DrawCircleV(Vector2Lerp(Vector2Add(_position, {9, 0}), Vector2Add(bottle, {4, 3}), reach), 2.8F, skin);

    DrawCircleV(glass, 5, {92, 130, 144, 255});
    DrawCircleV(glass, 4 * fill, cola);
    DrawCircleLinesV(glass, 5, rim);
    if (tilt > .92F) {
        DrawLineEx(neck, glass, 1.8F, {138, 72, 39, 255});
        DrawCircleV({glass.x + std::sin(time * 16), glass.y - 1}, 1.4F, {246, 202, 139, 255});
    }
    DrawLineEx(bottle, neck, 4, cola);
    DrawCircleV(bottle, 5.2F, cola);
    DrawCircleV(bottle, 4.2F, {197, 50, 50, 255});
    DrawLineEx({bottle.x - 3, bottle.y + 1}, {bottle.x + 3, bottle.y - 1}, 1.4F, WHITE);
    DrawCircleV(neck, 2, {123, 80, 56, 255});
}

void WalkingResident::draw() const {
    if (_attention == Attention::sleeping) return;
    const bool wife = _role == Role::wife;
    constexpr Color outline{38, 38, 47, 255};
    const Color skin = wife ? Color{227, 170, 140, 255} : Color{203, 147, 112, 255};
    const Color undershirt = wife ? Color{211, 153, 182, 255} : Color{221, 214, 194, 255};
    const Color trousers = wife ? Color{129, 83, 113, 255} : Color{65, 75, 93, 255};

    const float seated = ease((_seat_progress - .25F) / .75F);
    const float reach = ease((_seat_progress - .5F) * 2);
    const float elapsed = _desk_time;
    const float wake_gesture = _attention == Attention::warning ? std::sin(PI * _wait / warning_duration) : 0;
    const float lean = seated * (3 + .8F * std::sin(elapsed * 4)) + 6 * wake_gesture;
    DrawEllipse(int(_position.x + 2), int(_position.y + 3), 15, 11 - 3 * seated, {26, 28, 42, 150});
    const auto at = [&](Vector2 offset) { return Vector2Add(_position, Vector2Rotate(offset, _heading)); };
    const auto upper = [&](float forward, float side) { return at({forward + lean, side}); };
    const float step = std::sin(_stride) * 5;
    for (float side : {-1.F, 1.F}) {
        const Vector2 heel = at({Lerp(-10 + step * side, 14, seated), side * (5 + 2 * seated)});
        DrawLineEx(at({-5, side * 5}), heel, 7, trousers);
        DrawCircleV(heel, 4.3F, outline);
        if (making_cola()) continue;
        const float tap = side * std::sin(elapsed * 23);
        const float stretch = reach + (side < 0 ? wake_gesture : 0);
        const float forward = Lerp(-1 - step * side, arm_length + 1.5F * tap, stretch);
        const Vector2 hand = at({forward + 6 * wake_gesture, side * (9 - 2 * stretch)});
        DrawCircleV(hand, 2.5F, skin);
    }
    DrawLineEx(upper(-4, -5), upper(-4, 5), 10, outline);
    DrawLineEx(upper(-3, -5), upper(-3, 5), 8, undershirt);
    DrawLineEx(upper(1, -6), upper(2, -3), 2, undershirt);
    DrawLineEx(upper(1, 6), upper(2, 3), 2, undershirt);
    const auto face = [&](float forward, float side) {
        return Vector2Add(upper(3.5F, 0), Vector2Rotate({forward - 3.5F, side}, _heading + _head_turn));
    };
    DrawCircleV(face(5.5F, 0), 7, outline);
    DrawCircleV(face(6.5F, 0), 6, skin);
    if (wife) {
        constexpr Color hair{73, 43, 42, 255};
        DrawLineEx(upper(1, 0), upper(-8, step * .4F), 7, hair);
        DrawCircleV(upper(2, 0), 6.5F, hair);
    } else {
        DrawCircleV(face(3.5F, 0), 4.7F, {67, 47, 40, 255});
    }
    DrawLineEx(face(10, -2), face(10, 2), 1.2F, {161, 100, 78, 255});
    if (making_cola()) draw_cola(cola_duration - _wait);
}

}  // namespace thiefs_road::scene
