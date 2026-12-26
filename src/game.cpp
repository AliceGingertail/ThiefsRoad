#include "game.h"
#include <raymath.h>

#include <algorithm>
#include <array>
#include <cmath>

namespace thiefs_road {
namespace {

// Мир и интерфейс рисуем в двойном разрешении. Координаты карты,
// размеры кнопок и видимая область остаются в логических единицах.
constexpr int render_scale = 2;
constexpr int render_width = scene::width * render_scale;
constexpr int render_height = scene::height * render_scale;
constexpr Camera2D interface_camera{{}, {}, 0, render_scale};

constexpr Color ink{10, 15, 25, 255};
constexpr Color paper{232, 240, 240, 255};
constexpr Color muted{151, 174, 193, 255};
constexpr Color accent{103, 226, 195, 255};
constexpr Color alert{255, 193, 160, 255};
constexpr Color border{48, 69, 87, 255};
constexpr Rectangle replay_button{303, 329, 354, 52};
constexpr Rectangle menu_button{303, 389, 354, 44};

void caption(const char* label, int y, int size, Color tint) {
    const int x = (scene::width - MeasureText(label, size)) / 2;
    DrawText(label, x + 1, y + 2, size, ink);
    DrawText(label, x, y, size, tint);
}

void result_button(Rectangle bounds, const char* text, bool focused, Vector2 mouse) {
    const auto hover = CheckCollisionPointRec(mouse, bounds);
    DrawRectangleRec(bounds, hover || focused ? accent : Color{26, 42, 57, 255});
    DrawRectangleLinesEx(bounds, 1, focused ? accent : border);
    DrawText(text, int(bounds.x + (bounds.width - MeasureText(text, 18)) * .5F), int(bounds.y + 15),
             18, hover || focused ? ink : paper);
}

}  // namespace

Game::Game() {
#ifndef __EMSCRIPTEN__
    SetConfigFlags(FLAG_WINDOW_RESIZABLE);
    InitWindow(scene::width, scene::height, "Thief's Road");
#else
    InitWindow(render_width, render_height, "Thief's Road");
#endif
    if (!IsWindowReady()) return;
    _viewport.emplace(render_width, render_height);
    if (!ready()) return;
    SetExitKey(KEY_NULL);
#ifndef __EMSCRIPTEN__
    SetTargetFPS(60);
#endif
    _lighting.emplace(scene::width, scene::height, Color{32, 35, 44, 255});
    follow(1);
}

Game::~Game() {
    _lighting.reset();
    _viewport.reset();
    if (IsWindowReady()) CloseWindow();
}

bool Game::ready() const { return _viewport && _viewport->ready(); }

void Game::frame() {
#ifndef __EMSCRIPTEN__
    if (IsKeyPressed(KEY_F11)) ToggleBorderlessWindowed();
#endif
    const Vector2 mouse = Vector2Scale(_viewport->to_canvas(GetMousePosition()), 1.F / render_scale);
    update(std::clamp(GetFrameTime(), 0.F, .04F), mouse);
    draw(mouse);
}

void Game::reset() {
    _level.reset();
    _player.reset();
    _sleeper.reset();
    _resident.reset();
    _wife.reset();
    _bag.reset();
    _house_lights.set_loot_power(_bag.powered(Item::lamp), _bag.powered(Item::computer));
    _target.reset();
    _phase = Phase::heist;
    _door_hovered = false;
    _visible = false;
    _caught = false;
    _drop_blocked = false;
    _elapsed = 0;
    _step_distance = 0;
    follow(1);
}

void Game::update(float seconds, Vector2 mouse) {
    const bool escape = IsKeyPressed(KEY_ESCAPE);
    const bool lighting_available = _lighting && _lighting->ready();
    switch (_phase) {
        case Phase::menu:
            if (_menu.update(_settings, lighting_available, mouse)) reset();
            break;
        case Phase::pause:
            if (escape || _menu.update(_settings, lighting_available, mouse)) {
                _phase = Phase::heist;
                follow(1);
            }
            break;
        case Phase::heist:
            if (escape) {
                _menu.reset_focus();
                _phase = Phase::pause;
            } else if (IsKeyPressed(KEY_E) && !_player.rolling()) {
                _target.reset();
                _door_hovered = false;
                _drop_blocked = false;
                _phase = Phase::inventory;
            } else {
                update_heist(seconds, mouse);
            }
            break;
        case Phase::inventory:
            if (escape || IsKeyPressed(KEY_E)) {
                _phase = Phase::heist;
            } else if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_DOWN)) {
                _bag.select(IsKeyPressed(KEY_DOWN) ? 1 : -1);
                _drop_blocked = false;
            } else if (IsKeyPressed(KEY_G)) {
                _drop_blocked = !_bag.drop(_player.position(), _player.facing(), _level.blocks());
            }
            break;
        case Phase::extracting: {
            const auto& car = _level.car();
            if (const auto seat = car.boarding_target()) _player.board(*seat, seconds);
            _level.update_car(seconds, _player.position());
            // Камера немного провожает машину, затем остаётся у дома.
            const float distance = car.position().x - scene::parking_spot.x;
            const float focus = scene::parking_spot.x + std::min(distance * .22F, 80.F);
            _camera.target.x = Lerp(_camera.target.x, focus, 1 - std::exp(-6 * seconds));
            const float right = GetScreenToWorld2D({scene::width, 0}, _camera).x;
            if (car.extraction_complete(right)) finish(true);
            break;
        }
        case Phase::caught:
            _elapsed += seconds;
            if (_elapsed >= .60F) finish(false);
            break;
        case Phase::result: {
            if (IsKeyPressed(KEY_TAB) || IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_DOWN)) {
                _result_menu_selected = !_result_menu_selected;
            }
            const bool click = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
            const bool confirm = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE);
            if (escape || (confirm && _result_menu_selected) || (click && CheckCollisionPointRec(mouse, menu_button))) {
                _phase = Phase::menu;
                _menu.reset_focus();
            } else if (confirm || (click && CheckCollisionPointRec(mouse, replay_button))) {
                reset();
            }
            break;
        }
    }
}

void Game::update_heist(float seconds, Vector2 mouse) {
    const Vector2 input{float(IsKeyDown(KEY_D)) - float(IsKeyDown(KEY_A)),
                        float(IsKeyDown(KEY_S)) - float(IsKeyDown(KEY_W))};
    using Attention = scene::WalkingResident::Attention;
    const std::array occupants{_player.position(), _resident.position(), _wife.position()};
    const bool sleeping = _wife.attention() == Attention::sleeping;
    const auto opened = _level.update_doors(std::span{occupants}.first(sleeping ? 2 : 3), seconds);
    const auto updated_blocks = _level.blocks();
    const bool was_rolling = _player.rolling();
    const bool on_canvas = CheckCollisionPointRec(mouse, {0, 0, scene::width, scene::height});
    const bool roll = IsKeyPressed(KEY_SPACE);
    // Для переката с места нужен угол уже в момент нажатия пробела.
    if (roll && on_canvas) _player.look_at(GetScreenToWorld2D(mouse, _camera));
    _player.update(input, roll, seconds, _bag.weight(), updated_blocks);
    const Vector2 position = _player.position();
    follow(1 - std::exp(-8 * seconds));
    // Взгляд и выбор предмета должны совпадать с кадром после сдвига камеры.
    const Vector2 cursor = GetScreenToWorld2D(mouse, _camera);
    if (on_canvas) _player.look_at(cursor);

    // Звук привязан к фактическому пути. Упор в стену не создаёт шагов,
    // а один перекат даёт один шум независимо от частоты кадров.
    using Noise = scene::WalkingResident::Noise;
    const auto noise = [&](Noise kind, Vector2 source) {
        _resident.hear(kind, source, updated_blocks);
        _wife.hear(kind, source, updated_blocks);
    };
    if (_player.rolling() && !was_rolling) {
        noise(Noise::roll, occupants.front());
        _step_distance = 0;
    } else if (!was_rolling) {
        _step_distance += Vector2Distance(occupants.front(), position);
        if (_step_distance >= 48) {
            _step_distance -= 48;
            noise(Noise::step, position);
        }
    }
    // Смотрим на положение до шага, которым дверь была активирована.
    // Жильцы реагируют только на двери, открытые игроком.
    const auto opened_by_player = [&](Vector2 center) {
        return Vector2DistanceSqr(occupants.front(), center) < engine::Door::trigger_radius * engine::Door::trigger_radius;
    };
    if (opened._entrance && opened_by_player(*opened._entrance)) {
        noise(Noise::entrance, *opened._entrance);
    }
    if (opened._bedroom && opened_by_player(*opened._bedroom)) {
        noise(Noise::door, *opened._bedroom);
    }
    for (const auto& item : _bag.items()) {
        if (!item._on_display) _resident.notice_missing(item._origin, updated_blocks);
    }
    const bool lit = engine::Lighting::is_lit(position, _house_lights.view(updated_blocks));
    const scene::WalkingResident::PlayerTarget target{position, lit, _player.rolling()};
    const bool caught = _resident.update(seconds, updated_blocks, target, _bag.powered(Item::computer), &_wife) ||
                        _wife.update(seconds, updated_blocks, target);
    const bool warning = _resident.attention() == Attention::warning;
    _sleeper.update(seconds, warning, _wife.attention() == Attention::sleeping);
    _visible = !target._rolling && (lit || _resident.attention() == Attention::chasing ||
                                   _wife.attention() == Attention::chasing);
    if (caught) {
        _phase = Phase::caught;
        _elapsed = 0;
        _target.reset();
        return;
    }
    const bool can_interact = on_canvas && !_player.rolling();
    _level.update_car(seconds, position);
    _target = can_interact ? _bag.pickup_at(cursor, position, updated_blocks) : std::nullopt;
    _door_hovered = can_interact && !_target && _level.car().door_at(cursor);
    if (!IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) return;
    if (_target) {
        const Vector2 source = _bag.get(*_target)._position;
        _bag.take(*_target);
        noise(Noise::pickup, source);
        _house_lights.set_loot_power(_bag.powered(Item::lamp), _bag.powered(Item::computer));
        _target.reset();
    } else if (can_interact && _level.car().try_board(cursor)) {
        _phase = Phase::extracting;
        _door_hovered = false;
    }
}

void Game::follow(float blend) {
    _camera.zoom = _settings._wide_view ? .87F : 1.15F;
    const Vector2 half_view = Vector2Scale(_camera.offset, 1 / _camera.zoom);
    const Vector2 position = _player.position();
    const Vector2 next{
        std::clamp(position.x, 12 + half_view.x, 1288 - half_view.x),
        std::clamp(position.y + 36, 65 + half_view.y, 978 - half_view.y),
    };
    _camera.target = Vector2Lerp(_camera.target, next, blend);
}

void Game::finish(bool escaped) {
    _caught = !escaped;
    _result_value = escaped ? _bag.value() : 0;
    _score += _result_value;
    _phase = Phase::result;
    _result_menu_selected = false;
}

void Game::draw(Vector2 mouse) {
    const bool front = _phase == Phase::menu || _phase == Phase::pause;
    const bool use_lighting = _settings._lighting && _lighting && _lighting->ready();
    if (!front && use_lighting) {
        const auto shadow = [](Vector2 position) -> engine::Block {
            return {{position.x - 6, position.y - 6, 12, 12}, engine::shadow, 0, 74};
        };
        const std::array shadows{shadow(_player.position()), shadow(_resident.position()), shadow(_wife.position())};
        const bool sleeping = _wife.attention() == scene::WalkingResident::Attention::sleeping;
        const auto active = std::span{shadows}.first(sleeping ? 2 : 3);
        _lighting->prepare(_camera, _house_lights.view(_level.blocks()), active.subspan(_level.car().inside() ? 1 : 0));
    }
    _viewport->begin();
    ClearBackground(ink);
    if (front) {
        BeginMode2D(interface_camera);
        _menu.draw(_settings, _phase == Phase::pause, _lighting && _lighting->ready(), mouse);
        EndMode2D();
    } else {
        Camera2D world = _camera;
        world.offset = Vector2Scale(world.offset, render_scale);
        world.zoom *= render_scale;
        BeginMode2D(world);
        _level.draw_floor();
        _level.draw_objects();
        for (const auto& appliance : _house_lights.appliances()) appliance.draw();
        _sleeper.draw();
        _bag.draw_items(_target);
        _resident.draw();
        _wife.draw();
        const float fall = _phase == Phase::caught ? std::clamp(_elapsed / .50F, 0.F, 1.F) : (_caught ? 1.F : 0.F);
        if (!_level.car().inside()) _player.draw(fall);
        EndMode2D();
        if (use_lighting) {
            // Сохраняем размер маски, чтобы не умножать стоимость
            // расчёта теней каждого источника на четыре в браузере.
            BeginMode2D(interface_camera);
            _lighting->apply();
            EndMode2D();
        }
        BeginMode2D(world);
        if (use_lighting) {
            _level.car().draw_glow();
            for (const auto& appliance : _house_lights.appliances()) appliance.draw_glow();
        }
        if (_door_hovered && _phase == Phase::heist) _level.car().draw_door_hint();
        EndMode2D();
        BeginMode2D(interface_camera);
        _sleeper.draw_sleep_hint(_camera);
        if (_phase == Phase::heist) {
            _resident.draw_alert(_camera);
            _wife.draw_alert(_camera);
        }
        if (_phase == Phase::result) {
            draw_results(mouse);
        } else {
            draw_hud();
        }
        EndMode2D();
    }
    _viewport->end();

    BeginDrawing();
    ClearBackground(ink);
    _viewport->present();
    EndDrawing();
}

void Game::draw_hud() const {
    if (_phase == Phase::extracting) return;
    const char* status = TextFormat("%s   /   %d kg   /   LOOT $%d", _visible ? "VISIBLE" : "HIDDEN",
                                    _bag.weight(), _bag.value());
    DrawText(status, 25, 22, 16, ink);
    DrawText(status, 24, 21, 16, _visible ? alert : accent);
    DrawRectangle(24, 47, 152, 7, {27, 46, 61, 255});
    DrawRectangle(24, 47, int(_player.stamina() * 152), 7, accent);
    if (_phase == Phase::inventory) {
        _bag.draw_panel(_drop_blocked);
        return;
    }
    if (_phase == Phase::caught) {
        caption("CAUGHT", 529, 20, alert);
    } else if (_target) {
        const auto& item = _bag.get(*_target);
        caption(TextFormat("LMB   Take %s    %d kg / $%d", item._name, item._kilograms, item._dollars), 529, 20, accent);
    } else if (_level.car().near_door() && !_player.rolling()) {
        caption(_door_hovered ? "LMB   Drive away" : "Click the open door to leave", 529, 20, accent);
    }
    if (_settings._show_controls) {
        DrawText("WASD  Move    MOUSE  Look    LMB  Take    SPACE  Roll    E  Inventory    ESC  Pause", 24, 568, 16, muted);
    }
}

void Game::draw_results(Vector2 mouse) const {
    DrawRectangle(0, 0, scene::width, scene::height, Fade(ink, .55F));
    DrawRectangle(275, 163, 410, 295, {13, 23, 35, 255});
    DrawRectangleLines(275, 163, 410, 295, border);
    DrawText(_caught ? "CAUGHT" : "EXTRACTED", 303, 196, 39, _caught ? alert : paper);
    DrawText(TextFormat("Loot recovered: $%d", _result_value), 303, 256, 19, muted);
    DrawText(TextFormat("Session score: $%d", _score), 303, 283, 19, muted);
    result_button(replay_button, "New run", !_result_menu_selected, mouse);
    result_button(menu_button, "Main menu", _result_menu_selected, mouse);
}

}  // namespace thiefs_road
