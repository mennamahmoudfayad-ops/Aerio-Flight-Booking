#pragma once
// ============================================================================
//  Models.h  -  plain data types + small helpers (no Qt dependency)
// ============================================================================
#include <cstdio>
#include <string>
#include <vector>

// ----------------------------- constants -----------------------------------
const int    SEAT_ROWS        = 8;                    // rows 1..8
const int    SEAT_COLS        = 6;                    // A B C | D E F
const int    SEATS_PER_FLIGHT = SEAT_ROWS * SEAT_COLS;
const int    LAYOVER_MIN      = 120;                  // connection time between flights
const int    MIN_DAYS_AHEAD   = 1;                    // earliest bookable day = today + 1
const int    MAX_DAYS_AHEAD   = 365;                  // latest bookable day   = today + 365
const int    MAX_PASSENGERS   = 9;
const double CHILD_FARE_FACTOR = 0.75;                // child pays 75% of the adult fare

// ------------------------------- Date --------------------------------------
// Civil-date <-> day-number conversion (Howard Hinnant's algorithm).
inline long long daysFromCivil(int y, int m, int d) {
    y -= m <= 2;
    const long long era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = static_cast<unsigned>(y - era * 400);
    const unsigned mp  = static_cast<unsigned>(m > 2 ? m - 3 : m + 9);
    const unsigned doy = (153 * mp + 2) / 5 + static_cast<unsigned>(d) - 1;
    const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + static_cast<long long>(doe) - 719468;
}

inline void civilFromDays(long long z, int& y, int& m, int& d) {
    z += 719468;
    const long long era = (z >= 0 ? z : z - 146096) / 146097;
    const unsigned doe = static_cast<unsigned>(z - era * 146097);
    const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    y = static_cast<int>(yoe) + static_cast<int>(era) * 400;
    const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const unsigned mp  = (5 * doy + 2) / 153;
    d = static_cast<int>(doy - (153 * mp + 2) / 5 + 1);
    m = static_cast<int>(mp < 10 ? mp + 3 : mp - 9);
    y += (m <= 2);
}

struct Date {
    int y, m, d;
    Date() : y(2000), m(1), d(1) {}
    Date(int yy, int mm, int dd) : y(yy), m(mm), d(dd) {}

    long long toDays() const { return daysFromCivil(y, m, d); }
    static Date fromDays(long long n) { Date r; civilFromDays(n, r.y, r.m, r.d); return r; }
    Date addDays(int n) const { return fromDays(toDays() + n); }

    std::string toString() const {                    // 2026-12-08
        char buf[16];
        std::snprintf(buf, sizeof(buf), "%04d-%02d-%02d", y, m, d);
        return buf;
    }
    bool operator==(const Date& o) const { return toDays() == o.toDays(); }
    bool operator<(const Date& o) const  { return toDays() < o.toDays(); }
    bool operator<=(const Date& o) const { return toDays() <= o.toDays(); }
};

// ------------------------------ helpers ------------------------------------
inline std::string formatDuration(int minutes) {      // 14h 30m
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%dh %02dm", minutes / 60, minutes % 60);
    return buf;
}

inline std::string formatClock(int minuteOfDay) {     // 08:15
    minuteOfDay %= 1440;
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%02d:%02d", minuteOfDay / 60, minuteOfDay % 60);
    return buf;
}

inline std::string seatLabel(int seatIndex) {         // 0 -> 1A, 5 -> 2B ...
    std::string s = std::to_string(seatIndex / SEAT_COLS + 1);
    s += static_cast<char>('A' + seatIndex % SEAT_COLS);
    return s;
}

// ------------------------------ entities -----------------------------------
struct Airport {
    std::string code;      // IATA code, e.g. CAI
    std::string city;      // Cairo
    std::string country;   // Egypt
    std::string name;      // Cairo International
    double lat, lon;
    bool hub;
};

struct Flight {            // one directed edge of the graph
    std::string id;        // AR101
    int from, to;          // airport indices
    int depMinutes;        // departure time of day (minutes after midnight)
    int durationMin;       // flight time
    double price;          // adult fare in USD
};

enum class Priority   { Cheapest, Fastest, FewestStops };
enum class WeightMode { Cost, Time, Balanced };

struct RouteOption {
    std::vector<int> flights;           // flight indices in travel order
    int    totalMinutes = 0;            // flying time + layovers
    double adultFare    = 0;            // sum of leg fares for one adult
    int    stops        = 0;            // flights.size() - 1
    bool   topPick      = false;
    std::vector<std::string> tags;      // "Cheapest", "Fastest", ...
};
