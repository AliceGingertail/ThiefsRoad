#pragma once

#include "engine/entity.h"
#include "engine/lighting.h"

#include <array>

namespace thiefs_road::scene {

class ElectricalAppliance final : public engine::Entity {
public:
    struct Screen {
        float _width;
        Color _color;
        float _reach;
        float _strength;
        float _height;
        float _heading{PI * .5F};
    };

    static constexpr std::size_t emitter_count = 2;
    ElectricalAppliance(Vector2 face_center, Screen screen);

    void set_power(bool enabled);
    [[nodiscard]] std::span<const engine::PointLight> lights() const { return _lights; }
    void draw() const override;
    void draw_glow() const;

private:
    void panel(float width, float depth, float offset, Color color) const;

    Screen _screen;
    std::array<engine::PointLight, emitter_count> _lights;
};

}  // namespace thiefs_road::scene
