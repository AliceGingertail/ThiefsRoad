#pragma once

#include "geometry.h"

#include <numbers>
#include <optional>
#include <vector>

namespace thiefs_road::engine {

struct PointLight {
    Vector2 _origin;
    Color _color;
    float _reach;
    float _strength;
    float _heading{};
    float _half_angle{std::numbers::pi_v<float>};
    bool _enabled{true};
    float _height{};
};

struct Aperture {
    Vector2 _start;
    Vector2 _end;
    Vector2 _outward;
};

struct ApertureLight {
    Vector2 _direction;
    Color _color;
    float _reach;
    float _strength;
    std::span<const Aperture> _openings;
};

struct OutdoorLight {
    Rectangle _area;
    Rectangle _cover;
    Vector2 _direction;
    Color _color;
    float _strength;
    float _shadow_strength;
    float _shadow_length;
};

// Geometry and light lists are borrowed; the optional outdoor light is stored by value.
struct LightingScene {
    std::span<const Block> _geometry{};
    std::span<const PointLight> _point_lights{};
    std::span<const ApertureLight> _aperture_lights{};
    std::optional<OutdoorLight> _outdoors{};
};

class Lighting final {
public:
    Lighting(int width, int height, Color ambient);
    ~Lighting();
    Lighting(const Lighting&) = delete;
    Lighting& operator=(const Lighting&) = delete;

    [[nodiscard]] bool ready() const;
    [[nodiscard]] static bool is_lit(Vector2 point, const LightingScene& scene, float receiver_height = 0);

    // Prepare before opening the scene's render target. Extra casters are used for visuals.
    void prepare(Camera2D camera, const LightingScene& scene, std::span<const Block> extra_shadows = {});
    // Apply after drawing the world and leaving BeginMode2D, before drawing the HUD.
    void apply() const;

private:
    RenderTexture2D _mask;
    RenderTexture2D _point_shadows;
    Shader _point_shader;
    int _shadow_sampler;
    Color _ambient;
    std::vector<Block> _occluders;
    std::vector<float> _samples;
};

}  // namespace thiefs_road::engine
