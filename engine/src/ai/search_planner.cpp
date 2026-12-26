#include "engine/ai/search_planner.h"

#include <raymath.h>

#include <algorithm>

namespace thiefs_road::engine::ai {

void SearchPlanner::begin(std::span<const SearchSite> sites, unsigned room, Vector2 clue, Vector2 direction,
                          bool full_sweep) {
    _remaining.assign(sites.begin(), sites.end());
    _other_side.reset();
    _room = room;
    _clue = clue;
    _direction = Vector2Normalize(direction);
    _local = true;
    _full_sweep = full_sweep;
}

std::optional<Inspection> SearchPlanner::next(Vector2 from) {
    if (_other_side) {
        const auto result = _other_side;
        _other_side.reset();
        _local = false;
        return result;
    }
    if (_remaining.empty() || (!_local && !_full_sweep)) return std::nullopt;

    // Сначала проверяем комнату с уликой. Внутри неё приоритет получает
    // укрытие по ходу движения цели. После этого выгоднее закончить обход
    // текущей комнаты, чем бегать через один и тот же дверной проём.
    // Координаты скрывшейся цели в планировщик вообще не передаются.
    const auto score = [&](const SearchSite& site) {
        const Vector2 offset = Vector2Subtract(site._focus, _clue);
        const float alignment = Vector2DotProduct(Vector2Normalize(offset), _direction);
        const float proximity = Vector2Distance(_local ? _clue : from, site._focus);
        return (site._room == _room ? 100.F : 0.F) + (_local ? 35.F : 12.F) * alignment - .1F * proximity;
    };
    const auto best = std::ranges::max_element(_remaining, {}, score);
    const auto [room, focus, view, other] = *best;
    _remaining.erase(best);
    _room = room;

    // Удаляем место из очереди один раз. Даже если путь к одной стороне
    // перекрыт, агент попробует вторую и не зациклится на первой.
    if (!other) {
        const Inspection stop{view, focus, _local, true};
        _local = false;
        return stop;
    }
    const bool closer = Vector2DistanceSqr(from, view) <= Vector2DistanceSqr(from, *other);
    _other_side = Inspection{closer ? *other : view, focus, _local};
    return Inspection{closer ? view : *other, focus, _local};
}

}  // namespace thiefs_road::engine::ai
