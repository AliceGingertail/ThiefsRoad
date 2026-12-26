#pragma once

#include "engine/ai/search_planner.h"
#include "engine/entity.h"
#include "engine/navigation_grid.h"

#include <optional>

namespace thiefs_road::scene {

class SleepingResident final : public engine::Entity {
public:
    SleepingResident();

    void reset();
    void update(float seconds, bool warned = false, bool occupied = true);
    void draw() const override;
    void draw_sleep_hint(Camera2D camera) const;

private:
    float _sleep_clock{};
    float _lift{};
    bool _occupied{true};
};

class WalkingResident final : public engine::Entity {
public:
    enum class Role { husband, wife };
    enum class Start { computer, bedroom };
    enum class Attention { routine, turning, scanning, chasing, searching, investigating, sweeping, alert,
                           approaching_bed, warning, sleeping, waking, returning, lying_down };
    enum class Noise { step, roll, door, entrance, pickup };

    struct PlayerTarget {
        Vector2 _position;
        bool _lit{true};
        bool _rolling{};
    };

    explicit WalkingResident(std::span<const engine::Block> navigation_obstacles, Role role = Role::husband);

    void reset(Start start = Start::computer);
    [[nodiscard]] bool update(float seconds, std::span<const engine::Block> blocks,
                              std::optional<PlayerTarget> player = std::nullopt, bool computer_powered = true,
                              WalkingResident* wife = nullptr);
    [[nodiscard]] Attention attention() const { return _attention; }
    [[nodiscard]] bool making_cola() const { return _attention == Attention::routine && _pouring; }
    void hear(Noise noise, Vector2 source, std::span<const engine::Block> blocks);
    bool notice_missing(Vector2 original_position, std::span<const engine::Block> blocks);
    void draw() const override;
    void draw_alert(Camera2D camera) const;

private:
    static constexpr float arm_length = 28.F;
    static constexpr float warning_duration = .85F;
    enum class AfterScan { resume, follow_clue, next_site, peek, listen_at_desk };
    struct Clue {
        Vector2 _position;
        float _weight;
        float _remaining;
    };

    void suspect(Vector2 position, float weight);
    bool observe(float seconds, std::optional<PlayerTarget> player, std::span<const engine::Block> blocks);
    void turn_to_glimpse(float seconds);
    void check_sighting(Vector2 point, float seconds);
    void investigate();
    void inspect_window(Rectangle frame, Vector2 sighting);
    void approach_bed(float seconds, std::span<const engine::Block> blocks, WalkingResident& wife);
    void wake();
    void join_search();
    void next_site();
    void update_investigation(float seconds, std::span<const engine::Block> blocks);
    void update_search(float seconds, std::span<const engine::Block> blocks);
    bool stalled(Vector2 previous, float seconds);
    void update_routine(float seconds, std::span<const engine::Block> blocks, bool computer_powered);
    void sit_down();
    void update_glance(float seconds);
    void update_seat(float seconds, bool computer_powered);
    void draw_cola(float time) const;
    void pursue(float seconds, std::span<const engine::Block> blocks);
    void start_scan(float side, AfterScan after, float turn = 0);
    void scan(float seconds);
    void set_path(Vector2 goal, float snap_distance = 18);
    bool follow_path(float speed, float seconds, std::span<const engine::Block> blocks);
    void move_toward(Vector2 goal, float speed, float seconds, std::span<const engine::Block> blocks);

    Role _role;
    float _bed_progress{};
    std::optional<Vector2> _window;
    float _window_memory{};
    engine::NavigationGrid _navigation;
    std::vector<Vector2> _path;
    Vector2 _path_goal{};
    Vector2 _last_seen{};
    Vector2 _escape_direction{};
    engine::ai::SearchPlanner _search;
    std::optional<engine::ai::Inspection> _pending_site;
    std::optional<Clue> _clue;
    std::vector<Vector2> _noticed_missing;
    std::optional<Vector2> _theft_to_report;
    Vector2 _look_at{};
    float _suspicion{};
    float _glance_in{};
    bool _full_sweep{};
    std::size_t _waypoint{};
    std::size_t _destination{1};
    Attention _attention{Attention::routine};
    float _wait{};
    float _rest_heading{};
    bool _pouring{};
    bool _visit_sofa{true};
    bool _at_computer{};
    float _seat_progress{};
    float _desk_time{};
    float _look_in{};
    float _head_turn{};
    float _heading{};
    float _stride{};
    AfterScan _after_scan{AfterScan::resume};
    float _scan_heading{};
    float _scan_turn{};
    float _scan_side{};
    float _scan_remaining{};
    Attention _before_turn{Attention::routine};
    Vector2 _glimpse{};
    float _turn_remaining{};
    float _stalled{};
    float _replan{};
    float _confirmation{};
};

}  // namespace thiefs_road::scene
