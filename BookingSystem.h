#pragma once
// ============================================================================
//  BookingSystem.h
//  Bookings, seats, PNR codes, cancellation and waiting lists.
//    LinkedList<Booking>   : all bookings (insertBack)           - booking management
//    LinkedList<Activity>  : recent activity (insertFront)       - admin screen
//    HashTable<Booking*>   : PNR -> booking                      - PNR searching O(1)
//    HashTable<FlightDay>  : "flight|date" -> seats + Queue      - seat availability
//    Queue<Booking*>       : waiting list of every flight/day    - FIFO promotion
// ============================================================================
#include <random>
#include <string>
#include <vector>
#include "DataStructures.h"
#include "FlightNetwork.h"
#include "Models.h"

enum class BookingStatus { Confirmed, Waitlisted, Cancelled };

struct Passenger {
    std::string name;
    bool child = false;
    int age = 0;                                // children: 2..11
};

struct Booking {
    std::string pnr;
    std::vector<Passenger> passengers;
    RouteOption route;
    Date travelDate;
    std::vector<Date> legDates;                 // date of every flight of the route
    std::vector<std::vector<int>> legSeats;     // [leg][passenger] -> seat index
    BookingStatus status = BookingStatus::Confirmed;
    BookingStatus statusBeforeCancel = BookingStatus::Confirmed;
    double totalPrice = 0;
};

struct FlightDay {                              // one flight on one date
    std::vector<std::string> owner;             // owner[seat] = PNR, "" = free
    Queue<Booking*> waitlist;                   // passengers waiting for a seat
    FlightDay() : owner(SEATS_PER_FLIGHT) {}
};

struct Activity {
    std::string kind;                           // "Cancelled" / "Promoted" / "Added" / "Restored"
    std::string text;
};

class BookingSystem {
public:
    BookingSystem(FlightNetwork& network, const Date& today);

    // ---- dates ----
    Date earliestDate() const { return today_.addDays(MIN_DAYS_AHEAD); }
    Date latestDate() const   { return today_.addDays(MAX_DAYS_AHEAD); }
    bool isDateAllowed(const Date& d) const { return earliestDate() <= d && d <= latestDate(); }
    std::vector<Date> legDates(const RouteOption& route, const Date& travelDate) const;

    // ---- seat availability ----
    FlightDay& flightDay(int flightIdx, const Date& date);
    int  freeSeats(int flightIdx, const Date& date);
    int  seatsLeft(const RouteOption& route, const Date& date);     // minimum over all legs
    bool seatIsFree(int flightIdx, const Date& date, int seat);
    std::vector<int> blockedLegs(const RouteOption& route, const Date& date, int passengers);

    // ---- booking operations ----
    // firstLegSeats: seats chosen on the first flight (other flights are auto-assigned).
    // If some flight has too few seats the booking is only created when joinWaitlist is true.
    Booking* book(const RouteOption& route, const Date& date, const std::vector<Passenger>& pax,
                  const std::vector<int>& firstLegSeats, bool joinWaitlist, std::string& error);
    bool cancel(const std::string& pnr, std::string& error);
    bool undoCancel(const std::string& pnr, std::string& error);
    Booking* findByPnr(const std::string& pnr) const;                // hash table lookup
    int waitPosition(const Booking& b);                              // 1-based, 0 if none

    // ---- reports ----
    const LinkedList<Booking>& bookings() const { return bookings_; }
    const LinkedList<Activity>& activity() const { return activity_; }
    int confirmedCount() const;
    int waitlistedCount() const;
    int cancelledCount() const;
    int seatsFilledPercent() const;
    double fareFor(const RouteOption& route, const std::vector<Passenger>& pax) const;

    void logActivity(const std::string& kind, const std::string& text) { log(kind, text); }   // admin events
    static std::string normalizePnr(const std::string& s);
    static std::string seatsText(const std::vector<int>& seats);

private:
    static std::string flightKey(int flightIdx, const Date& d);
    void seedFlightDay(FlightDay& fd, const std::string& key);
    std::vector<int> pickSeats(FlightDay& fd, int n, const std::vector<int>& preferred);
    void assignSeats(Booking& b, const std::vector<int>& firstLegPreferred, bool usePreviousSeats);
    void releaseSeats(Booking& b);
    void enqueueWaitlists(Booking& b, const std::vector<int>& legs);
    void removeFromWaitlists(Booking& b);
    void promoteFrom(FlightDay& fd);
    std::string generatePnr();
    void log(const std::string& kind, const std::string& text);
    static std::string namesOf(const Booking& b);

    FlightNetwork& net_;
    Date today_;
    LinkedList<Booking>  bookings_;
    LinkedList<Activity> activity_;
    HashTable<Booking*>  pnrTable_;
    HashTable<FlightDay> days_;
    std::mt19937 rng_;
};
