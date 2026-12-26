#include "entities/residents.h"
#include "inventory.h"
#include "scene.h"

#include <raymath.h>

#include <array>
#include <cstdlib>
#include <iostream>

namespace {

using namespace thiefs_road::scene;
using State = WalkingResident::Attention;
using Noise = WalkingResident::Noise;
using Target = WalkingResident::PlayerTarget;

void check(bool condition, const char* message) {
    if (!condition) {
        std::cerr << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}

void full_search(float dt) {
    Level level;
    WalkingResident resident(level.navigation_obstacles());
    resident.reset(WalkingResident::Start::bedroom);
    const auto step = [&](Target target) {
        level.update_doors(std::array{resident.position(), target._position}, dt);
        check(!resident.update(dt, level.blocks(), target), "An unseen player must not be captured.");
    };

    // Движение у изголовья попадает в боковой сектор. Жилец должен
    // повернуться, заметить игрока и потерять его за кроватью.
    for (int i = 0; i < 1 / dt && resident.attention() != State::chasing; ++i) {
        step({{410, 670}});
    }
    check(resident.attention() == State::chasing, "The resident should spot the player near the bed.");
    step({{342, 750}});
    check(resident.attention() == State::searching, "The bed must break line of sight.");

    bool left = false, right = false, living = false, cooking = false, outside = false;
    bool alert = false, routine = false;
    bool diverted = false;
    int sweep_stops = 0;
    constexpr std::array corners{Vector2{342, 598}, Vector2{416, 401}, Vector2{950, 809}, Vector2{800, 809}};
    std::array<bool, corners.size()> checked{};
    for (int i = 0; i < 85 / dt; ++i) {
        const auto before = resident.attention();
        const bool interrupt = before == State::sweeping && !diverted;
        if (interrupt) {
            resident.hear(Noise::roll, {445, 657}, level.blocks());
            diverted = true;
        }
        // После потери прямой видимости игрок остаётся в тени.
        step({{242, 852}, false});
        const auto state = resident.attention();
        if (interrupt) check(state == State::investigating, "A nearby roll should interrupt the sweep.");
        const Vector2 p = resident.position();
        check(state != State::chasing, "A search must not track a hidden player.");
        if (state == State::scanning && before == State::investigating) {
            left |= p.x < bedroom_bed.x && p.y > bedroom_bed.y;
            right |= p.x > bedroom_bed.x + bedroom_bed.width && p.y > bedroom_bed.y;
        }
        if (state == State::scanning && before == State::sweeping) {
            ++sweep_stops;
            for (std::size_t j = 0; j < corners.size(); ++j) {
                const float distance = Vector2Distance(p, corners[j]);
                if (distance > 84 || !thiefs_road::engine::clear(p, corners[j], level.blocks())) continue;
                check(distance > 32, "A dead-end inspection should leave space before the wall.");
                checked[j] = true;
            }
            living |= CheckCollisionPointRec(p, lounge);
            cooking |= CheckCollisionPointRec(p, kitchen);
            outside |= p.y < house_footprint.y;
        }
        if (state == State::alert) alert = true;
        if (state == State::routine) {
            routine = true;
            break;
        }
    }
    check(left && right, "The resident should look around both sides of the bed.");
    for (bool inspected : checked) check(inspected, "Every dead end must be visible from an inspection stop.");
    check(diverted && sweep_stops == 14, "A diversion must not skip or duplicate a planned inspection.");
    check(living && cooking && outside, "The sweep must include the lounge, kitchen and yard.");
    check(alert && routine, "A completed search must progress through alertness and back to the routine.");
}

void check_window(float dt) {
    Level level;
    WalkingResident resident(level.navigation_obstacles());
    resident.reset(WalkingResident::Start::bedroom);
    const auto step = [&](std::optional<Target> target) {
        level.update_doors(std::array{resident.position()}, dt);
        check(!resident.update(dt, level.blocks(), target), "Glass must prevent capture.");
    };
    for (int i = 0; i < 10 / dt && Vector2Distance(resident.position(), {802, 716}) > 24; ++i) {
        step(std::nullopt);
    }
    const Target outside{{1012, 734}};
    step(outside);
    for (int i = 0; i < 1 / dt && resident.attention() == State::turning; ++i) step(outside);
    check(resident.attention() == State::investigating, "A sighting through the kitchen window needs a check.");
    bool used_door = false;
    for (int i = 0; i < 20 / dt && resident.attention() != State::scanning; ++i) {
        // После короткого появления в окне игрок успевает спрятаться.
        step(std::nullopt);
        const auto p = resident.position();
        used_door |= p.x > 612 && p.x < 674 && p.y > 376 && p.y < 388;
        check(resident.attention() == State::investigating || resident.attention() == State::scanning,
              "A window sighting alone must not trigger pursuit.");
    }
    const auto here = resident.position();
    check(used_door && resident.attention() == State::scanning && here.x > 990 &&
              Vector2Distance(here, outside._position) < 40,
          "The resident must exit through the front door and inspect the yard near the window.");
    step(Target{{here.x + 42, here.y}, false});
    check(resident.attention() == State::scanning, "The window check must not allow night vision.");
    for (int i = 0; i < 1 / dt && resident.attention() != State::chasing; ++i) step(Target{{here.x + 70, here.y}});
    check(resident.attention() == State::chasing, "Confirmed direct contact must interrupt window inspection.");

    const Window window({480, 710, 70, 8}, {0, 1});
    const std::array glass{window.collider()};
    WalkingResident observer(glass);
    observer.reset(WalkingResident::Start::bedroom);
    const std::array blocked{glass.front(), Block{{480, 720, 70, 8}}};
    const Target silhouette{{498, 745}};
    (void)observer.update(dt, blocked, silhouette);
    check(observer.attention() == State::routine, "An obstruction beyond the pane must still hide the player.");
    (void)observer.update(dt, glass, Target{silhouette._position, false});
    check(observer.attention() == State::routine, "Glass must not reveal a player in the dark.");
    (void)observer.update(dt, glass, silhouette);
    check(observer.attention() == State::investigating, "A lit target across glass should prompt a check.");
}

void quiet_evening(float dt) {
    Level level;
    WalkingResident resident(level.navigation_obstacles());
    const auto step = [&](std::optional<Target> target = std::nullopt) {
        level.update_doors(std::array{resident.position()}, dt);
        check(!resident.update(dt, level.blocks(), target), "The distant player should not be captured.");
    };
    const auto seated = [&] { return CheckCollisionPointRec(resident.position(), computer_chair); };
    check(seated(), "The husband must start the heist at his computer.");
    float pouring = 0;
    bool back_at_desk = false;
    for (int i = 0; i < 145 / dt; ++i) {
        step();
        check(resident.attention() == State::routine, "Idle head turns must not raise suspicion.");
        if (i * dt < 75) check(seated(), "The resident must stay seated during his first glance.");
        if (resident.making_cola()) {
            check(Vector2Distance(resident.position(), {890, 708}) < 7, "Pouring must happen at the counter.");
            pouring += dt;
        }
        if (pouring > 0 && seated()) {
            back_at_desk = true;
            break;
        }
    }
    check(pouring > 5.9F && pouring < 6.1F && back_at_desk, "A drink break should end back at the computer.");

    // Игрок слева от кресла за пределами обычного сектора. Лишь при
    // повороте головы он пересечёт периферию, пока корпус смотрит на ПК.
    resident.reset();
    const Target side{{769, 530}};
    int frame = 0;
    while (resident.attention() == State::routine && frame * dt < 70) {
        step(side);
        ++frame;
    }
    check(frame * dt >= 55 && frame * dt < 67 && resident.attention() == State::turning && seated(),
          "A peripheral glimpse during the minute glance should prompt a turn before pursuit.");
    for (int i = 0; i < 1 / dt && resident.attention() != State::chasing; ++i) step(side);
    check(resident.attention() == State::chasing, "Looking directly at the intruder should confirm the sighting.");

    // При взгляде в другую сторону виден двор через окно у монитора.
    // После обнаружения цель исчезает, а путь начинается от выхода из кресла.
    resident.reset();
    const Target outside{{1035, 463}};
    for (int i = 0; i < 70 / dt && resident.attention() == State::routine; ++i) step(outside);
    check(resident.attention() == State::turning && seated(),
          "The seated resident should first turn to movement beyond the right-hand window.");
    for (int i = 0; i < 1 / dt && resident.attention() == State::turning; ++i) step(outside);
    check(resident.attention() == State::investigating, "Direct sight through the window should prompt a yard check.");
    for (int i = 0; i < 15 / dt && resident.attention() == State::investigating; ++i) step();
    check(resident.attention() == State::scanning && Vector2Distance(resident.position(), outside._position) < 30,
          "The resident must get out of the chair and reach the window from the yard.");

    resident.reset(WalkingResident::Start::bedroom);
    for (int i = 0; i < 15 / dt && !resident.making_cola(); ++i) step();
    check(resident.making_cola(), "The resident should start pouring at the counter.");
    step(Target{{850, 710}, false});
    check(resident.making_cola(), "A hidden player should not interrupt pouring.");
    for (int i = 0; i < 1 / dt && resident.attention() != State::investigating; ++i) step(Target{{850, 710}});
    check(!resident.making_cola() && resident.attention() == State::investigating,
          "Spotting a nearby intruder must interrupt pouring.");
}

void check_entrance(float dt) {
    Level level;
    WalkingResident husband(level.navigation_obstacles());
    WalkingResident wife(level.navigation_obstacles(), WalkingResident::Role::wife);
    constexpr Vector2 outside{643, 330};
    constexpr Vector2 entrance{643, 382};
    const auto opened = level.update_doors(std::array{outside, husband.position()}, dt);
    check(opened._entrance && Vector2Equals(*opened._entrance, entrance) && !opened._bedroom,
          "The entrance should emit its own opening event.");
    husband.hear(Noise::entrance, *opened._entrance, level.blocks());
    wife.hear(Noise::entrance, *opened._entrance, level.blocks());
    bool turned = false;
    bool approached = false;
    bool inspected = false;
    for (int i = 0; i < 7 / dt; ++i) {
        const auto events = level.update_doors(std::array{outside, husband.position()}, dt);
        check(!events._entrance, "Holding the front door open must not repeat its sound.");
        check(!husband.update(dt, level.blocks(), Target{outside, false}) && husband.attention() != State::chasing,
              "The creak must not reveal a player in darkness.");
        turned |= husband.attention() == State::scanning && CheckCollisionPointRec(husband.position(), computer_chair);
        approached |= husband.attention() == State::investigating && Vector2Distance(husband.position(), entrance) < 70;
        if (husband.attention() == State::scanning && Vector2Distance(husband.position(), entrance) < 12) {
            inspected = true;
            break;
        }
    }
    check(turned && approached && inspected, "The seated husband should turn, stand up and inspect the entrance.");
    check(wife.attention() == State::sleeping, "The sleeping wife should not react to the door.");
    level.update_doors({}, 1);
    const auto both = level.update_doors(std::array{outside, Vector2{490, 630}}, dt);
    check(both._entrance && both._bedroom, "Simultaneous openings must preserve both sound events.");
}

void check_pickup(float dt) {
    WalkingResident resident({});
    const Vector2 seat = resident.position();
    const auto wait = [&](float duration) {
        for (int i = 0; i < duration / dt; ++i) (void)resident.update(dt, {});
    };
    const Vector2 left = Vector2Add(seat, {-115, 0});
    const std::array partition{Block{{840, 395, 10, 125}}};
    resident.hear(Noise::pickup, Vector2Add(seat, {-126, 0}), {});
    resident.hear(Noise::pickup, left, partition);
    wait(.2F);
    check(resident.attention() == State::routine, "Distance and walls must damp pickup noise.");

    resident.hear(Noise::pickup, left, {});
    wait(.4F);
    check(resident.attention() == State::scanning && Vector2Equals(resident.position(), seat),
          "A quiet pickup should make the seated resident look without getting up.");
    wait(1.F);
    check(resident.attention() == State::routine && Vector2Equals(resident.position(), seat),
          "A lone rustle should not send the resident searching.");
    wait(7.F);
    resident.hear(Noise::pickup, left, {});
    wait(.4F);
    check(Vector2Equals(resident.position(), seat), "Suspicion should fade while seated.");
    (void)resident.update(dt, {}, Target{Vector2Add(seat, {115, 0})});
    check(resident.attention() == State::scanning, "The resident must not look in the opposite direction.");
    (void)resident.update(dt, {}, Target{left});
    check(resident.attention() == State::investigating, "The gaze must turn toward the pickup sound.");

    resident.reset(WalkingResident::Start::bedroom);
    const Vector2 source = Vector2Add(resident.position(), {110, 0});
    resident.hear(Noise::pickup, source, {});
    wait(.35F);
    check(resident.attention() == State::scanning, "A nearby pickup should prompt a turn on foot.");
    resident.hear(Noise::pickup, source, {});
    wait(1.3F);
    check(resident.attention() == State::investigating, "Repeated pickup sounds should prompt a closer look.");

    WalkingResident wife({}, WalkingResident::Role::wife);
    wife.hear(Noise::pickup, pillow, {});
    (void)wife.update(dt, {});
    check(wife.attention() == State::sleeping, "A small rustle should not wake the sleeping resident.");
}

void check_corner_noise(float dt) {
    Level level;
    WalkingResident resident(level.navigation_obstacles());
    resident.reset(WalkingResident::Start::bedroom);
    const auto step = [&] {
        level.update_doors(std::array{resident.position()}, dt);
        (void)resident.update(dt, level.blocks());
    };
    for (int i = 0; i < 10 / dt && Vector2Distance(resident.position(), {802, 716}) > 8; ++i) step();
    constexpr Vector2 corner{800, 809};
    resident.hear(Noise::roll, corner, level.blocks());
    for (int i = 0; i < 6 / dt; ++i) {
        const auto before = resident.attention();
        step();
        const auto position = resident.position();
        check(Vector2Distance(position, corner) > 32, "A noise should not lead the resident all the way into a dead end.");
        if (before == State::investigating && resident.attention() == State::scanning) {
            check(Vector2Distance(position, corner) < 84 && thiefs_road::engine::clear(position, corner, level.blocks()),
                  "The inspection point must expose the hiding place.");
            (void)resident.update(dt, level.blocks(), Target{corner, false});
            check(resident.attention() == State::scanning, "A dark corner must still hide the player during inspection.");
            return;
        }
    }
    check(false, "The resident must stop and inspect the noisy passage.");
}

void check_all_thefts(float dt) {
    Level level;
    WalkingResident husband(level.navigation_obstacles());
    WalkingResident wife(level.navigation_obstacles(), WalkingResident::Role::wife);
    thiefs_road::Inventory bag;
    for (const auto& item : bag.items()) {
        level.reset();
        husband.reset();
        wife.reset();
        bag.reset();
        bag.take(item._kind);
        bool discovered = false;
        // При выключенном ПК жилец не садится в кресло. Даже в этом
        // случае он должен заметить пустой стол на обычном маршруте.
        for (int i = 0; i < 155 / dt && wife.attention() == State::sleeping; ++i) {
            level.update_doors(std::array{husband.position()}, dt);
            discovered |= husband.notice_missing(item._origin, level.blocks());
            (void)husband.update(dt, level.blocks(), std::nullopt, bag.powered(thiefs_road::Item::computer), &wife);
        }
        check(discovered, "Every missing item must be discoverable along the regular route.");
        check(wife.attention() == State::waking && Vector2Distance(husband.position(), pillow) < 52,
              "Every theft should bring the husband to the head of the bed before waking his wife.");
    }
}

void joint_search(float dt) {
    Level level;
    WalkingResident husband(level.navigation_obstacles());
    WalkingResident wife(level.navigation_obstacles(), WalkingResident::Role::wife);
    husband.reset(WalkingResident::Start::bedroom);
    constexpr Vector2 tools{776, 763};
    const auto step = [&](std::optional<Target> target = std::nullopt) {
        level.update_doors(std::array{husband.position(), wife.position()}, dt);
        husband.notice_missing(tools, level.blocks());
        (void)husband.update(dt, level.blocks(), target, true, &wife);
        (void)wife.update(dt, level.blocks());
    };
    step();
    check(wife.attention() == State::sleeping, "An undiscovered theft should not wake the wife.");
    for (int i = 0; i < 15 / dt && husband.attention() != State::approaching_bed; ++i) step();
    check(husband.attention() == State::approaching_bed && wife.attention() == State::sleeping,
          "The wife must stay asleep when the husband discovers the theft in the kitchen.");
    const Target intruder{Vector2Add(husband.position(), {0, 40})};
    for (int i = 0; i < 1.2F / dt && husband.attention() != State::chasing; ++i) step(intruder);
    check(husband.attention() == State::chasing, "A confirmed sighting must interrupt the walk to the bedroom.");
    float time_at_bed = 0;
    for (int i = 0; i < 30 / dt && wife.attention() == State::sleeping; ++i) {
        step();
        if (husband.attention() == State::warning) {
            check(Vector2Distance(husband.position(), pillow) < 52, "The wake gesture must happen by the pillow.");
            time_at_bed += dt;
        }
    }
    check(wife.attention() == State::waking && time_at_bed > .7F,
          "The husband must resume his approach and stop to wake his wife.");
    bool inspected_bedroom = false, left_room = false, returned = false;
    for (int i = 0; i < 90 / dt && wife.attention() != State::sleeping; ++i) {
        step();
        inspected_bedroom |= wife.attention() == State::scanning && CheckCollisionPointRec(wife.position(), bedroom);
        left_room |= CheckCollisionPointRec(wife.position(), lounge);
        returned |= wife.attention() == State::returning;
    }
    check(inspected_bedroom && left_room && returned && wife.attention() == State::sleeping,
          "The wife must search independently, exit the bedroom, then go back to sleep.");
    husband.reset(WalkingResident::Start::bedroom);
    for (int i = 0; i < 20 / dt && wife.attention() == State::sleeping; ++i) step();
    bool caught = false;
    for (int i = 0; i < 3 / dt && !caught; ++i) {
        caught = wife.update(dt, level.blocks(), Target{{435, 668}});
    }
    check(caught, "The wife should be able to catch a nearby player during her search.");
    wife.reset();
    check(wife.attention() == State::sleeping && Vector2Equals(wife.position(), pillow),
          "A fresh heist must put the wife back in bed.");
}

}  // namespace

int main() {
    for (float dt : {1.F / 30, 1.F / 60, 1.F / 144}) {
        full_search(dt);
        check_window(dt);
        quiet_evening(dt);
        check_entrance(dt);
        check_pickup(dt);
        check_corner_noise(dt);
        check_all_thefts(dt);
        joint_search(dt);
    }

    constexpr float tick = 1.F / 60;
    WalkingResident resident({});
    resident.reset(WalkingResident::Start::bedroom);
    resident.hear(Noise::roll, {900, 690}, {});
    (void)resident.update(tick, {});
    check(resident.attention() == State::routine, "Distant noise must be ignored.");
    const std::array partition{Block{{445, 600, 12, 150}}};
    resident.hear(Noise::step, {400, 684}, partition);
    (void)resident.update(tick, partition);
    check(resident.attention() == State::routine, "A wall should muffle footsteps.");
    resident.hear(Noise::step, {460, 710}, {});
    (void)resident.update(tick, {});
    check(resident.attention() == State::scanning, "A footstep should draw attention.");
    resident.hear(Noise::step, {435, 720}, {});
    for (int i = 0; i < 73; ++i) (void)resident.update(tick, {});
    check(resident.attention() == State::investigating, "Repeated nearby steps should prompt investigation.");
    for (int i = 0; i < 60 && resident.attention() != State::chasing; ++i)
        (void)resident.update(tick, {}, Target{{420, 736}});
    check(resident.attention() == State::chasing, "Seeing the player must interrupt investigation.");

    resident.reset(WalkingResident::Start::bedroom);
    const Vector2 missing{450, 735};
    const std::array wall{Block{{470, 690, 8, 80}}};
    check(!resident.notice_missing(missing, wall), "Hidden theft must not wake the wife.");
    (void)resident.update(tick, wall);
    check(resident.attention() == State::routine, "A missing object behind a wall must go unnoticed.");
    check(resident.notice_missing(missing, {}), "Discovering the theft must trigger a warning.");
    for (int i = 0; i < 74; ++i) (void)resident.update(tick, {});
    check(resident.attention() == State::investigating, "A visible theft should provoke a search.");
    for (int i = 0; i < 4800; ++i) {
        check(!resident.notice_missing(missing, {}), "A theft should be reported only once.");
        (void)resident.update(tick, {});
    }
    check(resident.attention() == State::routine, "The same theft must not restart the search indefinitely.");
    resident.hear(Noise::door, Vector2Add(resident.position(), {50, 0}), {});
    (void)resident.update(tick, {});
    check(resident.attention() == State::scanning, "An opening door should draw attention.");
    resident.reset(WalkingResident::Start::bedroom);
    (void)resident.update(tick, {});
    check(resident.attention() == State::routine, "A new heist must clear suspicion and search memory.");
}
