#pragma once
// ============================================================================
//  HotelSystem.h  -  hotels near every airport + room booking
//    HashTable<vector<int>> : airport code -> hotels near that airport  O(1)
//    HashTable<int>         : "hotel|room|date" -> rooms already taken   O(1)
//    HashTable<HotelBooking*>: booking code search                        O(1)
//    LinkedList<HotelBooking>: all hotel bookings                         O(1) insert
// ============================================================================
#include <random>
#include <string>
#include <vector>
#include "DataStructures.h"
#include "FlightNetwork.h"
#include "Models.h"

const int MAX_NIGHTS = 30;
const int MAX_ROOMS  = 5;
const int ROOM_TYPES = 3;                       // Standard, Deluxe, Suite

enum class HotelSort { Nearest, Cheapest, TopRated };

struct RoomType {
    std::string name;
    int capacity = 2;                           // guests per room
    double price = 0;                           // USD per night
    int totalRooms = 0;
};

struct Hotel {
    std::string name;
    int airport = 0;                            // airport index
    int stars = 3;
    double distanceKm = 1;                      // distance from the airport
    double rating = 4.0;
    std::vector<std::string> amenities;
    RoomType rooms[ROOM_TYPES];
};

struct HotelBooking {
    std::string code;                           // HTL-12345
    int hotel = 0;
    int roomType = 0;
    int rooms = 1;
    std::string guestName;
    int adults = 1, children = 0;
    Date checkIn, checkOut;
    int nights = 1;
    double total = 0;
    bool cancelled = false;
};

class HotelSystem {
public:
    HotelSystem(const FlightNetwork& network, const Date& today);

    int hotelCount() const { return static_cast<int>(hotels_.size()); }
    const Hotel& hotel(int i) const { return hotels_[i]; }
    std::vector<int> hotelsNear(int airport, HotelSort sort) const;

    Date earliestDate() const { return today_.addDays(MIN_DAYS_AHEAD); }
    Date latestDate() const   { return today_.addDays(MAX_DAYS_AHEAD); }
    bool isDateAllowed(const Date& d) const { return earliestDate() <= d && d <= latestDate(); }

    int roomsLeft(int hotelIdx, int roomType, const Date& checkIn, int nights);   // minimum over the nights
    double totalPrice(int hotelIdx, int roomType, int rooms, int nights) const;

    HotelBooking* book(int hotelIdx, int roomType, int rooms, const std::string& guestName,
                       int adults, int children, const Date& checkIn, int nights, std::string& error);
    bool cancel(const std::string& code, std::string& error);
    HotelBooking* findByCode(const std::string& code) const;

    const LinkedList<HotelBooking>& bookings() const { return bookings_; }
    int activeCount() const;

private:
    static std::string normalize(const std::string& s);
    std::string generateCode();
    int& takenRooms(int hotelIdx, int roomType, const Date& night);

    const FlightNetwork& net_;
    Date today_;
    std::vector<Hotel> hotels_;
    HashTable<std::vector<int>> byAirport_;
    HashTable<int> taken_;
    HashTable<HotelBooking*> codeTable_;
    LinkedList<HotelBooking> bookings_;
    std::mt19937 rng_;
};
