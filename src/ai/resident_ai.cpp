#include "../entities/residents.h"
#include "../scene.h"

#include <raymath.h>

#include <algorithm>
#include <array>
#include <cmath>

namespace thiefs_road::scene {
namespace {

constexpr float central_half_angle = 45 * DEG2RAD;
constexpr float peripheral_angle = 40 * DEG2RAD;
constexpr float confirmation_time = .45F;
constexpr float scan_duration = 1.15F;
constexpr float capture_radius = 19.F;
constexpr float investigate_at = 40;
constexpr float inspect_cover_at = 60;
constexpr float sweep_at = 80;

enum Area : unsigned { living_room, sleeping_room, cooking_room, yard };

// В дверных проёмах используем ту же разбивку, что и у комнат по обе
// стороны стены. Снаружи ближайшим ориентиром служит вход в дом.
Area area_at(Vector2 point) {
    if (!CheckCollisionPointRec(point, house_footprint)) return yard;
    if (point.y < bedroom.y - 6) return living_room;
    return point.x < kitchen.x - 6 ? sleeping_room : cooking_room;
}

constexpr Vector2 center(Rectangle box) {
    return {box.x + box.width * .5F, box.y + box.height * .5F};
}

// Точки подобраны по свободным проходам уровня. С одной стороны дивана
// виден зазор у стены, с другой — пространство между диваном и столом.
// До точек агент добирается по A*, включая обход закрывающей обзор мебели.
constexpr std::array<engine::ai::SearchSite, 10> sites{{
    {living_room, center(sofa), {494, 433}, Vector2{348, 494}},
    {living_room, center(computer_desk), {837, 464}, Vector2{939, 494}},
    {sleeping_room, center(bedroom_bed), {342, 738}, Vector2{502, 760}},
    {sleeping_room, {587, 788}, {606, 732}, Vector2{546, 780}},
    {cooking_room, center(dining_table), {692, 780}, Vector2{851, 752}},
    {yard, {643, 314}, {539, 348}, Vector2{738, 348}},

    // Сначала указано, куда смотреть, затем — где остановиться.
    // Из этой точки виден проход до дальнего угла.
    {living_room, {342, 598}, {346, 532}},  // между журнальным столом и стеной
    {living_room, {416, 401}, {490, 404}},  // узкий зазор за диваном
    {cooking_room, {950, 809}, {946, 756}}, // справа от плиты
    {cooking_room, {800, 809}, {850, 804}}, // под обеденным столом, до стула
}};

float turn_to(Vector2 from, Vector2 to, float heading) {
    const Vector2 offset = Vector2Subtract(to, from);
    if (Vector2LengthSqr(offset) < 1) return 0;
    return std::remainder(std::atan2(offset.y, offset.x) - heading, 2 * PI);
}

}  // namespace

void WalkingResident::hear(Noise noise, Vector2 source, std::span<const engine::Block> blocks) {
    if (_attention == Attention::sleeping || _attention == Attention::waking ||
        _attention == Attention::lying_down) return;
    // Радиус в единицах карты, вес — вклад одного события в подозрение.
    // Шаги требуют повторения, а отчётливый звук двери стоит проверить сразу.
    struct Sound { float _radius; float _weight; };
    constexpr std::array sounds{
        Sound{110, 22},  // шаг
        Sound{190, 60},  // перекат
        Sound{220, 48},  // межкомнатная дверь
        Sound{500, 66},  // входная дверь слышна и за компьютером
        Sound{125, 24},  // один шорох вызывает поворот, два подряд — проверку
    };
    const auto [radius, weight] = sounds[static_cast<std::size_t>(noise)];
    const float vigilance = _suspicion >= 20 ? 1.25F : 1.F;
    const float distance = Vector2Distance(_position, source);
    if (distance > radius * vigilance) return;

    // Стены и двери приглушают звук. У самой двери луч заканчивается
    // чуть раньше полотна, иначе оно заглушало бы собственный скрип.
    const bool door = noise == Noise::door || noise == Noise::entrance;
    const Vector2 end = Vector2MoveTowards(source, _position, door ? 10.F : 0.F);
    const bool muffled = !engine::clear(_position, end, blocks, engine::interaction);
    if (muffled && distance > radius * vigilance * .55F) return;

    // Жилец знает, где находится дверь. Для шагов и шорохов он получает
    // только примерный квадрат карты. Сам звук не раскрывает игрока.
    constexpr float cell = 24;
    const Vector2 estimate{std::round(source.x / cell) * cell, std::round(source.y / cell) * cell};
    suspect(door ? source : estimate, muffled ? weight * .65F : weight);

    // Звук относится к моменту снятия вещи с поверхности. Поворачиваемся
    // в эту сторону сразу, даже если уже оглядывались на шаги. Для пути
    // остаётся только примерный квадрат, координат игрока у жильца нет.
    if (noise != Noise::pickup || _attention == Attention::chasing || _attention == Attention::searching ||
        _attention == Attention::turning || _confirmation > 0 ||
        _attention == Attention::approaching_bed || _attention == Attention::warning) return;
    const float turn = turn_to(_position, source, _heading);
    auto after = AfterScan::follow_clue;
    if (_at_computer && _seat_progress == 1 && _suspicion < investigate_at && std::abs(turn) <= 100 * DEG2RAD) {
        after = AfterScan::listen_at_desk;
    } else if (_attention == Attention::investigating || _attention == Attention::sweeping) {
        after = AfterScan::next_site;
    } else if (_attention == Attention::scanning && _after_scan != AfterScan::listen_at_desk) {
        after = _after_scan;
    }
    start_scan(turn < 0 ? -1.F : 1.F, after, turn);
}

bool WalkingResident::notice_missing(Vector2 original_position, std::span<const engine::Block> blocks) {
    if (_attention == Attention::chasing || Vector2DistanceSqr(_position, original_position) > 160 * 160) return false;
    if (std::ranges::any_of(_noticed_missing, [&](Vector2 p) { return Vector2Equals(p, original_position); })) return false;

    // Проверяем луч до старого места предмета. Пропускаем только мебель
    // под самим предметом и кресло при подходе к ПК. Диван между жильцом и
    // торшером по-прежнему мешает заметить пропажу.
    const bool using_desk = _at_computer && CheckCollisionPointRec(original_position, computer_desk);
    if (!using_desk && std::abs(turn_to(_position, original_position, _heading + _head_turn)) > central_half_angle) return false;
    const Vector2 offset = Vector2Subtract(original_position, _position);
    const float distance = Vector2Length(offset);
    const Vector2 ray = Vector2Normalize(offset);
    for (const auto& block : blocks) {
        if (!(block._layers & engine::sight) || engine::overlaps(original_position, 0, block)) continue;
        if (using_desk && engine::overlaps(center(computer_chair), 0, block)) continue;
        if (_at_computer && engine::overlaps(_position, 0, block)) continue;
        if (engine::trace(_position, ray, distance, block) < distance) return false;
    }
    _noticed_missing.push_back(original_position);
    _theft_to_report = original_position;
    suspect(original_position, sweep_at);
    return true;
}

void WalkingResident::approach_bed(float seconds, std::span<const engine::Block> blocks, WalkingResident& wife) {
    // Встаём справа от изголовья, оставляя жене место для выхода.
    // Координаты пропажи храним отдельно от короткоживущих звуков:
    // даже после прервавшей маршрут погони муж помнит, зачем шёл в спальню.
    constexpr Vector2 headboard{pillow.x + 19, bedroom_bed.y - 17};
    if (_attention != Attention::approaching_bed && _attention != Attention::warning) {
        _attention = Attention::approaching_bed;
        _path.clear();
        _stalled = 0;
        _wait = 0;
    }
    if (_at_computer) {
        update_seat(seconds, false);
        return;
    }
    if (_attention == Attention::approaching_bed) {
        if (_path.empty()) set_path(headboard);
        const Vector2 previous = _position;
        const bool arrived = follow_path(145, seconds, blocks);
        if (!arrived && !stalled(previous, seconds)) return;
        _path.clear();
        // Пустой маршрут сам по себе не означает прибытие. Если точка
        // недоступна, продолжаем обыск в одиночку без пробуждения на расстоянии.
        if (Vector2DistanceSqr(_position, headboard) > 8 * 8) {
            suspect(*_theft_to_report, sweep_at);
            _theft_to_report.reset();
            investigate();
            return;
        }
        _stride = 0;
        _attention = Attention::warning;
        _wait = warning_duration;
    }
    _heading += turn_to(_position, pillow, _heading) * std::min(1.F, seconds * 12);
    _wait = std::max(0.F, _wait - seconds);
    if (_wait > 0) return;

    // Жена начинает со спальни. Муж возвращается туда, где заметил
    // пропажу, поэтому они не идут друг за другом по одному маршруту.
    wife.wake();
    suspect(*_theft_to_report, sweep_at);
    _theft_to_report.reset();
    investigate();
}

void WalkingResident::wake() {
    if (_attention == Attention::sleeping || _attention == Attention::lying_down) {
        _attention = Attention::waking;
        _heading = -PI * .5F;
    } else if (_attention == Attention::returning) {
        join_search();
    }
}

void WalkingResident::join_search() {
    _full_sweep = true;
    _suspicion = 100;
    _pending_site.reset();
    _search.begin(sites, sleeping_room, bedside, {}, true);
    next_site();
}

void WalkingResident::suspect(Vector2 position, float weight) {
    if (_attention == Attention::chasing) return;
    _suspicion = std::min(100.F, _suspicion + weight);
    // Пока жилец поворачивается или заканчивает проверку, запоминаем
    // наиболее убедительную свежую улику. Дальнейшее движение игрока
    // само по себе эту запись не обновляет.
    if (!_clue || weight >= _clue->_weight) _clue = Clue{position, weight, weight >= sweep_at ? 12.F : 4.F};
}

void WalkingResident::turn_to_glimpse(float seconds) {
    // На периферии запоминаем только то место, где мелькнул силуэт.
    // Не подменяем текущий маршрут и не следим за игроком в темноте.
    const float turn = turn_to(_position, _glimpse, _heading + _head_turn);
    const float step = 420 * DEG2RAD * seconds;
    const float angle = std::clamp(turn, -step, step);
    if (_at_computer) {
        // Сначала поворачиваем голову, при большом угле доворачиваем корпус.
        const float total = _head_turn + angle;
        _head_turn = std::clamp(total, -85 * DEG2RAD, 85 * DEG2RAD);
        _heading += total - _head_turn;
    } else {
        _heading += angle;
    }
    _turn_remaining -= seconds;
    if (_turn_remaining <= 0) _attention = _before_turn;
}

void WalkingResident::check_sighting(Vector2 point, float seconds) {
    // Пока силуэт не опознан, идём обычным шагом к последней видимой
    // точке. Не строим путь заново на каждом пикселе движения.
    if (_confirmation == 0) {
        _attention = Attention::investigating;
        _clue.reset();
        _stalled = 0;
        _suspicion = std::max(_suspicion, investigate_at);
        set_path(point);
    } else if (Vector2DistanceSqr(point, _path_goal) > 12 * 12) {
        set_path(point);
    }
    _look_at = point;
    _confirmation += seconds;
    if (_confirmation < confirmation_time) return;

    _confirmation = 0;
    _attention = Attention::chasing;
    _clue.reset();
    _path.clear();
    _replan = 0;
    _wait = 0;
    _escape_direction = {};
    _suspicion = 100;
}

bool WalkingResident::observe(float seconds, std::optional<PlayerTarget> player, std::span<const engine::Block> blocks) {
    // Только восприятие читает живые координаты цели. После потери контакта
    // движение, выбор комнаты и повороты опираются на сохранённые наблюдения.
    const bool tracking = _attention == Attention::chasing;
    const bool rolling = player && player->_rolling;
    const float turn = player ? turn_to(_position, player->_position, _heading + _head_turn) : 0;
    const bool in_sector = std::abs(turn) <= central_half_angle + peripheral_angle;
    const Vector2 eyes{_position.x, _position.y - 9 * std::clamp(_seat_progress * 2, 0.F, 1.F)};
    // Вблизи можно заметить движение и за спиной, но только на свету.
    // Исключение для темноты действует лишь пока продолжается погоня.
    constexpr float close_range = 3 * arm_length;
    const bool close = player && Vector2DistanceSqr(_position, player->_position) <= close_range * close_range;
    bool visible = player && !rolling && (tracking || (player->_lit && (in_sector || close)));
    const engine::Block* window = nullptr;
    if (visible) {
        const Vector2 offset = Vector2Subtract(player->_position, eyes);
        const float distance = Vector2Length(offset);
        const Vector2 ray = Vector2Normalize(offset);
        float nearest = distance;
        // За стеклом различим силуэт. Проверяем весь отрезок до игрока,
        // иначе окно перед шкафом позволило бы видеть сквозь сам шкаф.
        for (const auto& block : blocks) {
            if (!(block._layers & engine::sight)) continue;
            // При повороте головы луч может пересечь собственную спинку кресла.
            if (_at_computer && engine::overlaps(center(computer_chair), 0, block)) continue;
            const float hit = engine::trace(eyes, ray, distance, block);
            if (hit >= distance - .1F) continue;
            if (!(block._layers & engine::glass)) {
                visible = false;
                break;
            }
            if (hit < nearest) {
                nearest = hit;
                window = &block;
            }
        }
    }

    const bool direct = visible && (tracking || std::abs(turn) <= central_half_angle);
    if ((!direct || window) && _confirmation > 0) {
        _confirmation = 0;
        if (!Vector2Equals(_look_at, _path_goal)) set_path(_look_at);
    }
    if (visible && window && !tracking && _window_memory > 0 && _window && Vector2Equals(*_window, center(window->_area))) {
        // Пока идём к уже замеченному окну, тот же силуэт на периферии
        // не должен снова и снова останавливать нас на пути к двери.
        _window_memory = 2.F;
        return false;
    }
    if (direct && window) {
        inspect_window(window->_area, player->_position);
    } else if (direct) {
        if (!tracking) {
            check_sighting(player->_position, seconds);
            if (_attention != Attention::chasing) return false;
        } else {
            const Vector2 delta = Vector2Subtract(player->_position, _last_seen);
            if (Vector2LengthSqr(delta) > .001F) _escape_direction = Vector2Normalize(delta);
        }
        _last_seen = player->_position;
        if (!_at_computer && Vector2DistanceSqr(_position, _last_seen) <= capture_radius * capture_radius) return true;
    } else if (tracking && !rolling) {
        // Перекат временно скрывает движение, но погоню прерывает только
        // потеря прямой видимости после его завершения.
        _attention = Attention::searching;
        _stalled = 0;
        _full_sweep = true;
        _pending_site.reset();
        _search.begin(sites, area_at(_last_seen), _last_seen, _escape_direction, true);
    } else if (visible && _attention != Attention::turning) {
        // Даже во время осмотра или обхода реагируем на периферию.
        // Если силуэт исчезнет до прямого контакта, продолжим прежнее дело.
        _before_turn = _attention;
        _attention = Attention::turning;
        _glimpse = player->_position;
        _turn_remaining = .55F;
        _stride = 0;
    }
    return false;
}

void WalkingResident::inspect_window(Rectangle frame, Vector2 sighting) {
    const Vector2 pane = center(frame);
    _window_memory = 2.F;
    _window = pane;
    if (_clue && _clue->_weight < sweep_at) _clue.reset();
    if (_attention == Attention::chasing) {
        _full_sweep = true;
        _pending_site.reset();
        _search.begin(sites, area_at(_position), pane, {}, true);
    } else if (!_full_sweep) {
        _pending_site.reset();
        _search = {};
    }
    _attention = Attention::investigating;
    _suspicion = std::max(_suspicion, investigate_at);
    _look_at = sighting;
    _stalled = 0;
    // Запоминаем, где мелькнул силуэт. Цель пути находится во дворе
    // за окном. Стекло остаётся твёрдым, поэтому A* ведёт через дверь.
    // Если жилец уже вышел, остаёмся на наружной стороне окна.
    const Vector2 outside = area_at(_position) == yard ? _position : sighting;
    const bool horizontal = frame.width > frame.height;
    const Vector2 outward = horizontal
        ? Vector2{0, std::copysign(frame.height * .5F + 32, outside.y - pane.y)}
        : Vector2{std::copysign(frame.width * .5F + 32, outside.x - pane.x), 0};
    set_path(Vector2Add(pane, outward), 24);
}

bool WalkingResident::update(float seconds, std::span<const engine::Block> blocks,
                             std::optional<PlayerTarget> player, bool computer_powered, WalkingResident* wife) {
    if (_attention == Attention::sleeping) return false;
    if (_attention == Attention::waking || _attention == Attention::lying_down) {
        // Кровать непроходима для A*. Путь до свободного
        // прохода у изголовья и обратное движение выполняет анимация.
        const float direction = _attention == Attention::waking ? 1.F : -1.F;
        _bed_progress = std::clamp(_bed_progress + direction * seconds / .75F, 0.F, 1.F);
        _position = Vector2Lerp(pillow, bedside, _bed_progress * _bed_progress * (3 - 2 * _bed_progress));
        if (_bed_progress == 1) join_search();
        else if (_bed_progress == 0) reset();
        return false;
    }
    _window_memory = std::max(0.F, _window_memory - seconds);
    if (_clue) {
        _clue->_remaining -= seconds;
        if (_clue->_remaining <= 0) _clue.reset();
    }
    if (_attention == Attention::turning) turn_to_glimpse(seconds);
    else if (_attention == Attention::scanning) scan(seconds);
    if (_at_computer && _seat_progress == 1 && _attention == Attention::routine && computer_powered) {
        update_glance(seconds);
    }
    if (observe(seconds, player, blocks)) return true;
    if (_attention == Attention::turning) return false;
    if (_confirmation > 0) {
        // Пока смотрим, не отвлекаемся на звуки и не начинаем осмотр,
        // даже если уже дошли до цели раньше окончания проверки.
        if (_at_computer) {
            // При вставании передаём поворот головы корпусу, иначе
            // взгляд вернётся к монитору и контакт тут же потеряется.
            const float previous = _head_turn;
            update_seat(seconds, computer_powered);
            _heading += previous - _head_turn;
        } else if (Vector2DistanceSqr(_position, _look_at) <= capture_radius * capture_radius ||
                   follow_path(90, seconds, blocks)) {
            _stride = 0;
        }
        _heading += turn_to(_position, _look_at, _heading + _head_turn) * std::min(1.F, seconds * 12);
        _pouring = false;
        return false;
    }

    // Прямой контакт и рывок к последней видимой позиции важнее похода
    // в спальню. Пока цель видна, не разворачиваемся к ней спиной.
    if (_theft_to_report && _attention != Attention::chasing && _attention != Attention::searching &&
        _attention != Attention::scanning) {
        if (wife && (wife->_attention == Attention::sleeping || wife->_attention == Attention::lying_down)) {
            approach_bed(seconds, blocks, *wife);
            return false;
        }
        if (wife && wife->_attention == Attention::returning) wife->wake();
        _theft_to_report.reset();
    }

    const bool patrolling = _attention == Attention::routine || _attention == Attention::alert ||
                            _attention == Attention::returning;
    const bool inspecting = _attention == Attention::investigating || _attention == Attention::sweeping;
    // На обходе новый громкий звук важнее выбранной точки. Мелкие шорохи
    // проверяем в конце очередной остановки, чтобы шаги не сбивали маршрут
    // каждый раз, когда жилец уже подходит к источнику.
    if (inspecting && _clue && _clue->_weight >= investigate_at && Vector2Distance(_clue->_position, _path_goal) > 48) {
        investigate();
    } else if (patrolling && _clue && _suspicion >= 20) {
        const float toward = turn_to(_position, _clue->_position, _heading);
        start_scan(toward < 0 ? -1.F : 1.F, AfterScan::follow_clue, toward);
    }

    // Подозрение должно спадать и во время работы за компьютером.
    if (_attention == Attention::routine || _attention == Attention::alert) {
        _suspicion = std::max(0.F, _suspicion - seconds * 4);
    }
    if (_at_computer && _attention == Attention::scanning && _after_scan == AfterScan::listen_at_desk) {
        // Пока только прислушиваемся, остаёмся в кресле. Проверка зрения
        // выше по-прежнему может прервать поворот и начать погоню.
        return false;
    }
    if (_at_computer) {
        update_seat(seconds, computer_powered);
    } else if (_attention == Attention::chasing) {
        pursue(seconds, blocks);
    } else if (_attention == Attention::searching) {
        update_search(seconds, blocks);
    } else if (_attention == Attention::investigating || _attention == Attention::sweeping) {
        update_investigation(seconds, blocks);
    } else if (_attention == Attention::returning) {
        if (follow_path(100, seconds, blocks)) {
            _attention = Attention::lying_down;
            _stride = 0;
        }
    } else if (_attention == Attention::routine || _attention == Attention::alert) {
        if (_attention == Attention::alert) {
            _glance_in -= seconds;
            if (_suspicion <= 0) _attention = Attention::routine;
            else if (_glance_in <= 0) {
                const float side = GetRandomValue(0, 1) == 0 ? -1.F : 1.F;
                start_scan(side, AfterScan::resume, side * PI * .55F);
                return false;
            }
        }
        update_routine(seconds, blocks, computer_powered);
    }
    if (_attention != Attention::routine) _pouring = false;
    return false;
}

bool WalkingResident::stalled(Vector2 previous, float seconds) {
    // Ограничиваем время без движения, а не длину погони. Длинный путь
    // через комнаты допустим, застревание у недоступной точки — нет.
    _stalled = Vector2DistanceSqr(previous, _position) < .0001F ? _stalled + seconds : 0.F;
    return _stalled >= 1.F;
}

void WalkingResident::update_search(float seconds, std::span<const engine::Block> blocks) {
    const Vector2 previous = _position;
    pursue(seconds, blocks);
    if (Vector2DistanceSqr(_last_seen, _position) < 16 || stalled(previous, seconds)) {
        _path.clear();
        const Vector2 ahead = Vector2Add(_last_seen, Vector2Scale(_escape_direction, 60));
        start_scan(1, AfterScan::next_site, turn_to(_position, ahead, _heading));
    }
}

void WalkingResident::investigate() {
    const Vector2 clue = _clue->_position;
    _clue.reset();
    // Сильная улика расширяет локальную проверку до обхода дома. Если
    // обход уже начат, после отвлечения продолжим с непроверенного места.
    if (!_full_sweep) {
        _pending_site.reset();
        _full_sweep = _suspicion >= sweep_at;
        // Если шум пришёл из глубины тупика, сразу выбираем точку
        // обзора. Иначе жилец сначала дошёл бы до самой стены по звуку,
        // а потом отступил бы назад, чтобы осмотреть тот же проход.
        const auto room = area_at(clue);
        const bool in_corner = std::ranges::any_of(sites, [&](const auto& site) {
            return !site._other_view && site._room == room && Vector2DistanceSqr(site._focus, clue) <= 32 * 32;
        });
        if (in_corner || _suspicion >= inspect_cover_at) _search.begin(sites, room, clue, {}, _full_sweep);
        else _search = {};
        if (in_corner) {
            next_site();
            return;
        }
    }
    _attention = Attention::investigating;
    _look_at = clue;
    _stalled = 0;
    // Украденный предмет мог лежать внутри контура стола. Цель маршрута
    // тогда смещается на ближайшую доступную клетку рядом со столом.
    set_path(clue, 56);
}

void WalkingResident::next_site() {
    // План конечен. Недоступные точки выбывают из очереди, даже если
    // геометрия конкретного уровня не позволяет подойти к ним.
    // Если громкий звук отвлёк жильца по пути к укрытию, возвращаемся
    // к прерванной точке. Считаем её проверенной только после остановки.
    if (!_pending_site) _pending_site = _search.next(_position);
    while (_pending_site) {
        const auto& point = *_pending_site;
        set_path(point._position);
        if (_path.empty()) {
            _pending_site = _search.next(_position);
            continue;
        }
        _attention = point._local ? Attention::investigating : Attention::sweeping;
        _look_at = point._look_at;
        _stalled = 0;
        return;
    }
    _attention = Attention::alert;
    _suspicion = _full_sweep ? 40.F : 24.F;
    _full_sweep = false;
    _glance_in = 3;
    _wait = 0;
    _path.clear();
    if (_role == Role::wife) {
        _attention = Attention::returning;
        set_path(bedside);
    }
}

void WalkingResident::update_investigation(float seconds, std::span<const engine::Block> blocks) {
    const Vector2 previous = _position;
    if (follow_path(_full_sweep ? 132.F : 90.F, seconds, blocks) || stalled(previous, seconds)) {
        _path.clear();
        auto after = AfterScan::next_site;
        if (_pending_site && Vector2Equals(_path_goal, _pending_site->_position)) {
            if (_pending_site->_dead_end) after = AfterScan::peek;
            _pending_site.reset();
        }
        start_scan(1, after, turn_to(_position, _look_at, _heading));
    }
}

void WalkingResident::start_scan(float side, AfterScan after, float turn) {
    _attention = Attention::scanning;
    _after_scan = after;
    _scan_heading = after == AfterScan::listen_at_desk ? _head_turn : _heading;
    _scan_turn = turn;
    _scan_side = side;
    _scan_remaining = scan_duration;
    _stride = 0;
}

void WalkingResident::scan(float seconds) {
    _scan_remaining = std::max(0.F, _scan_remaining - seconds);
    const float progress = 1 - _scan_remaining / scan_duration;
    // Сначала повернуться к источнику, затем осмотреть обе стороны.
    // Обзор вычисляется по этому же углу в каждом кадре анимации.
    const float t = std::min(1.F, progress * 4);
    const float sweep = std::max(0.F, (progress - .25F) / .75F);
    // В узком проходе достаточно оглядеть обе кромки, сохраняя дальний
    // конец в основном секторе зрения. В открытой комнате разворот шире.
    const float arc = (_after_scan == AfterScan::next_site ? 80 : 30) * DEG2RAD;
    const float blend = t * t * (3 - 2 * t);
    if (_after_scan == AfterScan::listen_at_desk) {
        // Переводим взгляд на источник и ненадолго задерживаем его там.
        const float back = std::clamp((progress - .7F) / .3F, 0.F, 1.F);
        _head_turn = Lerp(_scan_heading, _scan_turn, blend) * (1 - back * back * (3 - 2 * back));
    } else {
        _heading = _scan_heading + _scan_turn * blend + _scan_side * arc * std::sin(sweep * 2 * PI);
    }
    if (_scan_remaining > 0) return;
    if (_clue && _suspicion >= investigate_at) {
        investigate();
    } else if (_after_scan == AfterScan::listen_at_desk) {
        _clue.reset();
        _attention = Attention::routine;
    } else if (_after_scan == AfterScan::next_site || _after_scan == AfterScan::peek) {
        next_site();
    } else if (_role == Role::wife) {
        _clue.reset();
        next_site();
    } else {
        _clue.reset();
        _attention = _suspicion > 0 ? Attention::alert : Attention::routine;
        _glance_in = GetRandomValue(25, 45) * .1F;
    }
}

}  // namespace thiefs_road::scene
