#pragma once

#include <raylib.h>

#include <optional>
#include <span>
#include <vector>

namespace thiefs_road::engine::ai {

// У мебели есть две стороны для обхода. У тупика достаточно одной
// точки внутри прохода, откуда виден его дальний конец (_focus).
struct SearchSite {
    unsigned _room;
    Vector2 _focus;
    Vector2 _view;
    std::optional<Vector2> _other_view{};
};

struct Inspection {
    Vector2 _position;
    Vector2 _look_at;
    bool _local;
    bool _dead_end{};
};

class SearchPlanner final {
public:
    void begin(std::span<const SearchSite> sites, unsigned room, Vector2 clue, Vector2 direction, bool full_sweep);
    [[nodiscard]] std::optional<Inspection> next(Vector2 from);

private:
    std::vector<SearchSite> _remaining;
    std::optional<Inspection> _other_side;
    unsigned _room{};
    Vector2 _clue{};
    Vector2 _direction{};
    bool _local{};
    bool _full_sweep{};
};

}  // namespace thiefs_road::engine::ai
