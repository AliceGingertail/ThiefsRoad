#include "entities/player.h"
#include "inventory.h"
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
    using namespace thiefs_road;
    scene::Player player;
    const Vector2 right = Vector2Add(scene::spawn, {80, 0});
    player.look_at(right);
    player.update({0, -1}, false, .03F, 0, {});
    check(player.position().y < scene::spawn.y && player.facing().x > .99F,
          "Strafing should not change the heading.");
    player.look_at(player.position());
    check(player.facing().x > .99F, "The cursor at the player must preserve the heading.");
    player.update({0, 1}, true, .03F, 0, {});
    player.look_at(right);
    check(player.rolling() && player.facing().y > .99F, "A moving roll locks the movement direction.");
    player.reset();
    player.look_at(right);
    player.update({}, true, .03F, 0, {});
    check(player.rolling() && player.position().x > scene::spawn.x, "A stationary roll goes toward the cursor.");

    Inventory bag;
    const Vector2 lamp = bag.get(Item::lamp)._position;
    const Vector2 radio = bag.get(Item::radio)._position;
    const Vector2 between = Vector2Lerp(lamp, radio, .55F);
    check(bag.pickup_at(lamp, between, {}) == Item::lamp && bag.pickup_at(radio, between, {}) == Item::radio,
          "The cursor selects the item even if another one is closer.");
    check(!bag.pickup_at(between, between, {}) && !bag.pickup_at(Vector2Add(lamp, {9, 9}), between, {}),
          "Empty space and the corners around the round lamp are not targets.");
    check(!bag.pickup_at(lamp, Vector2Add(lamp, {0, 52}), {}), "The item must be within reach.");
    const engine::Block window{{lamp.x - 20, lamp.y - 10, 4, 20}, engine::glass | engine::interaction};
    check(!bag.pickup_at(lamp, between, {&window, 1}), "Glass blocks pickup.");
    bag.take(Item::lamp);
    check(!bag.pickup_at(lamp, between, {}), "A carried item cannot be picked up twice.");
    check(bag.drop(between, {0, 1}, {}) && bag.pickup_at(Vector2Add(between, {0, 29}), between, {}) == Item::lamp,
          "Dropped items can be picked up at their new location.");
}
