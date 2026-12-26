#pragma once

#include "engine/lighting.h"
#include "entities/electrical_appliance.h"

#include <array>

namespace thiefs_road::scene {

class HouseLights final {
public:
    explicit HouseLights(std::span<const engine::Aperture> windows);

    void set_loot_power(bool floor_lamp, bool computer);
    [[nodiscard]] std::span<const ElectricalAppliance> appliances() const { return _appliances; }
    [[nodiscard]] engine::LightingScene view(std::span<const engine::Block> geometry) const;

private:
    static constexpr std::size_t lamp_count = 4;
    static constexpr std::size_t appliance_count = 1;
    std::array<ElectricalAppliance, appliance_count> _appliances;
    std::array<engine::PointLight, lamp_count + appliance_count * ElectricalAppliance::emitter_count> _fixtures;
    std::array<engine::ApertureLight, 1> _window_light;
};

}  // namespace thiefs_road::scene
