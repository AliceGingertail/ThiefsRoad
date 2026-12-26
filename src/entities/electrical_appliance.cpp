#include "electrical_appliance.h"

#include <raymath.h>

namespace thiefs_road::scene {

ElectricalAppliance::ElectricalAppliance(Vector2 face_center, Screen screen)
    : Entity(face_center), _screen(screen) {
    // Sample the width of the display so nearby objects receive light from both sides.
    const Vector2 across = Vector2Rotate({0, -1}, screen._heading);
    for (std::size_t i = 0; i < _lights.size(); ++i) {
        const float offset = ((i + .5F) / _lights.size() - .5F) * screen._width;
        _lights[i] = {
            ._origin = Vector2Add(_position, Vector2Scale(across, offset)),
            ._color = screen._color,
            ._reach = screen._reach,
            ._strength = screen._strength / _lights.size(),
            ._heading = screen._heading,
            ._half_angle = 82 * DEG2RAD,
            ._height = screen._height,
        };
    }
}

void ElectricalAppliance::set_power(bool enabled) {
    for (auto& light : _lights) light._enabled = enabled;
}

void ElectricalAppliance::panel(float width, float depth, float offset, Color color) const {
    DrawRectanglePro({_position.x, _position.y, width, depth}, {width * .5F, depth * .5F - offset},
                     _screen._heading * RAD2DEG - 90, color);
}

void ElectricalAppliance::draw() const {
    panel(9, 5, 4, {66, 78, 88, 255});
    panel(_screen._width + 6, 15, -5, {32, 43, 54, 255});
    panel(_screen._width, 5, 0, _lights.front()._enabled ? _screen._color : Color{13, 19, 26, 255});
}

void ElectricalAppliance::draw_glow() const {
    if (!_lights.front()._enabled) return;
    // Restore the luminous face after the world lighting mask has darkened the scene.
    BeginBlendMode(BLEND_ADDITIVE);
    for (int i = 1; i <= 8; ++i) {
        panel(_screen._width + 2 * i, 5 + 2 * i, 0, Fade(_screen._color, .035F));
    }
    EndBlendMode();
    panel(_screen._width, 5, 0, _screen._color);
    panel(_screen._width - 2, 1, 1, ColorLerp(_screen._color, WHITE, .6F));
}

}  // namespace thiefs_road::scene
