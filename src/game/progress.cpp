#include "game/progress.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <iterator>
#include <limits>
#include <utility>

#include "game/mission.hpp"

namespace shooter {

namespace {

/// Whether it is one of those a boss asks for some of, whichever they are.
bool counts_towards_boss(const MissionSpec& spec, int region) {
    return spec.region == region && spec.kind != MissionKind::Boss && spec.role != MissionRole::Story;
}

/// How many of those still have to be beaten before `boss` opens.
int boss_shortfall(const MissionSpec& boss, const MissionLog& log) {
    const auto beaten = std::ranges::count_if(missions(), [&](const MissionSpec& m) {
        return counts_towards_boss(m, boss.region) && mission_beaten(m, log);
    });
    return std::max(boss_needs(boss.region) - static_cast<int>(beaten), 0);
}

/// The first mission `spec` comes after that isn't beaten.
const MissionSpec* missing_step(const MissionSpec& spec, const MissionLog& log) {
    for (const std::string_view id : spec.after) {
        const MissionSpec* before = find_mission(id);
        if (before != nullptr && !mission_beaten(*before, log)) {
            return before;
        }
    }
    if (spec.kind == MissionKind::Boss) {
        for (const MissionSpec& m : missions()) {
            if (m.region == spec.region && m.role == MissionRole::Story && m.kind != MissionKind::Boss &&
                !mission_beaten(m, log)) {
                return &m;
            }
        }
    }
    return nullptr;
}

// The six missions of the story before this one, and what became of each.
constexpr std::array<std::pair<std::string_view, std::string_view>, 6> kRenamed{{
    {"reading_of_the_will", "tryouts"},
    {"opening_hours", "home_field"},
    {"the_tab", "special_delivery"},
    {"two_drink_minimum", "fill_her_up"},
    {"last_orders", "late_for_dinner"},
    {"first_reminder", "victory_lap"},
}};

// The pilot's place on the Board by how many of the first region's missions they have beaten,
// its boss aside. A region has 14 of those once it is complete.
constexpr std::array<int, 15> kRanks{kFirstRank, 655, 471, 338, 243, 174, 125, 90, 64, 46, 33, 24, 17, 12, kTopRank + 1};

}  // namespace

bool valid_mission_id(std::string_view id) {
    constexpr std::string_view kChars = "abcdefghijklmnopqrstuvwxyz0123456789_";
    return !id.empty() && id.size() <= 40 && id.find_first_not_of(kChars) == std::string_view::npos;
}

std::string_view current_mission_id(std::string_view id) {
    const auto it = std::ranges::find(kRenamed, id, &std::pair<std::string_view, std::string_view>::first);
    return it == kRenamed.end() ? id : it->second;
}

const MissionRecord* find_record(const MissionLog& log, std::string_view id) {
    const auto it = std::ranges::find(log, id, &MissionRecord::id);
    return it == log.end() ? nullptr : &*it;
}

bool mission_beaten(const MissionSpec& spec, const MissionLog& log) { return find_record(log, spec.id) != nullptr; }

int boss_needs(int region) {
    const auto others =
        std::ranges::count_if(missions(), [&](const MissionSpec& m) {
            return counts_towards_boss(m, region) && m.role != MissionRole::Hidden;  // nobody is asked for what they can't see
        });
    return (static_cast<int>(others) * 3 + 8) / 9;  // rounded up
}

bool mission_open(const MissionSpec& spec, const MissionLog& log) {
    if (mission_beaten(spec, log)) {
        return true;
    }
    return missing_step(spec, log) == nullptr && (spec.kind != MissionKind::Boss || boss_shortfall(spec, log) == 0);
}

std::string mission_lock_text(const MissionSpec& spec, const MissionLog& log) {
    if (mission_open(spec, log)) {
        return {};
    }
    if (const MissionSpec* before = missing_step(spec, log)) {
        return std::format("BEAT {} FIRST", before->name);
    }
    const int left = boss_shortfall(spec, log);
    return std::format("BEAT {} MORE {} HERE FIRST", left, left == 1 ? "MISSION" : "MISSIONS");
}

void trim_log(MissionLog& log) {
    while (log.size() > kMaxRecords) {
        const auto last_unknown =
            std::find_if(log.rbegin(), log.rend(), [](const MissionRecord& r) { return find_mission(r.id) == nullptr; });
        log.erase(last_unknown == log.rend() ? std::prev(log.end()) : std::prev(last_unknown.base()));
    }
}

WinResult record_win(MissionLog& log, const MissionSpec& spec, const WinFlown& win) {
    WinResult result;
    std::vector<const MissionSpec*> shut;
    for (const MissionSpec& m : missions()) {
        if (!mission_open(m, log)) {
            shut.push_back(&m);
        }
    }
    const std::uint64_t score = win.from_start ? std::min(win.score, kMaxBestScore) : 0;
    const int seconds = win.from_start ? std::clamp(win.seconds, 1, kMaxBestSeconds) : 0;
    const auto it = std::ranges::find(log, spec.id, &MissionRecord::id);
    if (it == log.end()) {
        result.first = true;
        result.first_bonus = win.bonus;
        log.push_back({std::string(spec.id), 1, score, seconds, win.bonus});
        trim_log(log);
    } else {
        it->wins = std::min(it->wins + 1, kMaxWins);
        result.first_bonus = win.bonus && !it->bonus;
        it->bonus = it->bonus || win.bonus;
        if (win.from_start) {
            result.best_score = score > it->best_score;
            result.best_time = it->best_seconds == 0 || seconds < it->best_seconds;
            it->best_score = std::max(it->best_score, score);
            it->best_seconds = result.best_time ? seconds : it->best_seconds;
        }
    }
    for (const MissionSpec* m : shut) {
        if (m->id != spec.id && mission_open(*m, log)) {
            result.opened.push_back(m);
        }
    }
    return result;
}

int board_rank(const MissionLog& log) {
    std::size_t beaten = 0;
    for (const MissionSpec& m : missions()) {
        if (m.region != 1 || !mission_beaten(m, log)) {
            continue;
        }
        if (m.kind == MissionKind::Boss) {
            return kTopRank;
        }
        ++beaten;
    }
    return kRanks[std::min(beaten, kRanks.size() - 1)];
}

std::string ordinal(int n) {
    const bool teen = n / 10 % 10 == 1;
    const int last = n % 10;
    return std::format("{}{}", n, teen || last > 3 || last == 0 ? "TH" : (last == 1 ? "ST" : (last == 2 ? "ND" : "RD")));
}

int next_mission(const MissionLog& log) {
    const auto it = std::ranges::find_if(
        missions(), [&](const MissionSpec& m) { return !mission_beaten(m, log) && mission_open(m, log); });
    return it == missions().end() ? 0 : static_cast<int>(it - missions().begin());
}

bool mission_shown(const MissionSpec& spec, const MissionLog& log) {
    return spec.role != MissionRole::Hidden || mission_open(spec, log);
}

int mission_neighbour(int from, int dx, int dy, const MissionLog& log) {
    const auto list = missions();
    if (from < 0 || from >= static_cast<int>(list.size()) || (dx == 0 && dy == 0)) {
        return from;
    }
    const MissionSpec& here = list[static_cast<std::size_t>(from)];
    int best = from;
    float best_cost = std::numeric_limits<float>::max();
    for (std::size_t i = 0; i < list.size(); ++i) {
        if (list[i].region != here.region || !mission_shown(list[i], log)) {
            continue;
        }
        const Vec2 to = list[i].chart - here.chart;
        // How far it lies the way pressed, and how far off to the side: being off costs double.
        const float ahead = dy != 0 ? to.y * static_cast<float>(dy) : to.x * static_cast<float>(dx);
        const float aside = std::abs(dy != 0 ? to.x : to.y);
        if (ahead <= 0.0f) {
            continue;
        }
        const float cost = ahead + aside * 2.0f;
        if (cost < best_cost) {
            best_cost = cost;
            best = static_cast<int>(i);
        }
    }
    return best;
}

}  // namespace shooter
