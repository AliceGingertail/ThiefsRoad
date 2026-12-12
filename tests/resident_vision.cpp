#include "entities/residents.h"
#include "engine/lighting.h"
#include "scene.h"

#include <raymath.h>

#include <array>
#include <cstdlib>
#include <iostream>

using thiefs_road::engine::Block;
using thiefs_road::engine::Lighting;
using thiefs_road::engine::LightingScene;
using thiefs_road::engine::PointLight;
using thiefs_road::scene::WalkingResident;

namespace {

using Attention = WalkingResident::Attention;
using PlayerTarget = WalkingResident::PlayerTarget;
constexpr float tick = 1.F / 60;

void check(bool condition, const char* message) {
    if (!condition) {
        std::cerr << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}

Vector2 target(const WalkingResident& resident, float degrees, float distance = 70) {
    return Vector2Add(resident.position(), Vector2Rotate({distance, 0}, 2.25F + degrees * DEG2RAD));
}

}  // namespace

int main() {
    WalkingResident resident({});
    for (float side : {-1.F, 1.F}) {
        resident.reset();
        const Vector2 position = resident.position();
        const Vector2 peripheral = target(resident, side * 65);
        check(!resident.update(tick, {}, PlayerTarget{peripheral}) && resident.attention() == Attention::scanning &&
                  Vector2DistanceSqr(position, resident.position()) == 0,
              "A peripheral sighting should stop the resident to look around.");
        for (int frame = 0; frame < 30 && resident.attention() == Attention::scanning; ++frame) {
            check(!resident.update(tick, {}, PlayerTarget{peripheral}), "The resident must close the distance before capturing the player.");
        }
        check(resident.attention() == Attention::chasing, "The sight sector must turn with the resident during a scan.");

        resident.reset();
        (void)resident.update(tick, {}, PlayerTarget{target(resident, side * 46)});
        check(resident.attention() == Attention::scanning, "The central sector must stop at 45 degrees on either side.");

        resident.reset();
        check(!resident.update(tick, {}, PlayerTarget{target(resident, side * 44)}) && resident.attention() == Attention::chasing,
              "Entering the central sector should start the chase.");

        resident.reset();
        (void)resident.update(tick, {}, PlayerTarget{target(resident, side * 74)});
        check(resident.attention() == Attention::scanning, "The side sector must extend 30 degrees beyond the central one.");

        resident.reset();
        (void)resident.update(tick, {}, PlayerTarget{target(resident, side * 76)});
        check(resident.attention() == Attention::routine, "The resident must ignore a target outside both sectors.");
    }

    resident.reset();
    const Vector2 player = target(resident, 0, 320);
    const Vector2 beyond = target(resident, 0, 350);
    const std::array far_wall{Block{{beyond.x - 6, beyond.y - 6, 12, 12}}};
    (void)resident.update(tick, far_wall, PlayerTarget{player});
    check(resident.attention() == Attention::chasing, "A distant target in front of the wall must be visible.");

    resident.reset();
    const Vector2 between = Vector2Lerp(resident.position(), player, .5F);
    const std::array wall{Block{{between.x - 6, between.y - 6, 12, 12}}};
    (void)resident.update(tick, wall, PlayerTarget{player});
    check(resident.attention() == Attention::routine, "A wall in front of the target must block the resident's view.");

    resident.reset();
    check(!resident.update(tick, {}) && resident.attention() == Attention::routine,
          "A hidden player should not trigger detection.");

    const Vector2 first_position = resident.position();
    const Vector2 visible = target(resident, 0);
    bool caught = false;
    for (int frame = 0; frame < 45 && !caught; ++frame) {
        caught = resident.update(tick, {}, PlayerTarget{visible});
    }
    check(caught && Vector2Distance(first_position, resident.position()) > 45,
          "The resident must run toward a visible target and capture it at close range.");
    check(!resident.update(tick, {}, PlayerTarget{visible, true, true}),
          "A player hidden by a roll must not be captured at close range.");

    for (int frame = 0; frame < 250; ++frame) (void)resident.update(tick, {});
    check(resident.attention() == Attention::routine, "The resident must return to the routine after losing the target.");

    resident.reset();
    const Vector2 lit = target(resident, 0, 70);
    const Vector2 in_shade = target(resident, 0, 140);
    const std::array lamp{PointLight{lit, WHITE, 70, 1}};
    const LightingScene room{._point_lights = lamp};
    const auto observe = [&](Vector2 position) {
        return resident.update(tick, {}, PlayerTarget{position, Lighting::is_lit(position, room)});
    };
    check(!observe(in_shade) && resident.attention() == Attention::routine,
          "A player in shadow should go unnoticed before the chase.");
    check(!observe(lit) && resident.attention() == Attention::chasing, "Light should expose the player.");
    for (int frame = 0; frame < 25; ++frame) {
        check(!resident.update(tick, {}, PlayerTarget{in_shade, false, true}), "A roll should evade capture.");
    }
    check(Vector2Distance(resident.position(), lit) < 1, "The resident must not track movement during a roll.");
    caught = false;
    for (int frame = 0; frame < 60 && !caught; ++frame) caught = observe(in_shade);
    check(caught, "Stepping into darkness with clear line of sight must not break pursuit.");

    resident.reset();
    const std::array cover{Block{{300, 690, 12, 200}}};
    const Vector2 last_seen{340, 780};
    (void)resident.update(tick, cover, PlayerTarget{lit});
    (void)resident.update(tick, cover, PlayerTarget{last_seen, false});
    for (int frame = 0; frame < 90 && resident.attention() != Attention::scanning; ++frame) {
        const Vector2 hidden{260, 730.F + frame};
        check(!resident.update(tick, cover, PlayerTarget{hidden}), "Cover should prevent capture.");
    }
    check(resident.attention() == Attention::scanning && Vector2Distance(resident.position(), last_seen) < 5,
          "After losing sight behind cover the resident should scan at the last seen position.");
    for (int frame = 0; frame < 75; ++frame) (void)resident.update(tick, cover, PlayerTarget{{260, 790}});
    check(resident.attention() == Attention::routine, "The resident should resume patrol after the search.");

    resident.reset();
    const Vector2 distant{1100, 700};
    (void)observe(lit);
    (void)observe(distant);
    for (int frame = 0; frame < 200 && resident.attention() != Attention::scanning; ++frame) {
        (void)resident.update(tick, {});
    }
    check(resident.attention() == Attention::scanning && Vector2Distance(resident.position(), distant) < 5,
          "A long approach must not time out before the resident reaches the last sighting.");

    // Isolate the chair so a target in front is visible without the desk in the way.
    constexpr auto chair = thiefs_road::scene::computer_chair;
    const std::array furniture{Block{chair}};
    WalkingResident sitter(furniture);
    for (int frame = 0; frame < 900 && !CheckCollisionPointRec(sitter.position(), chair); ++frame) {
        (void)sitter.update(tick, furniture);
    }
    for (int frame = 0; frame < 30; ++frame) (void)sitter.update(tick, furniture);
    check(CheckCollisionPointRec(sitter.position(), chair), "The resident should sit in the computer chair.");
    const Vector2 intruder{sitter.position().x, chair.y - 60};
    check(!sitter.update(tick, furniture, PlayerTarget{intruder}) && sitter.attention() == Attention::chasing,
          "The occupied chair must not block the resident's view.");
    check(CheckCollisionPointRec(sitter.position(), chair), "Standing up should take more than one frame.");
    caught = false;
    for (int frame = 0; frame < 90 && !caught; ++frame) {
        caught = sitter.update(tick, furniture, PlayerTarget{intruder});
    }
    check(caught, "The resident should leave the chair and pursue the intruder without getting stuck.");
}
