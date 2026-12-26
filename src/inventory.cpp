#include "inventory.h"
#include <raymath.h>

#include <algorithm>
#include <numeric>

namespace thiefs_road {
namespace {

constexpr int panel_x = 605;
constexpr int panel_y = 146;
constexpr Color text{232, 240, 240, 255};
constexpr Color muted{151, 174, 193, 255};
constexpr Color accent{103, 226, 195, 255};
constexpr float pickup_range = 51;
constexpr float lamp_radius = 10;

Rectangle item_bounds(const Loot& item) {
    const auto [x, y] = item._position;
    if (item._kind == Item::computer) return {x - 8, y - 12, 16, 24};
    return {x - 11, y - 7, 22, 14};
}

bool hit_item(const Loot& item, Vector2 cursor) {
    if (item._kind == Item::lamp) return CheckCollisionPointCircle(cursor, item._position, lamp_radius);
    if (CheckCollisionPointRec(cursor, item_bounds(item))) return true;
    // Ручка кейса и радиоприёмника выступает над корпусом.
    return (item._kind == Item::tools || item._kind == Item::radio) &&
           CheckCollisionPointRec(cursor, {item._position.x - 3, item._position.y - 10, 6, 3});
}

void draw_item(const Loot& item, bool marked) {
    const float x = item._position.x;
    const float y = item._position.y;
    const Color edge = marked ? accent : Color{118, 148, 151, 255};
    if (item._kind == Item::lamp) {
        DrawCircleV({x + 2, y + 3}, 11, {62, 42, 46, 255});
        DrawCircleV({x, y}, lamp_radius, {188, 132, 96, 255});
        DrawCircleV({x, y}, 7, item._on_display ? Color{255, 228, 172, 255} : Color{139, 116, 105, 255});
        if (marked) DrawCircleLinesV({x, y}, 13, accent);
        return;
    }
    const Rectangle bounds = item_bounds(item);
    DrawRectangleRec({bounds.x + 2, bounds.y + 3, bounds.width, bounds.height}, {37, 41, 58, 255});
    DrawRectangleRec(bounds, {83, 102, 122, 255});
    DrawRectangleLinesEx(bounds, 1.5F, edge);
    if (item._kind == Item::computer) {
        DrawRectangleRec({x - 5, y - 7, 10, 2}, edge);
        DrawRectangleRec({x - 5, y - 2, 10, 2}, edge);
        DrawRectangleRec({x - 4, y + 4, 3, 3}, accent);
    } else if (item._kind == Item::camera) {
        DrawCircleV({x + 3, y}, 5, {42, 57, 74, 255});
        DrawCircleV({x + 3, y}, 2.5F, accent);
    } else if (item._kind == Item::safe) {
        DrawRectangleLinesEx({x - 8, y - 4, 16, 8}, 1, {137, 151, 160, 255});
        DrawCircleV({x + 4, y}, 2, {214, 198, 169, 255});
    } else {
        DrawRectangleRec({x - 3, y - 10, 6, 3}, edge);
        DrawRectangleRec({x - 5, y + 2, 3, 3}, accent);
    }
}

}  // namespace

void Inventory::reset() {
    _loot = {{
        {Item::camera, "Camera kit", 4, 320, {420, 527}, {}},
        {Item::tools, "Tool case", 8, 115, {776, 763}, {}},
        {Item::safe, "Steel safe", 20, 650, {927, 575}, {}},
        {Item::computer, "Computer", 13, 540, {940, 417}, {}},
        {Item::lamp, "Floor lamp", 5, 90, {490, 443}, {}},
        {Item::radio, "Radio", 3, 120, {407, 444}, {}},
    }};
    for (auto& item : _loot) item._position = item._origin;
    _selected.reset();
}

int Inventory::weight() const {
    return std::accumulate(_loot.begin(), _loot.end(), 0, [](int sum, const Loot& item) {
        return sum + (item._carried ? item._kilograms : 0);
    });
}

int Inventory::value() const {
    return std::accumulate(_loot.begin(), _loot.end(), 0, [](int sum, const Loot& item) {
        return sum + (item._carried ? item._dollars : 0);
    });
}

bool Inventory::powered(Item item) const { return get(item)._on_display; }

std::optional<Item> Inventory::pickup_at(Vector2 cursor, Vector2 player, std::span<const scene::Block> blocks) const {
    // Проверяем предметы от верхнего к нижнему в порядке отрисовки.
    // Щелчок по недоступной вещи не должен подбирать соседнюю.
    for (auto it = _loot.rbegin(); it != _loot.rend(); ++it) {
        if (it->_carried || !hit_item(*it, cursor)) continue;
        if (Vector2DistanceSqr(player, it->_position) > pickup_range * pickup_range ||
            !engine::clear(player, it->_position, blocks, engine::interaction)) return std::nullopt;
        return it->_kind;
    }
    return std::nullopt;
}

void Inventory::take(Item item) {
    Loot& entry = _loot[static_cast<std::size_t>(item)];
    entry._carried = true;
    entry._on_display = false;
    if (!_selected) _selected = item;
}

void Inventory::select(int direction) {
    const int count = static_cast<int>(_loot.size());
    int index = _selected ? static_cast<int>(*_selected) : (direction > 0 ? -1 : 0);
    for (int step = 0; step < count; ++step) {
        index = (index + direction + count) % count;
        if (_loot[index]._carried) {
            _selected = _loot[index]._kind;
            return;
        }
    }
    _selected.reset();
}

bool Inventory::drop(Vector2 point, Vector2 forward, std::span<const scene::Block> blocks) {
    if (!_selected) return true;
    for (float turn : {0.F, PI * .5F, -PI * .5F, PI}) {
        const Vector2 candidate = Vector2Add(point, Vector2Rotate(Vector2Scale(forward, 29), turn));
        if (!engine::clear(point, candidate, blocks)) continue;
        if (std::ranges::any_of(blocks, [candidate](const auto& block) { return engine::overlaps(candidate, 11, block); })) continue;
        if (std::ranges::any_of(_loot, [candidate](const auto& item) {
            return !item._carried && Vector2DistanceSqr(candidate, item._position) < 24 * 24;
        })) continue;

        auto& item = _loot[static_cast<std::size_t>(*_selected)];
        item._position = candidate;
        item._carried = false;
        select(1);
        return true;
    }
    return false;
}

void Inventory::draw_items(std::optional<Item> highlighted) const {
    for (const auto& item : _loot) {
        if (!item._carried) draw_item(item, item._kind == highlighted);
    }
}

void Inventory::draw_panel(bool blocked) const {
    DrawRectangle(panel_x, panel_y, 328, 310, {12, 22, 34, 255});
    DrawRectangleLines(panel_x, panel_y, 328, 310, {48, 69, 87, 255});
    DrawText("INVENTORY", panel_x + 19, panel_y + 17, 26, text);
    DrawText(TextFormat("%d kg    /    LOOT $%d", weight(), value()), panel_x + 19, panel_y + 55, 17, muted);
    int y = panel_y + 83;
    for (const auto& item : _loot) {
        if (!item._carried) continue;
        const bool current = item._kind == _selected;
        if (current) DrawRectangle(panel_x + 14, y - 2, 300, 24, {35, 57, 68, 255});
        DrawText(item._name, panel_x + 19, y + 2, 17, current ? accent : text);
        DrawText(TextFormat("%d kg  $%d", item._kilograms, item._dollars), panel_x + 213, y + 2, 16, muted);
        y += 26;
    }
    const char* help = blocked ? "No room to drop the item here." : "ARROWS Select   G Drop   E/ESC Close";
    DrawText(help, panel_x + 19, panel_y + 276, 14, blocked ? Color{255, 161, 133, 255} : muted);
}

}  // namespace thiefs_road
