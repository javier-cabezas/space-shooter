#include "game/lane.hpp"

#include <algorithm>
#include <cmath>

namespace shooter {

bool LaneThing::touches(Vec2 at, float r) const {
    if (gone || kind == Kind::Gate) {
        return false;
    }
    if (kind == Kind::Wreck) {
        return (at - pos).length() < r + radius;
    }
    const float dx = std::max(std::abs(at.x - pos.x) - kCell * 0.5f, 0.0f);
    const float dy = std::max(std::abs(at.y - pos.y) - kWallHalf, 0.0f);
    return dx * dx + dy * dy < r * r;
}

float lane_seconds(LanePlan plan) {
    float total = 0.0f;
    for (const LaneLeg& leg : plan) {
        total += leg.section->seconds;
    }
    return total;
}

float Lane::throttle(float y) {
    const float up = std::clamp((kSlowY - y) / (kSlowY - kFastY), 0.0f, 1.0f);
    return kSlowest + (kFastest - kSlowest) * up;
}

void Lane::place(const LaneRow& from, bool mirrored) {
    const auto put = [&](int cell, char what) {
        if (what == '.') {
            return;
        }
        LaneThing t;
        t.anchor_x = (static_cast<float>(cell) + 0.5f) * LaneThing::kCell;
        t.pos = {t.anchor_x, kEntryY};
        t.slide = from.slide * (mirrored ? -1.0f : 1.0f);
        switch (what) {
            case 'G': t.kind = LaneThing::Kind::Gate; break;
            case '#': t.kind = LaneThing::Kind::Barrier; break;
            case '=':
                t.kind = LaneThing::Kind::Poster;
                t.hp = LaneThing::kPosterHp;
                break;
            default:
                t.kind = LaneThing::Kind::Wreck;
                t.radius = what == 'O' ? 44.0f : (what == 'o' ? 31.0f : 19.0f);
                t.hp = what == 's' ? LaneThing::kScrapHp : 0.0f;
                // Not two alike, and the same ones in every flight.
                t.angle = wrap(static_cast<float>(cell) * 77.0f + run * 53.0f, 360.0f);
                t.spin = (cell % 2 == 0 ? 1.0f : -1.0f) * (what == 's' ? 60.0f : 14.0f);
                break;
        }
        things.push_back(t);
    };
    const auto cell_at = [&](int i) { return from.cells[static_cast<std::size_t>(mirrored ? kLaneCells - 1 - i : i)]; };
    for (int i = 0; i < kLaneCells; ++i) {
        put(i, cell_at(i));
    }
    // A wall that slides goes on past both sides, so that no way round it opens.
    const auto more = static_cast<int>(std::ceil(std::abs(from.slide) / LaneThing::kCell));
    for (int i = 1; i <= more; ++i) {
        for (const auto& [edge, cell] : {std::pair{0, -i}, std::pair{kLaneCells - 1, kLaneCells - 1 + i}}) {
            if (cell_at(edge) == '#' || cell_at(edge) == '=') {
                put(cell, '#');
            }
        }
    }
}

void Lane::advance(LanePlan plan, float ship_y, bool held, float dt) {
    // It comes to rest at the doors, or wherever they were as the ship went through.
    const bool there = run >= lane_seconds(plan) || (held && leg >= plan.size());
    const float wanted = there ? 0.0f : throttle(ship_y);
    speed += std::clamp(wanted - speed, -kPickUp * dt, kPickUp * dt);
    drag = std::max(drag - dt, 0.0f);
    float gone_by = pace() * dt;
    if (!held) {
        gone_by = std::min(gone_by, std::max(lane_seconds(plan) - run, 0.0f));  // it stops at the end
        run += gone_by;
        time += dt;
        while (leg < plan.size()) {
            const LaneSection& section = *plan[leg].section;
            if (row < section.rows.size()) {
                if (run < leg_start + section.rows[row].at) {
                    break;
                }
                place(section.rows[row], plan[leg].mirrored);
                ++row;
            } else {
                leg_start += section.seconds;
                ++leg;
                row = 0;
            }
        }
    }
    travelled += gone_by * kFlow;
    for (LaneThing& t : things) {
        t.pos.y += gone_by * kFlow;
        t.swing += kSwingRate * dt;
        t.pos.x = t.anchor_x + std::sin(t.swing) * t.slide;
        t.angle = wrap(t.angle + t.spin * dt, 360.0f);
        t.flash = std::max(t.flash - dt, 0.0f);
    }
    for (Note& n : notes) {
        n.age += dt;
        n.pos.y -= 40.0f * dt;
    }
    std::erase_if(things, [](const LaneThing& t) { return t.gone || t.pos.y > kFieldHeight + 60.0f; });
    std::erase_if(notes, [](const Note& n) { return n.age >= Note::kSeconds; });
}

float Lane::door_gap(float clock) const {
    if (stuck >= kStickSeconds) {
        return 0.0f;
    }
    return kDoorStuck + (kDoorOpen - kDoorStuck) * std::clamp(std::min(clock / kDoorClock, 1.0f - seen / kDoorCloses), 0.0f, 1.0f);
}

LaneThing* Lane::hit(Vec2 at, float r) {
    const auto it = std::ranges::find_if(things, [&](const LaneThing& t) { return t.touches(at, r); });
    return it != things.end() ? &*it : nullptr;
}

}  // namespace shooter
