#include "point_shadows.h"

#include <raymath.h>

#include <algorithm>
#include <array>
#include <cmath>

namespace thiefs_road::engine {
namespace {

struct Polygon {
    // At most eight hull vertices plus four new vertices after clipping to a rectangle.
    std::array<Vector2, 16> _points{};
    int _size{};
};

struct Caster {
    float _height;
    float _max_scale;
    std::array<Vector2, 4> _corners;
};

float cross(Vector2 a, Vector2 b, Vector2 p) {
    return (b.x - a.x) * (p.y - a.y) - (b.y - a.y) * (p.x - a.x);
}

Polygon hull(std::array<Vector2, 8> points) {
    std::ranges::sort(points, [](Vector2 a, Vector2 b) { return a.x == b.x ? a.y < b.y : a.x < b.x; });
    Polygon result;
    const auto append = [&](Vector2 point, int first) {
        while (result._size >= first + 2 && cross(result._points[result._size - 2], result._points[result._size - 1], point) <= 0) {
            --result._size;
        }
        result._points[result._size++] = point;
    };
    for (Vector2 point : points) append(point, 0);
    const int first = result._size - 1;
    for (int i = static_cast<int>(points.size()) - 2; i >= 0; --i) append(points[i], first);
    --result._size;
    return result;
}

Polygon clip(Polygon polygon, const std::array<Vector2, 4>& surface) {
    for (std::size_t edge = 0; edge < surface.size() && polygon._size > 0; ++edge) {
        const Vector2 a = surface[edge];
        const Vector2 b = surface[(edge + 1) % surface.size()];
        Polygon clipped;
        Vector2 previous = polygon._points[polygon._size - 1];
        float previous_side = cross(a, b, previous);
        for (int i = 0; i < polygon._size; ++i) {
            const Vector2 current = polygon._points[i];
            const float side = cross(a, b, current);
            if ((previous_side < 0 && side > 0) || (previous_side > 0 && side < 0)) {
                clipped._points[clipped._size++] = Vector2Lerp(previous, current, previous_side / (previous_side - side));
            }
            if (side >= 0) clipped._points[clipped._size++] = current;
            previous = current;
            previous_side = side;
        }
        polygon = clipped;
    }
    return polygon;
}

float distance_to_footprint(Vector2 point, const Block& block) {
    const Vector2 offset = Vector2Rotate(Vector2Subtract(point, {block._area.x, block._area.y}), -block._angle);
    const Vector2 closest{std::clamp(offset.x, 0.F, block._area.width), std::clamp(offset.y, 0.F, block._area.height)};
    return Vector2Distance(offset, closest);
}

Polygon project_shadow(const PointLight& light, const Caster& caster, float height) {
    // Similar triangles project the block's top down to the illuminated height.
    const float scale = caster._height < light._height ?
        std::min(caster._max_scale, (light._height - height) / (light._height - caster._height)) : caster._max_scale;
    std::array<Vector2, 8> outline;
    for (std::size_t i = 0; i < caster._corners.size(); ++i) {
        outline[i] = caster._corners[i];
        outline[i + caster._corners.size()] = Vector2Lerp(light._origin, caster._corners[i], scale);
    }
    return hull(outline);
}

void fill_shadow(const Polygon& polygon) {
    if (polygon._size >= 3) DrawTriangleFan(polygon._points.data(), polygon._size, BLACK);
}

}  // namespace

void draw_point_shadows(const PointLight& light, std::span<const Block> surfaces, std::span<const Block> occluders) {
    std::vector<Caster> casters;
    casters.reserve(occluders.size());
    for (const auto& block : occluders) {
        const float gap = distance_to_footprint(light._origin, block);
        if (block._height > 0 && gap > 0 && gap < light._reach) {
            casters.push_back({block._height, (light._reach + 1) / gap, corners(block)});
        }
    }

    for (const auto& caster : casters) fill_shadow(project_shadow(light, caster, 0));
    for (const auto& surface : surfaces) {
        if ((surface._layers & shadow) == 0 || !std::isfinite(surface._height) ||
            distance_to_footprint(light._origin, surface) >= light._reach) continue;

        // A visible top replaces the floor shadow at the same map coordinates.
        const auto top = corners(surface);
        const bool below_source = surface._height < light._height;
        DrawTriangleFan(top.data(), static_cast<int>(top.size()), below_source ? WHITE : BLACK);
        if (!below_source) continue;
        for (const auto& caster : casters) {
            if (caster._height > surface._height) {
                fill_shadow(clip(project_shadow(light, caster, surface._height), top));
            }
        }
    }
}

bool point_light_reaches(Vector2 point, float height, const PointLight& light, std::span<const Block> occluders) {
    if (height >= light._height) return false;
    const Vector2 offset = Vector2Subtract(light._origin, point);
    const float distance = Vector2Length(offset);
    if (distance < .001F) return true;
    const Vector2 incoming = Vector2Scale(offset, 1 / distance);
    for (const auto& block : occluders) {
        if ((block._layers & shadow) == 0 || block._height <= height || overlaps(light._origin, 0, block)) continue;
        const float hit = trace(point, incoming, distance, block);
        const float ray_height = height + (light._height - height) * hit / distance;
        if (hit < distance - .1F && block._height >= ray_height) return false;
    }
    return true;
}

}  // namespace thiefs_road::engine
