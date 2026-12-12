#include "engine/lighting.h"

#include <array>
#include <cstdlib>
#include <iostream>

using namespace thiefs_road::engine;

namespace {

void check(bool condition, const char* message) {
    if (!condition) {
        std::cerr << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}

}  // namespace

int main() {
    constexpr OutdoorLight sky{{0, 0, 180, 120}, {50, 25, 40, 60}, {1, 0}, WHITE, .53F, .17F, 20};
    const LightingScene outdoors{._outdoors = sky};
    check(Lighting::is_lit({30, 60}, outdoors), "The outdoors must receive moonlight.");
    check(!Lighting::is_lit({65, 60}, outdoors), "The roof must keep direct outdoor light out of the house.");
    check(!Lighting::is_lit({105, 60}, outdoors), "The house must cast a shadow in the direction of the moonlight.");
    check(Lighting::is_lit({115, 60}, outdoors), "The yard farther than the house's shadow must be lit.");
    check(Lighting::is_lit({105, 15}, outdoors), "The yard beside the house must be lit.");

    constexpr std::array covered_window{Aperture{{50, 55}, {50, 65}, {-1, 0}}};
    const std::array filtered_moon{ApertureLight{{1, 0}, WHITE, 60, .36F, covered_window}};
    const LightingScene with_window{._aperture_lights = filtered_moon, ._outdoors = sky};
    check(Lighting::is_lit({65, 60}, with_window), "Moonlight must still enter through windows under the roof.");

    constexpr std::array lamp{PointLight{{0, 0}, WHITE, 120, 1}};
    constexpr std::array furniture{Block{{-8, -8, 16, 16}}, Block{{25, -8, 8, 16}}};
    const LightingScene room{._geometry = furniture, ._point_lights = lamp};
    check(Lighting::is_lit({-30, 0}, room), "A lamp must light the space beside its own furniture.");
    check(!Lighting::is_lit({45, 0}, room), "Other furniture must still cast a shadow across the lamp's light.");

    constexpr std::array raised_lamp{PointLight{._origin = {0, 0}, ._color = WHITE, ._reach = 180, ._strength = 1, ._height = 60}};
    constexpr std::array low_lamp{PointLight{._origin = {0, 0}, ._color = WHITE, ._reach = 180, ._strength = 1, ._height = 20}};
    constexpr std::array sofa{Block{{20, -10, 20, 20}, shadow, 0, 30}};
    const LightingScene high_light{._geometry = sofa, ._point_lights = raised_lamp};
    const LightingScene low_light{._geometry = sofa, ._point_lights = low_lamp};
    check(Lighting::is_lit({30, 0}, high_light, 30), "A raised floor lamp must light the sofa's top.");
    check(!Lighting::is_lit({30, 0}, low_light, 30), "A light below the surface must leave the sofa's top in shade.");
    check(!Lighting::is_lit({60, 0}, high_light), "The sofa must cast a shadow on the floor behind it.");
    check(Lighting::is_lit({90, 0}, high_light), "The floor must receive light beyond the finite shadow.");

    constexpr std::array tall_furniture{sofa[0], Block{{8, -8, 8, 16}, shadow, 0, 70}};
    const LightingScene occluded{._geometry = tall_furniture, ._point_lights = raised_lamp};
    check(!Lighting::is_lit({30, 0}, occluded, 30), "Taller furniture must block light falling onto the sofa's top.");

    constexpr std::array openings{
        Aperture{{0, -18}, {0, -9}, {-1, 0}},
        Aperture{{0, 9}, {0, 18}, {-1, 0}},
        Aperture{{0, 36}, {0, 50}, {1, 0}},
    };
    const std::array projected{ApertureLight{{1, 0}, WHITE, 180, 1, openings}};
    constexpr std::array blocks{
        Block{{-4, -9, 4, 18}},
        Block{{-4, 9, 4, 9}, sight | interaction},
    };
    const LightingScene indoor_beams{._geometry = blocks, ._aperture_lights = projected};
    check(Lighting::is_lit({60, -13}, indoor_beams), "The upper beam must remain parallel to the incoming light.");
    check(Lighting::is_lit({60, 13}, indoor_beams), "The lower beam must pass through the glass.");
    check(!Lighting::is_lit({60, 26}, indoor_beams), "A distant source must keep the beam from widening.");
    check(!Lighting::is_lit({60, 0}, indoor_beams), "The wall between the windows must stay in shade.");
    check(!Lighting::is_lit({60, 43}, indoor_beams), "A window facing away from the source must stay dark.");
    check(!Lighting::is_lit({125, 13}, indoor_beams), "The beam's visibility must fade with distance from the window.");
    check(move({-8, 13}, {5, 0}, 2, blocks).x == -8, "Glass must keep its movement collider.");

    constexpr std::array shaded{
        blocks[0], blocks[1], Block{{25, 10, 9, 8}},
    };
    const LightingScene with_indoor_blocker{._geometry = shaded, ._aperture_lights = projected};
    check(!Lighting::is_lit({60, 13}, with_indoor_blocker), "An obstacle after the opening must cast a shadow.");
    check(Lighting::is_lit({60, -13}, with_indoor_blocker), "An occluder must leave the other beam lit.");

    constexpr std::array outside_blocker{
        blocks[0], blocks[1], Block{{-240, 8, 8, 8}},
    };
    const LightingScene with_outside_blocker{._geometry = outside_blocker, ._aperture_lights = projected};
    check(!Lighting::is_lit({60, 13}, with_outside_blocker), "An obstacle far before the opening must block the source.");

    constexpr std::array corner_openings{
        Aperture{{100, 60}, {100, 80}, {1, 0}},
        Aperture{{20, 110}, {40, 110}, {0, 1}},
    };
    const std::array diagonal{ApertureLight{{-4, -3}, WHITE, 180, 1, corner_openings}};
    const LightingScene diagonal_beams{._aperture_lights = diagonal};
    check(Lighting::is_lit({76, 52}, diagonal_beams), "Light entering the east wall must use the shared direction.");
    check(Lighting::is_lit({6, 92}, diagonal_beams), "Light entering the south wall must use the same direction.");
    check(!Lighting::is_lit({6, 82}, diagonal_beams), "The south beam must keep the projected width of its opening.");
}
