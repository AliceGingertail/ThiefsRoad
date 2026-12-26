#include "house_lights.h"

#include "scene.h"

#include <algorithm>

namespace thiefs_road::scene {
namespace {

constexpr Vector2 moon_direction{-.8F, -.6F};
constexpr Color moon_color{99, 148, 220, 255};
constexpr engine::OutdoorLight moon_outdoors{
    {-700, -700, 2700, 2400}, house_footprint, moon_direction, moon_color, .53F, .17F, 190,
};
constexpr std::size_t floor_lamp_index = 1;
constexpr std::size_t monitor_index = 0;

}  // namespace

HouseLights::HouseLights(std::span<const engine::Aperture> windows)
    : _appliances{ElectricalAppliance{
          {computer_desk.x + 35.5F, computer_desk.y + 19.5F},
          {._width = 49, ._color = {112, 221, 255, 255}, ._reach = 155, ._strength = 1.25F, ._height = 65},
      }},
      _fixtures{{
          {._origin = {577, 236}, ._color = {255, 195, 139, 255}, ._reach = 200, ._strength = .70F, ._height = 125},
          {._origin = {486, 448}, ._color = {255, 176, 114, 255}, ._reach = 230, ._strength = .97F, ._height = 78},
          {._origin = {510, 718}, ._color = {246, 191, 142, 255}, ._reach = 152, ._strength = .67F, ._height = 55},
          {._origin = {865, 720}, ._color = {251, 198, 139, 255}, ._reach = 199, ._strength = .77F, ._height = 103},
      }},
      _window_light{{{moon_direction, moon_color, 228, .36F, windows}}} {
    set_loot_power(true, true);
}

void HouseLights::set_loot_power(bool floor_lamp, bool computer) {
    _fixtures[floor_lamp_index]._enabled = floor_lamp;
    _appliances[monitor_index].set_power(computer);
    auto next = _fixtures.begin() + lamp_count;
    for (const auto& appliance : _appliances) {
        next = std::ranges::copy(appliance.lights(), next).out;
    }
}

engine::LightingScene HouseLights::view(std::span<const engine::Block> geometry) const {
    return {
        ._geometry = geometry,
        ._point_lights = _fixtures,
        ._aperture_lights = _window_light,
        ._outdoors = moon_outdoors,
    };
}

}  // namespace thiefs_road::scene
