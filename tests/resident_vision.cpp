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

// Проверяем углы вне ближнего круга, где направление взгляда уже важно.
Vector2 target(const WalkingResident& resident, float degrees, float distance = 100) {
    return Vector2Add(resident.position(), Vector2Rotate({distance, 0}, 2.25F + degrees * DEG2RAD));
}

}  // namespace

int main() {
    WalkingResident resident({});
    for (float side : {-1.F, 1.F}) {
        resident.reset(WalkingResident::Start::bedroom);
        const Vector2 position = resident.position();
        const Vector2 peripheral = target(resident, side * 82);
        check(!resident.update(tick, {}, PlayerTarget{peripheral}) && resident.attention() == Attention::turning &&
                  Vector2DistanceSqr(position, resident.position()) == 0,
              "A peripheral sighting should only make the resident turn.");
        for (int frame = 0; frame < 30 && resident.attention() == Attention::turning; ++frame) {
            check(!resident.update(tick, {}, PlayerTarget{peripheral}), "The resident must close the distance before capturing the player.");
        }
        check(resident.attention() == Attention::investigating, "Turning toward a lit target should trigger a check.");
        for (int i = 0; i < 12; ++i) (void)resident.update(tick, {}, PlayerTarget{peripheral});
        check(resident.attention() == Attention::investigating && Vector2Distance(resident.position(), peripheral) < 90,
              "A direct sighting must prompt an approach before pursuit.");
        for (int i = 0; i < 18; ++i) (void)resident.update(tick, {}, PlayerTarget{peripheral});
        check(resident.attention() == Attention::chasing, "Sustained direct sight should confirm an intrusion.");

        resident.reset(WalkingResident::Start::bedroom);
        (void)resident.update(tick, {}, PlayerTarget{peripheral});
        for (int i = 0; i < 80; ++i) (void)resident.update(tick, {}, PlayerTarget{peripheral, false});
        check(resident.attention() == Attention::routine && Vector2Equals(position, resident.position()),
              "A fleeting peripheral glimpse must not send the resident to the target.");

        resident.reset(WalkingResident::Start::bedroom);
        (void)resident.update(tick, {}, PlayerTarget{target(resident, side * 46)});
        check(resident.attention() == Attention::turning, "The central sector must stop at 45 degrees on either side.");

        resident.reset(WalkingResident::Start::bedroom);
        check(!resident.update(tick, {}, PlayerTarget{target(resident, side * 44)}) && resident.attention() == Attention::investigating,
              "Entering the central sector should start an investigation.");

        resident.reset(WalkingResident::Start::bedroom);
        (void)resident.update(tick, {}, PlayerTarget{target(resident, side * 84, 55)});
        check(resident.attention() == Attention::turning, "Near peripheral vision must also require a turn.");

        resident.reset(WalkingResident::Start::bedroom);
        (void)resident.update(tick, {}, PlayerTarget{target(resident, side * 86)});
        check(resident.attention() == Attention::routine, "The resident must ignore a target outside both sectors.");
    }

    resident.reset(WalkingResident::Start::bedroom);
    const Vector2 player = target(resident, 0, 320);
    const Vector2 beyond = target(resident, 0, 350);
    const std::array far_wall{Block{{beyond.x - 6, beyond.y - 6, 12, 12}}};
    (void)resident.update(tick, far_wall, PlayerTarget{player});
    check(resident.attention() == Attention::investigating, "A distant target in front of the wall must be visible.");

    resident.reset(WalkingResident::Start::bedroom);
    const Vector2 between = Vector2Lerp(resident.position(), player, .5F);
    const std::array wall{Block{{between.x - 6, between.y - 6, 12, 12}}};
    (void)resident.update(tick, wall, PlayerTarget{player});
    check(resident.attention() == Attention::routine, "A wall in front of the target must block the resident's view.");

    resident.reset(WalkingResident::Start::bedroom);
    check(!resident.update(tick, {}) && resident.attention() == Attention::routine,
          "A hidden player should not trigger detection.");

    const Vector2 first_position = resident.position();
    const Vector2 behind = Vector2Add(first_position, {84, 0});
    (void)resident.update(tick, {}, PlayerTarget{target(resident, 0, 85), false});
    check(resident.attention() == Attention::routine, "Darkness must hide a player beyond three arm lengths.");
    (void)resident.update(tick, {}, PlayerTarget{behind, false, true});
    check(resident.attention() == Attention::routine, "A nearby roll must stay invisible.");
    const std::array divider{Block{{525, 662, 10, 40}}};
    (void)resident.update(tick, divider, PlayerTarget{behind});
    check(resident.attention() == Attention::routine, "Even a nearby target needs line of sight.");
    (void)resident.update(tick, {}, PlayerTarget{behind, false});
    (void)resident.update(tick, {}, PlayerTarget{target(resident, 0, 10), false});
    (void)resident.update(tick, {}, PlayerTarget{target(resident, 80, 45), false});
    check(resident.attention() == Attention::routine, "Darkness must hide even a nearby player in every direction.");
    (void)resident.update(tick, {}, PlayerTarget{behind});
    check(resident.attention() == Attention::turning, "Nearby movement in light should prompt a turn.");

    resident.reset(WalkingResident::Start::bedroom);
    const Vector2 visible = target(resident, 0, 70);
    bool caught = false;
    for (int frame = 0; frame < 60 && !caught; ++frame) {
        caught = resident.update(tick, {}, PlayerTarget{visible});
    }
    check(caught && Vector2Distance(first_position, resident.position()) > 45,
          "The resident must run toward a visible target and capture it at close range.");
    check(!resident.update(tick, {}, PlayerTarget{visible, true, true}),
          "A player hidden by a roll must not be captured at close range.");

    for (int frame = 0; frame < 250; ++frame) (void)resident.update(tick, {});
    check(resident.attention() != Attention::routine, "A confirmed intrusion should trigger a sustained search.");

    resident.reset(WalkingResident::Start::bedroom);
    const Vector2 lit = target(resident, 0, 70);
    const Vector2 in_shade = target(resident, 0, 140);
    const std::array lamp{PointLight{lit, WHITE, 70, 1}};
    const LightingScene room{._point_lights = lamp};
    const auto observe = [&](Vector2 position) {
        return resident.update(tick, {}, PlayerTarget{position, Lighting::is_lit(position, room)});
    };
    check(!observe(in_shade) && resident.attention() == Attention::routine,
          "A player in shadow should go unnoticed before the chase.");
    check(!observe(lit) && resident.attention() == Attention::investigating, "Light should expose the player.");
    for (int i = 0; i < 20; ++i) (void)observe(lit);
    for (int i = 0; i < 50; ++i) check(!observe(in_shade), "Investigation cannot catch a hidden target.");
    check(resident.attention() == Attention::scanning && Vector2Distance(resident.position(), lit) < 6,
          "Losing light before confirmation means checking only the last lit position.");

    resident.reset(WalkingResident::Start::bedroom);
    for (int i = 0; i < 30; ++i) (void)observe(lit);
    check(resident.attention() == Attention::chasing, "Continuous light should start pursuit.");
    for (int frame = 0; frame < 25; ++frame) {
        check(!resident.update(tick, {}, PlayerTarget{in_shade, false, true}), "A roll should evade capture.");
    }
    check(Vector2Distance(resident.position(), lit) < 1, "The resident must not track movement during a roll.");
    caught = false;
    for (int frame = 0; frame < 60 && !caught; ++frame) caught = observe(in_shade);
    check(caught, "Stepping into darkness with clear line of sight must not break pursuit.");

    resident.reset(WalkingResident::Start::bedroom);
    const std::array cover{Block{{300, 690, 12, 200}}};
    const Vector2 last_seen{340, 780};
    for (int i = 0; i < 30; ++i) (void)resident.update(tick, cover, PlayerTarget{lit});
    (void)resident.update(tick, cover, PlayerTarget{last_seen, false});
    for (int frame = 0; frame < 90 && resident.attention() != Attention::scanning; ++frame) {
        const Vector2 hidden{260, 730.F + frame};
        check(!resident.update(tick, cover, PlayerTarget{hidden}), "Cover should prevent capture.");
    }
    check(resident.attention() == Attention::scanning && Vector2Distance(resident.position(), last_seen) < 5,
          "After losing sight behind cover the resident should scan at the last seen position.");
    for (int frame = 0; frame < 75; ++frame) (void)resident.update(tick, cover, PlayerTarget{{260, 790}});
    check(resident.attention() == Attention::investigating,
          "After the first scan the resident should check the nearest hiding place.");

    resident.reset(WalkingResident::Start::bedroom);
    for (int i = 0; i < 30; ++i) (void)observe(lit);
    (void)resident.update(tick, cover, PlayerTarget{{260, 730}, false});
    check(resident.attention() == Attention::searching, "Cover must break pursuit in the dark.");
    for (int i = 0; i < 45; ++i) {
        check(!resident.update(tick, {}, PlayerTarget{lit, false}) && resident.attention() != Attention::chasing,
              "Stepping back into clear view in darkness must not restart pursuit.");
    }

    resident.reset(WalkingResident::Start::bedroom);
    const Vector2 distant{1100, 700};
    for (int i = 0; i < 30; ++i) (void)observe(lit);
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
    const Vector2 side = Vector2Add(sitter.position(), {-100, 0});
    (void)sitter.update(tick, furniture, PlayerTarget{side});
    check(sitter.attention() == Attention::turning, "A seated resident should turn toward peripheral movement.");
    for (int frame = 0; frame < 60; ++frame) (void)sitter.update(tick, furniture, PlayerTarget{side, false});
    (void)sitter.update(tick, furniture, PlayerTarget{side});
    check(sitter.attention() == Attention::turning && CheckCollisionPointRec(sitter.position(), chair),
          "After a brief glimpse the seated resident should face the monitor again.");
    sitter.reset();
    for (int frame = 0; frame < 900 && !CheckCollisionPointRec(sitter.position(), chair); ++frame) {
        (void)sitter.update(tick, furniture);
    }
    for (int frame = 0; frame < 30; ++frame) (void)sitter.update(tick, furniture);
    check(CheckCollisionPointRec(sitter.position(), chair), "The resident should sit in the computer chair.");
    const Vector2 intruder{sitter.position().x, chair.y - 60};
    check(!sitter.update(tick, furniture, PlayerTarget{intruder}) && sitter.attention() == Attention::investigating,
          "The occupied chair must not block the resident's view.");
    check(CheckCollisionPointRec(sitter.position(), chair), "Standing up should take more than one frame.");
    caught = false;
    for (int frame = 0; frame < 90 && !caught; ++frame) {
        caught = sitter.update(tick, furniture, PlayerTarget{intruder});
    }
    check(caught, "The resident should leave the chair and pursue the intruder without getting stuck.");
}
