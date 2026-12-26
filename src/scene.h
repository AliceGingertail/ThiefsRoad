#pragma once

#include "engine/door.h"
#include "entities/car.h"
#include "entities/window.h"

#include <array>
#include <numbers>
#include <optional>
#include <span>
#include <vector>

namespace thiefs_road::scene {

inline constexpr int width = 960;
inline constexpr int height = 600;
inline constexpr Vector2 parking_spot{618, 226};
inline constexpr Vector2 spawn{parking_spot.x + 27, parking_spot.y + 51};
inline constexpr Rectangle house_footprint{310, 376, 680, 462};
inline constexpr Rectangle lounge{322, 388, 656, 230};
inline constexpr Rectangle bedroom{322, 630, 317, 196};
inline constexpr Rectangle kitchen{651, 630, 327, 196};
inline constexpr Rectangle sofa{346, 413, 123, 58};
inline constexpr Rectangle dining_table{722, 739, 104, 52};
inline constexpr Rectangle bedroom_bed{357, 693, 116, 117};
inline constexpr Vector2 pillow{bedroom_bed.x + 34, bedroom_bed.y + 25};
inline constexpr Vector2 bedside{pillow.x, bedroom_bed.y - 25};
inline constexpr Rectangle computer_desk{854, 394, 107, 46};
inline constexpr Rectangle computer_chair{882, 449, 26, 22};

using engine::Block;

struct OpenedDoors {
    std::optional<Vector2> _entrance;
    std::optional<Vector2> _bedroom;
};

class Level final {
public:
    Level();
    void reset();
    void update_car(float seconds, Vector2 player);
    OpenedDoors update_doors(std::span<const Vector2> occupants, float seconds);
    void draw_floor() const;
    void draw_objects() const;
    [[nodiscard]] Car& car() { return _car; }
    [[nodiscard]] const Car& car() const { return _car; }
    [[nodiscard]] std::span<const Block> blocks() const { return _blocks; }
    [[nodiscard]] std::span<const engine::Aperture> apertures() const { return _apertures; }
    // Automatic doors open before a character reaches the threshold.
    [[nodiscard]] std::span<const Block> navigation_obstacles() const { return blocks().first(_static_count); }

private:
    static constexpr std::size_t window_count = 7;
    void update_colliders();
    void add_wall(Rectangle wall);

    Car _car{parking_spot};
    std::vector<Block> _blocks;
    std::vector<Rectangle> _walls;
    std::array<Window, window_count> _windows;
    std::array<engine::Aperture, window_count * Window::pane_count> _apertures{};
    std::size_t _static_count{};
    std::size_t _car_index{};
    std::array<engine::Door, 2> _doors{{
        {{612, 382}, 62, std::numbers::pi_v<float> / 2},  // Вход со двора
        {{461, 624}, 56, -std::numbers::pi_v<float> / 2}, // Спальня
    }};
};

}  // namespace thiefs_road::scene
