#pragma once

#include "engine/lighting.h"

#include <array>

namespace thiefs_road::scene {

class HouseLights final {
public:
    explicit HouseLights(std::span<const engine::Aperture> windows);

    void set_loot_power(bool floor_lamp, bool computer);
    [[nodiscard]] engine::LightingScene view(std::span<const engine::Block> geometry) const;

private:
    std::array<engine::PointLight, 5> _fixtures;
    std::array<engine::ApertureLight, 1> _window_light;
};

}  // namespace thiefs_road::scene
