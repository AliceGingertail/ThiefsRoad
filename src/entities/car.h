#pragma once

#include "engine/entity.h"

#include <optional>

namespace thiefs_road::scene {

class Car final : public engine::SolidEntity {
public:
    explicit Car(Vector2 parking_spot);

    [[nodiscard]] engine::Block collider() const override;
    void reset();
    void update(float seconds, Vector2 player);
    [[nodiscard]] bool near_door() const;
    [[nodiscard]] bool door_at(Vector2 cursor) const;
    [[nodiscard]] bool try_board(Vector2 cursor);
    [[nodiscard]] std::optional<Vector2> boarding_target() const;
    [[nodiscard]] bool inside() const;
    [[nodiscard]] bool extraction_complete(float right_edge) const;
    void draw() const override;
    void draw_glow() const;
    void draw_door_hint() const;

private:
    enum class Stage { parked, boarding, closing, driving };
    [[nodiscard]] float door_lift(float side) const;
    [[nodiscard]] Vector2 seat() const;
    Vector2 _parking_spot;
    Stage _stage{Stage::parked};
    float _side{};
    float _lift{};
    float _drive_time{};
};

}  // namespace thiefs_road::scene
