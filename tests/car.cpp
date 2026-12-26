#include "entities/player.h"
#include "scene.h"
#include <raymath.h>

#include <cstdlib>
#include <iostream>

namespace {

void check(bool condition, const char* message) {
    if (!condition) {
        std::cerr << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}

}  // namespace

int main() {
    using namespace thiefs_road::scene;
    Car car(parking_spot);
    check(!thiefs_road::engine::overlaps(spawn, 10, car.collider()), "Spawn must be outside the car.");
    constexpr Vector2 away{parking_spot.x + 82, parking_spot.y};
    for (float dt : {1.F / 30, 1.F / 60, 1.F / 144}) {
        for (float side : {-1.F, 1.F}) {
            Player player;
            if (side < 0) player.update({0, -1}, false, 102.F / 155, 0, {});
            const Vector2 here = player.position();
            const Vector2 wing{parking_spot.x, parking_spot.y + side * 35};
            const Vector2 opposite{parking_spot.x, parking_spot.y - side * 14};
            const Vector2 seat{parking_spot.x - 6, parking_spot.y + side * 10};
            car.reset();
            car.update(dt, here);
            check(car.near_door() && !car.door_at(wing), "The nearby door should rise gradually.");
            car.update(1, here);
            check(car.door_at(wing) && car.door_at(seat), "The lifted door and doorway should be clickable.");
            check(!car.try_board(opposite) && !car.try_board(parking_spot) &&
                  !car.try_board({parking_spot.x + 45, parking_spot.y + side * 10}),
                  "Clicking the other door, roof or hood must not start extraction.");
            car.update(dt, away);
            check(!car.near_door() && !car.try_board(wing), "Stepping away must disable boarding immediately.");
            car.update(1, away);
            car.update(dt, here);
            check(!car.door_at(wing), "The door should have closed after walking away.");
            check(car.try_board(seat) && !car.boarding_target() && !car.try_board(seat),
                  "Clicking during lift should wait for the door to open and ignore repeated clicks.");
            for (int i = 0; i < 2 / dt && !car.inside(); ++i) {
                if (const auto goal = car.boarding_target()) {
                    check(Vector2Equals(*goal, seat), "The player must board on the chosen side.");
                    player.board(*goal, dt);
                }
                car.update(dt, player.position());
            }
            check(car.inside() && Vector2Distance(player.position(), seat) < 1,
                  "The player must reach the seat before the door shuts.");
            car.update(.4F, player.position());
            check(Vector2Equals(car.position(), parking_spot), "The car must wait for the door to close.");
            const float edge = parking_spot.x + 510;
            for (int i = 0; i < 1 / dt; ++i) car.update(dt, player.position());
            const float speed_sample = car.position().x - parking_spot.x;
            check(speed_sample > 100 && !car.extraction_complete(edge), "Results must wait until the car leaves the screen.");
            for (int i = 0; i < 1 / dt; ++i) car.update(dt, player.position());
            check(car.position().x > parking_spot.x + 2 * speed_sample && car.extraction_complete(edge),
                  "The car should accelerate out of view.");
            car.reset();
            check(!car.inside() && !car.near_door() && Vector2Equals(car.position(), parking_spot),
                  "A new heist should restore the parked car.");
        }
    }
}
