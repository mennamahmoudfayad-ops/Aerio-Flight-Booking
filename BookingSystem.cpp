#include "BookingSystem.h"
#include <cctype>

namespace {
unsigned hash32(const std::string& s) {
    unsigned h = 2166136261u;
    for (unsigned char c : s) { h ^= c; h *= 16777619u; }
    return h;
}
std::string trim(const std::string& s) {
    std::size_t a = 0, b = s.size();
    while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
    return s.substr(a, b - a);
}
} // namespace

BookingSystem::BookingSystem(FlightNetwork& network, const Date& today)
    : net_(network), today_(today), pnrTable_(128), days_(1024), rng_(std::random_device{}()) {}

// ----------------------------------------------------------------------------
std::string BookingSystem::normalizePnr(const std::string& s) {
    std::string t = trim(s);
    for (char& c : t) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return t;
}

std::string BookingSystem::seatsText(const std::vector<int>& seats) {
    std::string r;
    for (std::size_t i = 0; i < seats.size(); ++i) {
        if (i) r += ", ";
        r += seatLabel(seats[i]);
    }
    return r;
}

std::string BookingSystem::flightKey(int flightIdx, const Date& d) {
    return std::to_string(flightIdx) + "|" + d.toString();
}

std::string BookingSystem::namesOf(const Booking& b) {
    std::string r;
    for (std::size_t i = 0; i < b.passengers.size(); ++i) {
        if (i) r += ", ";
        r += b.passengers[i].name;
    }
    return r;
}

void BookingSystem::log(const std::string& kind, const std::string& text) {
    activity_.pushFront(Activity{kind, text});       // newest first
}

// ---- dates -----------------------------------------------------------------
// Date of every flight: later flights can fall on the next day(s).
std::vector<Date> BookingSystem::legDates(const RouteOption& route, const Date& travelDate) const {
    std::vector<Date> dates;
    if (route.flights.empty()) return dates;
    int cursor = net_.flight(route.flights[0]).depMinutes;
    for (int fi : route.flights) {
        dates.push_back(travelDate.addDays(cursor / 1440));
        cursor += net_.flight(fi).durationMin + LAYOVER_MIN;
    }
    return dates;
}

// ---- seat inventory ----------------------------------------------------------
// Each flight/day gets a deterministic pseudo-random starting occupancy,
// so some flights are nearly full and a few are completely full.
void BookingSystem::seedFlightDay(FlightDay& fd, const std::string& key) {
    unsigned s = hash32(key);
    if (s == 0) s = 1;
    auto next = [&s]() { s = s * 1664525u + 1013904223u; return s >> 8; };
    unsigned roll = next() % 100;
    if (roll < 7) {                                   // ~7% of flights are full
        for (std::string& o : fd.owner) o = "SEED";
        return;
    }
    unsigned occupancy = 20 + next() % 70;            // 20% .. 89% taken
    for (std::string& o : fd.owner)
        if (next() % 100 < occupancy) o = "SEED";
}

FlightDay& BookingSystem::flightDay(int flightIdx, const Date& date) {
    std::string key = flightKey(flightIdx, date);
    bool created = false;
    FlightDay& fd = days_.getOrCreate(key, &created);
    if (created) seedFlightDay(fd, key);
    return fd;
}

int BookingSystem::freeSeats(int flightIdx, const Date& date) {
    FlightDay& fd = flightDay(flightIdx, date);
    int n = 0;
    for (const std::string& o : fd.owner) if (o.empty()) ++n;
    return n;
}

bool BookingSystem::seatIsFree(int flightIdx, const Date& date, int seat) {
    if (seat < 0 || seat >= SEATS_PER_FLIGHT) return false;
    return flightDay(flightIdx, date).owner[seat].empty();
}

int BookingSystem::seatsLeft(const RouteOption& route, const Date& date) {
    std::vector<Date> dates = legDates(route, date);
    int best = SEATS_PER_FLIGHT;
    for (std::size_t i = 0; i < route.flights.size(); ++i) {
        int f = freeSeats(route.flights[i], dates[i]);
        if (f < best) best = f;
    }
    return best;
}

std::vector<int> BookingSystem::blockedLegs(const RouteOption& route, const Date& date, int passengers) {
    std::vector<int> blocked;
    std::vector<Date> dates = legDates(route, date);
    for (std::size_t i = 0; i < route.flights.size(); ++i)
        if (freeSeats(route.flights[i], dates[i]) < passengers) blocked.push_back(static_cast<int>(i));
    return blocked;
}

// Takes the preferred seats when they are all valid and free, else the lowest free seats.
std::vector<int> BookingSystem::pickSeats(FlightDay& fd, int n, const std::vector<int>& preferred) {
    if (static_cast<int>(preferred.size()) == n) {
        bool ok = true;
        for (int s : preferred) if (s < 0 || s >= SEATS_PER_FLIGHT || !fd.owner[s].empty()) ok = false;
        if (ok) return preferred;
    }
    std::vector<int> chosen;
    for (int s = 0; s < SEATS_PER_FLIGHT && static_cast<int>(chosen.size()) < n; ++s)
        if (fd.owner[s].empty()) chosen.push_back(s);
    return chosen;
}

// Reserves seats on every flight of the booking.
//   first flight : firstLegPreferred (passenger choice), later flights: same seats if free.
//   usePreviousSeats: (undo cancel) try the seats the booking had before.
void BookingSystem::assignSeats(Booking& b, const std::vector<int>& firstLegPreferred, bool usePreviousSeats) {
    const int n = static_cast<int>(b.passengers.size());
    std::vector<std::vector<int>> previous = b.legSeats;
    b.legSeats.assign(b.route.flights.size(), std::vector<int>());
    for (std::size_t i = 0; i < b.route.flights.size(); ++i) {
        FlightDay& fd = flightDay(b.route.flights[i], b.legDates[i]);
        std::vector<int> preferred;
        if (usePreviousSeats && i < previous.size()) preferred = previous[i];
        else if (i == 0) preferred = firstLegPreferred;
        else preferred = b.legSeats[0];
        b.legSeats[i] = pickSeats(fd, n, preferred);
        for (int s : b.legSeats[i]) fd.owner[s] = b.pnr;
    }
}

void BookingSystem::releaseSeats(Booking& b) {
    for (std::size_t i = 0; i < b.legSeats.size(); ++i) {
        FlightDay& fd = flightDay(b.route.flights[i], b.legDates[i]);
        for (int s : b.legSeats[i])
            if (s >= 0 && s < SEATS_PER_FLIGHT && fd.owner[s] == b.pnr) fd.owner[s].clear();
    }
}

// ---- waiting lists -----------------------------------------------------------
void BookingSystem::enqueueWaitlists(Booking& b, const std::vector<int>& legs) {
    for (int i : legs) flightDay(b.route.flights[i], b.legDates[i]).waitlist.enqueue(&b);
}

void BookingSystem::removeFromWaitlists(Booking& b) {
    for (std::size_t i = 0; i < b.route.flights.size(); ++i)
        flightDay(b.route.flights[i], b.legDates[i]).waitlist.remove(&b);
}

// FIFO: the first passenger in the queue gets the seat; if the first one still cannot
// be served nobody behind him jumps the queue.
void BookingSystem::promoteFrom(FlightDay& fd) {
    Booking* front = nullptr;
    while (fd.waitlist.front(front)) {
        if (!blockedLegs(front->route, front->travelDate, static_cast<int>(front->passengers.size())).empty())
            break;
        removeFromWaitlists(*front);
        assignSeats(*front, std::vector<int>(), false);
        front->status = BookingStatus::Confirmed;
        log("Promoted", namesOf(*front) + " (" + front->pnr + ")");
    }
}

int BookingSystem::waitPosition(const Booking& b) {
    if (b.status != BookingStatus::Waitlisted) return 0;
    for (std::size_t i = 0; i < b.route.flights.size(); ++i) {
        int pos = flightDay(b.route.flights[i], b.legDates[i]).waitlist.position(const_cast<Booking*>(&b));
        if (pos > 0) return pos;
    }
    return 0;
}

// ---- PNR ---------------------------------------------------------------------
// Format ABC-123. The hash table guarantees uniqueness.
std::string BookingSystem::generatePnr() {
    std::string pnr;
    do {
        pnr.clear();
        for (int i = 0; i < 3; ++i) pnr += static_cast<char>('A' + rng_() % 26);
        pnr += '-';
        for (int i = 0; i < 3; ++i) pnr += static_cast<char>('0' + rng_() % 10);
    } while (pnrTable_.contains(pnr));
    return pnr;
}

Booking* BookingSystem::findByPnr(const std::string& pnr) const {
    Booking** p = pnrTable_.find(normalizePnr(pnr));
    return p ? *p : nullptr;
}

double BookingSystem::fareFor(const RouteOption& route, const std::vector<Passenger>& pax) const {
    double total = 0;
    for (const Passenger& p : pax) total += route.adultFare * (p.child ? CHILD_FARE_FACTOR : 1.0);
    return static_cast<long long>(total * 100 + 0.5) / 100.0;
}

// ---- main operations ----------------------------------------------------------
Booking* BookingSystem::book(const RouteOption& route, const Date& date, const std::vector<Passenger>& pax,
                             const std::vector<int>& firstLegSeats, bool joinWaitlist, std::string& error) {
    if (route.flights.empty()) { error = "No route selected."; return nullptr; }
    if (pax.empty() || static_cast<int>(pax.size()) > MAX_PASSENGERS) {
        error = "Passengers must be between 1 and 9."; return nullptr;
    }
    int adults = 0;
    for (const Passenger& p : pax) {
        if (trim(p.name).empty()) { error = "Every passenger needs a name."; return nullptr; }
        if (p.child && (p.age < 2 || p.age > 11)) { error = "Child age must be between 2 and 11."; return nullptr; }
        if (!p.child) ++adults;
    }
    if (adults == 0) { error = "At least one adult must travel with children."; return nullptr; }
    if (!isDateAllowed(date)) {
        error = "Travel date must be between " + earliestDate().toString() + " and " + latestDate().toString() + ".";
        return nullptr;
    }

    const int n = static_cast<int>(pax.size());
    std::vector<int> blocked = blockedLegs(route, date, n);

    if (blocked.empty()) {                              // seats are available -> validate the choice
        if (static_cast<int>(firstLegSeats.size()) != n) { error = "Please choose " + std::to_string(n) + " seat(s)."; return nullptr; }
        std::vector<Date> dates = legDates(route, date);
        for (std::size_t i = 0; i < firstLegSeats.size(); ++i) {
            if (!seatIsFree(route.flights[0], dates[0], firstLegSeats[i])) { error = "A selected seat is no longer free."; return nullptr; }
            for (std::size_t j = i + 1; j < firstLegSeats.size(); ++j)
                if (firstLegSeats[i] == firstLegSeats[j]) { error = "The same seat was selected twice."; return nullptr; }
        }
    } else if (!joinWaitlist) {
        error = "Not enough seats on this route.";
        return nullptr;
    }

    Booking b;
    b.pnr = generatePnr();
    b.passengers = pax;
    b.route = route;
    b.travelDate = date;
    b.legDates = legDates(route, date);
    b.totalPrice = fareFor(route, pax);
    b.status = blocked.empty() ? BookingStatus::Confirmed : BookingStatus::Waitlisted;

    Booking& stored = bookings_.pushBack(b);            // Linked List
    pnrTable_.getOrCreate(stored.pnr) = &stored;        // Hash Table
    if (stored.status == BookingStatus::Confirmed) assignSeats(stored, firstLegSeats, false);
    else enqueueWaitlists(stored, blocked);             // Queue
    log("Added", stored.pnr);
    return &stored;
}

bool BookingSystem::cancel(const std::string& pnr, std::string& error) {
    Booking* b = findByPnr(pnr);
    if (!b) { error = "No booking with this PNR."; return false; }
    if (b->status == BookingStatus::Cancelled) { error = "This booking is already cancelled."; return false; }

    b->statusBeforeCancel = b->status;
    if (b->status == BookingStatus::Confirmed) {
        std::string seats = b->legSeats.empty() ? "" : seatsText(b->legSeats[0]);
        releaseSeats(*b);
        b->status = BookingStatus::Cancelled;
        log("Cancelled", b->pnr + " - seats " + seats);
        for (std::size_t i = 0; i < b->route.flights.size(); ++i)      // free seats -> promote waiting passengers
            promoteFrom(flightDay(b->route.flights[i], b->legDates[i]));
    } else {                                                           // waitlisted -> leave the queue
        removeFromWaitlists(*b);
        b->status = BookingStatus::Cancelled;
        log("Cancelled", b->pnr + " - waiting list");
    }
    return true;
}

bool BookingSystem::undoCancel(const std::string& pnr, std::string& error) {
    Booking* b = findByPnr(pnr);
    if (!b) { error = "No booking with this PNR."; return false; }
    if (b->status != BookingStatus::Cancelled) { error = "This booking is not cancelled."; return false; }

    std::vector<int> blocked = blockedLegs(b->route, b->travelDate, static_cast<int>(b->passengers.size()));
    if (blocked.empty()) {
        b->status = BookingStatus::Confirmed;
        assignSeats(*b, std::vector<int>(), true);
        log("Restored", b->pnr);
        return true;
    }
    if (b->statusBeforeCancel == BookingStatus::Waitlisted) {          // back to the end of the queue
        b->status = BookingStatus::Waitlisted;
        enqueueWaitlists(*b, blocked);
        log("Restored", b->pnr + " - waiting list");
        return true;
    }
    error = "Sorry, the seats of this booking were taken after the cancellation.";
    return false;
}

// ---- reports -----------------------------------------------------------------
int BookingSystem::confirmedCount() const {
    int c = 0;
    for (auto* n = bookings_.head(); n; n = n->next) if (n->data.status == BookingStatus::Confirmed) ++c;
    return c;
}
int BookingSystem::waitlistedCount() const {
    int c = 0;
    for (auto* n = bookings_.head(); n; n = n->next) if (n->data.status == BookingStatus::Waitlisted) ++c;
    return c;
}
int BookingSystem::cancelledCount() const {
    int c = 0;
    for (auto* n = bookings_.head(); n; n = n->next) if (n->data.status == BookingStatus::Cancelled) ++c;
    return c;
}

int BookingSystem::seatsFilledPercent() const {
    long long taken = 0, total = 0;
    days_.forEach([&](const std::string&, FlightDay& fd) {
        for (const std::string& o : fd.owner) { if (!o.empty()) ++taken; ++total; }
    });
    return total == 0 ? 0 : static_cast<int>(taken * 100 / total);
}
