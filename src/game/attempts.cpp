#include "game/attempts.hpp"

#include <format>

#include "game/pilot.hpp"

namespace shooter {

namespace {

std::string_view result_name(const Attempt& attempt) {
    if (attempt.won) {
        return "won";
    }
    switch (attempt.loss) {
        case MissionState::Loss::None: return "left";
        case MissionState::Loss::ShipLost: return "ship_lost";
        case MissionState::Loss::StationLost: return "station_lost";
        case MissionState::Loss::OutOfParcels: return "out_of_parcels";
        case MissionState::Loss::OutOfTime: return "out_of_time";
        case MissionState::Loss::OrderLost: return "order_lost";
        case MissionState::Loss::RecordersLost: return "recorders_lost";
        case MissionState::Loss::WrenIn: return "wren_in";
        case MissionState::Loss::AlarmRaised: return "alarm_raised";
        case MissionState::Loss::QuarryLost: return "quarry_lost";
        case MissionState::Loss::ConvoyLost: return "convoy_lost";
        case MissionState::Loss::HaleTurnedBack: return "hale_turned_back";
        case MissionState::Loss::HaleLost: return "hale_lost";
        case MissionState::Loss::BearAdrift: return "bear_adrift";
        case MissionState::Loss::BearDown: return "bear_down";
    }
    return "";
}

}  // namespace

std::string format_attempt(const Attempt& attempt, std::string_view ended) {
    // No column needs quotes: names have only the characters of kNameChars, and ids have no commas.
    return std::format("{},{},{},{},{},{},{},{},{}\n", ended, attempt.pilot, class_name(attempt.hull), attempt.level,
                       attempt.mission, result_name(attempt), attempt.seconds, attempt.wave, attempt.act);
}

}  // namespace shooter
