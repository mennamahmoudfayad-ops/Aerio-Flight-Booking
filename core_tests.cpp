// Console test cases for the project report (no Qt needed).
// Build:  g++ -std=c++17 core_tests.cpp FlightNetwork.cpp BookingSystem.cpp -o core_tests
#include <iostream>
#include "BookingSystem.h"

static int passed = 0, failed = 0;
#define CHECK(cond, msg) do { if (cond) { ++passed; std::cout << "[PASS] " << msg << "\n"; } \
                              else { ++failed; std::cout << "[FAIL] " << msg << "\n"; } } while (0)

int main() {
    FlightNetwork net;
    Date today(2026, 12, 8);
    BookingSystem sys(net, today);

    // 1) Every airport can reach every other airport (all cities work)
    int unreachable = 0, maxStops = 0;
    for (int a = 0; a < net.airportCount(); ++a)
        for (int b = 0; b < net.airportCount(); ++b) {
            if (a == b) continue;
            auto r = net.findRoutes(a, b, Priority::Cheapest);
            if (r.empty()) { ++unreachable; continue; }
            for (auto& o : r) if (o.stops > maxStops) maxStops = o.stops;
        }
    std::cout << "Airports: " << net.airportCount() << "  Flights: " << net.flightCount() << "\n";
    CHECK(unreachable == 0, "every airport pair has at least one route");
    CHECK(maxStops <= 2, "no route has more than 2 stops (max = " + std::to_string(maxStops) + ")");

    // 2) Route search CAI -> ICN
    int cai = net.airportIndex("CAI"), icn = net.airportIndex("ICN");
    auto routes = net.findRoutes(cai, icn, Priority::Cheapest);
    CHECK(!routes.empty() && routes[0].topPick, "CAI->ICN returns routes, first one is Top Pick");
    for (auto& r : routes) {
        std::string s;
        for (auto& c : net.routeCodes(r)) s += c + " ";
        std::cout << "   " << s << " | stops " << r.stops << " | " << formatDuration(r.totalMinutes)
                  << " | $" << r.adultFare << "\n";
    }
    auto byFast = net.findRoutes(cai, icn, Priority::Fastest);
    CHECK(byFast[0].totalMinutes <= byFast.back().totalMinutes, "Fastest priority puts the fastest route first");
    CHECK(net.dijkstra(cai, cai, WeightMode::Cost).flights.empty(), "same origin/destination -> no route");
    CHECK(net.airportIndex("XXX") == -1, "unknown airport code -> -1");

    // 3) Dates
    Date past(2025, 6, 1);
    std::string err;
    std::vector<Passenger> one = {{"Mona Ali", false}};
    CHECK(!sys.isDateAllowed(past), "date in the past is rejected");
    CHECK(!sys.isDateAllowed(today), "today is not bookable (MIN_DAYS_AHEAD = 1)");
    CHECK(sys.isDateAllowed(today.addDays(1)) && sys.isDateAllowed(today.addDays(365)), "tomorrow .. +365 days accepted");
    CHECK(!sys.isDateAllowed(today.addDays(366)), "more than a year ahead is rejected");
    CHECK(sys.book(routes[0], past, one, {0}, false, err) == nullptr && !err.empty(), "booking with a past date fails: " + err);

    // 4) Booking, PNR, hash search
    Date day = today.addDays(10);
    int left = sys.seatsLeft(routes[0], day);
    std::cout << "   seats left on first route: " << left << "\n";
    Booking* b = sys.book(routes[0], day, one, {0}, false, err);
    if (!b) { // seat 0 may be taken by seed data -> pick first free seat
        int s = 0; while (!sys.seatIsFree(routes[0].flights[0], sys.legDates(routes[0], day)[0], s)) ++s;
        b = sys.book(routes[0], day, one, {s}, false, err);
    }
    CHECK(b != nullptr, "booking confirmed, PNR = " + (b ? b->pnr : "-"));
    CHECK(b && sys.findByPnr(b->pnr) == b, "PNR found with the hash table");
    CHECK(b && sys.findByPnr("  " + std::string(1, (char)tolower(b->pnr[0])) + b->pnr.substr(1) + " ") == b, "PNR search ignores case and spaces");
    CHECK(sys.findByPnr("ZZZ-000") == nullptr, "unknown PNR -> not found");
    CHECK(sys.book(routes[0], day, {{"", false}}, {0}, false, err) == nullptr, "empty passenger name rejected: " + err);
    CHECK(sys.book(routes[0], day, {{"Child Only", true}}, {0}, false, err) == nullptr, "child travelling alone rejected: " + err);

    // 5) Cancel / undo
    CHECK(sys.cancel(b->pnr, err) && b->status == BookingStatus::Cancelled, "cancel works");
    CHECK(!sys.cancel(b->pnr, err), "cancelling twice fails: " + err);
    CHECK(sys.undoCancel(b->pnr, err) && b->status == BookingStatus::Confirmed, "undo cancel restores the booking");
    CHECK(!sys.cancel("NOP-111", err), "cancel unknown PNR fails: " + err);

    // 6) Waiting list: fill a flight completely, then queue and promote
    int target = -1; Date tday;
    for (int f = 0; f < net.flightCount() && target < 0; ++f)
        for (int dd = 20; dd < 60; ++dd) {
            int fr = sys.freeSeats(f, today.addDays(dd));
            if (fr >= 2 && fr <= 4) { target = f; tday = today.addDays(dd); break; }
        }
    RouteOption direct = net.makeOption({target});
    Date travel = tday;                                    // direct flight: leg date == travel date
    int free = sys.freeSeats(target, travel);
    std::vector<Passenger> many;
    std::vector<int> seats;
    for (int s = 0; s < SEATS_PER_FLIGHT && (int)seats.size() < free; ++s)
        if (sys.seatIsFree(target, travel, s)) seats.push_back(s);
    for (int i = 0; i < free; ++i) many.push_back({"Passenger " + std::to_string(i + 1), false});
    Booking* filler = sys.book(direct, travel, many, seats, false, err);
    CHECK(filler && sys.seatsLeft(direct, travel) == 0, "flight is now full");
    CHECK(sys.book(direct, travel, one, {0}, false, err) == nullptr, "full flight without waitlist -> error: " + err);
    Booking* w1 = sys.book(direct, travel, {{"First Waiting", false}}, {}, true, err);
    Booking* w2 = sys.book(direct, travel, {{"Second Waiting", false}}, {}, true, err);
    CHECK(w1 && w2 && w1->status == BookingStatus::Waitlisted, "passengers join the waiting list");
    CHECK(sys.waitPosition(*w1) == 1 && sys.waitPosition(*w2) == 2, "queue positions are 1 and 2");
    sys.cancel(filler->pnr, err);
    CHECK(w1->status == BookingStatus::Confirmed && w2->status == BookingStatus::Confirmed, "cancellation promotes waiting passengers (FIFO)");
    CHECK(sys.activity().head() && sys.activity().head()->data.kind == "Promoted", "recent activity shows 'Promoted'");

    // 7) Admin: add flight
    int sin = net.airportIndex("SIN"), syd = net.airportIndex("SYD");
    int before = net.flightCount();
    net.addFlight(syd, net.airportIndex("CAI"), 900, 1200, 600, err);
    CHECK(net.flightCount() == before + 1, "admin can add a new flight");
    CHECK(net.addFlight(syd, net.airportIndex("CAI"), 900, 1200, 600, err) == -1, "duplicate flight rejected: " + err);
    CHECK(net.addFlight(sin, sin, 100, 100, 100, err) == -1, "same airport rejected: " + err);

    std::cout << "\nBookings: " << sys.confirmedCount() << " confirmed, " << sys.cancelledCount()
              << " cancelled, seats filled " << sys.seatsFilledPercent() << "%\n";
    std::cout << "\nPassed: " << passed << "  Failed: " << failed << "\n";
    return failed == 0 ? 0 : 1;
}
