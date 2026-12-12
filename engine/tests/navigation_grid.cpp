#include "engine/navigation_grid.h"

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
    const std::array walls{
        Block{{40, 0, 20, 32}},
        Block{{40, 68, 20, 32}},
    };
    const NavigationGrid open({0, 0, 100, 100}, 10, 4, walls);
    const auto route = open.path({15, 15}, {85, 15});
    check(route.size() > 2 && route.back().x == 85, "The route must turn through the doorway.");

    const std::array closed_walls{walls[0], walls[1], Block{{40, 32, 20, 36}}};
    const NavigationGrid closed({0, 0, 100, 100}, 10, 4, closed_walls);
    check(closed.path({15, 15}, {85, 15}).empty(), "A closed doorway must separate the rooms.");
    check(move({35, 50}, {5, 0}, 4, closed_walls).x == 35, "A closed door must block movement.");

    auto open_walls = closed_walls;
    open_walls.back()._solid = false;
    const NavigationGrid passable({0, 0, 100, 100}, 10, 4, open_walls);
    check(!passable.path({15, 15}, {85, 15}).empty(), "A passable door must allow a route.");
    check(move({35, 50}, {5, 0}, 4, open_walls).x == 40, "An open leaf must allow entry.");
    check(move({50, 50}, {5, 0}, 4, open_walls).x == 55, "An open leaf must allow movement from inside.");
    check(!clear({35, 50}, {65, 50}, open_walls), "A passable door must still block sight.");

    const std::array corner{Block{{10, 0, 10, 10}}, Block{{0, 10, 10, 10}}};
    const NavigationGrid blocked_corner({0, 0, 30, 30}, 10, 4, corner);
    check(blocked_corner.path({5, 5}, {15, 15}).empty(), "A unit must not cut diagonally between touching obstacles.");
}
