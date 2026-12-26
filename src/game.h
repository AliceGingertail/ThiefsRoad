#pragma once

#include "engine/lighting.h"
#include "engine/viewport.h"
#include "entities/player.h"
#include "entities/residents.h"
#include "house_lights.h"
#include "inventory.h"
#include "menu.h"
#include "scene.h"

#include <optional>

namespace thiefs_road {

class Game final {
public:
    Game();
    ~Game();
    Game(const Game&) = delete;
    Game& operator=(const Game&) = delete;
    [[nodiscard]] bool ready() const;
    void frame();

private:
    enum class Phase { menu, heist, pause, inventory, extracting, caught, result };
    void reset();
    void update(float seconds, Vector2 mouse);
    void update_heist(float seconds, Vector2 mouse);
    void follow(float blend);
    void draw(Vector2 mouse);
    void draw_hud() const;
    void draw_results(Vector2 mouse) const;
    void finish(bool escaped);

    Menu _menu;
    Settings _settings;
    scene::Level _level;
    scene::HouseLights _house_lights{_level.apertures()};
    scene::Player _player;
    scene::SleepingResident _sleeper;
    scene::WalkingResident _resident{_level.navigation_obstacles()};
    scene::WalkingResident _wife{_level.navigation_obstacles(), scene::WalkingResident::Role::wife};
    Inventory _bag;
    std::optional<engine::Viewport> _viewport;
    std::optional<engine::Lighting> _lighting;
    Camera2D _camera{{scene::width * .5F, scene::height * .5F}, scene::spawn, 0, 1.15F};
    Phase _phase{Phase::menu};
    std::optional<Item> _target;
    bool _door_hovered{};
    bool _visible{};
    bool _drop_blocked{};
    float _elapsed{};
    float _step_distance{};
    bool _result_menu_selected{};
    bool _caught{};
    int _result_value{};
    int _score{};
};

}  // namespace thiefs_road
