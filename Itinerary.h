#pragma once
// ============================================================================
//  Itinerary.h  -  timing of every flight (and transit) of a route
//  Used by the screens to show: departure / arrival times and the transit
//  (layover) airport and duration between two flights.
// ============================================================================
#include <string>
#include <vector>
#include "FlightNetwork.h"
#include "Models.h"

struct LegTime {
    int flightIdx;     // index of the flight
    int depAbs;        // departure, minutes after midnight of the travel date (can pass 1440)
    int arrAbs;        // arrival, same scale
    int transitAfter;  // transit (layover) time after this flight, 0 for the last flight
};

inline std::vector<LegTime> legTimes(const FlightNetwork& net, const RouteOption& r) {
    std::vector<LegTime> out;
    if (r.flights.empty()) return out;
    int cursor = net.flight(r.flights[0]).depMinutes;
    for (std::size_t i = 0; i < r.flights.size(); ++i) {
        const Flight& f = net.flight(r.flights[i]);
        LegTime t;
        t.flightIdx = r.flights[i];
        t.depAbs = cursor;
        t.arrAbs = cursor + f.durationMin;
        t.transitAfter = (i + 1 < r.flights.size()) ? LAYOVER_MIN : 0;
        out.push_back(t);
        cursor = t.arrAbs + t.transitAfter;
    }
    return out;
}

inline std::string clockWithDay(int absMinutes) {          // "08:15" or "08:15 (+1)"
    std::string s = formatClock(absMinutes);
    if (absMinutes >= 1440) s += " (+" + std::to_string(absMinutes / 1440) + ")";
    return s;
}

// Date on which the passenger lands at the final airport.
inline Date arrivalDate(const FlightNetwork& net, const RouteOption& r, const Date& travelDate) {
    std::vector<LegTime> legs = legTimes(net, r);
    return legs.empty() ? travelDate : travelDate.addDays(legs.back().arrAbs / 1440);
}
