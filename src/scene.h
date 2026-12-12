#pragma once

#include "entities/window.h"

#include <array>
#include <numbers>
#include <span>
#include <vector>

namespace thiefs_road::scene {

inline constexpr int width = 960;
inline constexpr int height = 600;
inline constexpr Vector2 spawn{645, 277};
inline constexpr Rectangle house_footprint{310, 376, 680, 462};
inline constexpr Rectangle bedroom_bed{357, 693, 116, 117};
inline constexpr Rectangle computer_chair{882, 449, 26, 22};

using engine::Block;

class Level final {
public:
    Level();
    void reset();
    void update_doors(std::span<const Vector2> occupants, float seconds);
    void draw_floor() const;
    void draw_objects(float gullwing) const;
    [[nodiscard]] std::span<const Block> blocks() const { return _blocks; }
    [[nodiscard]] std::span<const engine::Aperture> apertures() const { return _apertures; }
    // Automatic doors open before a character reaches the threshold.
    [[nodiscard]] std::span<const Block> navigation_obstacles() const { return blocks().first(_static_count); }

private:
    static constexpr std::size_t window_count = 7;
    struct Door {
        Vector2 _hinge;
        float _width;
        float _open_angle;
        float _angle{};
    };
    void update_colliders();
    void add_wall(Rectangle wall);

    std::vector<Block> _blocks;
    std::vector<Rectangle> _walls;
    std::array<Window, window_count> _windows;
    std::array<engine::Aperture, window_count * Window::pane_count> _apertures{};
    std::size_t _static_count{};
    std::array<Door, 2> _doors{{
        {{612, 382}, 62, std::numbers::pi_v<float> / 2},
        {{461, 624}, 56, -std::numbers::pi_v<float> / 2},
    }};
};

}  // namespace thiefs_road::scene
