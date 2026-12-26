#pragma once

#include "engine/entity.h"

namespace thiefs_road::scene {

class Player final : public engine::Entity {
public:
    Player();
    void reset();
    void look_at(Vector2 point);
    void board(Vector2 seat, float seconds);
    void update(Vector2 input, bool roll, float seconds, int weight, std::span<const engine::Block> blocks);
    void draw() const override;
    void draw(float fall) const;
    [[nodiscard]] Vector2 facing() const;
    [[nodiscard]] float stamina() const { return _stamina; }
    [[nodiscard]] bool rolling() const { return _roll_time > 0; }

private:
    void step_to(Vector2 next);
    float _direction{-1.570796F};
    float _boarding{};
    float _stride{};
    Vector2 _foot_step{};
    float _roll_time{};
    float _stamina{1};
};

}  // namespace thiefs_road::scene
