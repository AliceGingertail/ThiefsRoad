#pragma once

#include "engine/lighting.h"

namespace thiefs_road::engine {

void draw_point_shadows(const PointLight& light, std::span<const Block> surfaces, std::span<const Block> occluders);
[[nodiscard]] bool point_light_reaches(Vector2 point, float height, const PointLight& light,
                                       std::span<const Block> occluders);

}  // namespace thiefs_road::engine
