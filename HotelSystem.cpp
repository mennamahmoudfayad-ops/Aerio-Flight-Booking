#include "HotelSystem.h"
#include <cctype>
#include <cmath>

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

struct HotelTemplate { const char* prefix; const char* suffix; int stars; double minKm, maxKm; };

// Six hotels are generated for every airport (sample data).
const HotelTemplate TEMPLATES[] = {
    {"",       " Airport Hotel",     3, 0.4, 2.0},
    {"",       " Airport Inn",       2, 0.5, 3.0},
    {"Grand ", " Hotel",             5, 5.0, 14.0},
    {"",       " Plaza Suites",      4, 3.0, 9.0},
    {"",       " Garden Residence",  4, 2.0, 7.0},
    {"",       " City Lodge",        3, 4.0, 12.0},
};

double baseNightPrice(int stars) {
    switch (stars) {
    case 2: return 38;
    case 3: return 65;
    case 4: return 115;
    default: return 220;
    }
}

} // namespace

HotelSystem::HotelSystem(const FlightNetwork& network, const Date& today)
    : net_(network), today_(today), byAirport_(128), taken_(4096), codeTable_(128),
      rng_(std::random_device{}()) {
    for (int a = 0; a < net_.airportCount(); ++a) {
        const Airport& ap = net_.airport(a);
        double countryFactor = 0.80 + (hash32(ap.country) % 60) / 100.0;       // cheaper / pricier countries
        std::vector<int>& list = byAirport_.getOrCreate(ap.code);
        for (int k = 0; k < 6; ++k) {
            const HotelTemplate& t = TEMPLATES[k];
            unsigned h = hash32(ap.code + "#" + std::to_string(k));
            Hotel hotel;
            hotel.name = std::string(t.prefix) + ap.city + t.suffix;
            hotel.airport = a;
            hotel.stars = t.stars;
            hotel.distanceKm = std::floor((t.minKm + (h % 1000) / 1000.0 * (t.maxKm - t.minKm)) * 10 + 0.5) / 10.0;
            hotel.rating = 3.6 + ((h / 13) % 14) / 10.0;
            if (hotel.rating > 4.9) hotel.rating = 4.9;

            double standard = std::floor(baseNightPrice(t.stars) * countryFactor + 0.5);
            hotel.rooms[0] = {"Standard Room", 2, standard, static_cast<int>(8 + h % 7)};
            hotel.rooms[1] = {"Deluxe Room",   3, std::floor(standard * 1.35 + 0.5), static_cast<int>(4 + (h / 7) % 5)};
            hotel.rooms[2] = {"Family Suite",  4, std::floor(standard * 2.10 + 0.5), static_cast<int>(1 + (h / 11) % 4)};

            hotel.amenities.push_back("Free Wi-Fi");
            hotel.amenities.push_back("24h reception");
            if (hotel.distanceKm < 4.0) hotel.amenities.push_back("Airport shuttle");
            if (t.stars >= 3 && (h & 1)) hotel.amenities.push_back("Breakfast included");
            if (t.stars >= 3) hotel.amenities.push_back("Restaurant");
            if (t.stars >= 4) { hotel.amenities.push_back("Pool"); hotel.amenities.push_back("Gym"); }
            if (t.stars == 5) hotel.amenities.push_back("Spa");

            list.push_back(static_cast<int>(hotels_.size()));
            hotels_.push_back(hotel);
        }
    }
}

// Hotels of one airport, sorted with insertion sort (small lists).
std::vector<int> HotelSystem::hotelsNear(int airport, HotelSort sort) const {
    std::vector<int> result;
    if (airport < 0 || airport >= net_.airportCount()) return result;
    const std::vector<int>* list = byAirport_.find(net_.airport(airport).code);
    if (!list) return result;
    result = *list;

    auto better = [&](int a, int b) {
        const Hotel& x = hotels_[a];
        const Hotel& y = hotels_[b];
        switch (sort) {
        case HotelSort::Nearest:  return x.distanceKm < y.distanceKm;
        case HotelSort::Cheapest: return x.rooms[0].price < y.rooms[0].price;
        case HotelSort::TopRated: return x.rating > y.rating;
        }
        return false;
    };
    for (std::size_t i = 1; i < result.size(); ++i) {
        int key = result[i];
        std::size_t j = i;
        while (j > 0 && better(key, result[j - 1])) { result[j] = result[j - 1]; --j; }
        result[j] = key;
    }
    return result;
}

// Rooms already taken on one night. First access seeds a deterministic occupancy (0..85%).
int& HotelSystem::takenRooms(int hotelIdx, int roomType, const Date& night) {
    std::string key = std::to_string(hotelIdx) + "|" + std::to_string(roomType) + "|" + night.toString();
    bool created = false;
    int& v = taken_.getOrCreate(key, &created);
    if (created) v = static_cast<int>(hash32(key) % 86) * hotels_[hotelIdx].rooms[roomType].totalRooms / 100;
    return v;
}

int HotelSystem::roomsLeft(int hotelIdx, int roomType, const Date& checkIn, int nights) {
    if (hotelIdx < 0 || hotelIdx >= hotelCount() || roomType < 0 || roomType >= ROOM_TYPES) return 0;
    int best = hotels_[hotelIdx].rooms[roomType].totalRooms;
    for (int n = 0; n < nights; ++n) {
        int left = hotels_[hotelIdx].rooms[roomType].totalRooms - takenRooms(hotelIdx, roomType, checkIn.addDays(n));
        if (left < best) best = left;
    }
    return best < 0 ? 0 : best;
}

double HotelSystem::totalPrice(int hotelIdx, int roomType, int rooms, int nights) const {
    if (hotelIdx < 0 || hotelIdx >= hotelCount() || roomType < 0 || roomType >= ROOM_TYPES) return 0;
    return hotels_[hotelIdx].rooms[roomType].price * rooms * nights;
}

std::string HotelSystem::normalize(const std::string& s) {
    std::string t = trim(s);
    for (char& c : t) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return t;
}

std::string HotelSystem::generateCode() {
    std::string code;
    do {
        code = "HTL-";
        for (int i = 0; i < 5; ++i) code += static_cast<char>('0' + rng_() % 10);
    } while (codeTable_.contains(code));                  // hash table guarantees a unique code
    return code;
}

HotelBooking* HotelSystem::book(int hotelIdx, int roomType, int rooms, const std::string& guestName,
                                int adults, int children, const Date& checkIn, int nights, std::string& error) {
    if (hotelIdx < 0 || hotelIdx >= hotelCount()) { error = "Please choose a hotel."; return nullptr; }
    if (roomType < 0 || roomType >= ROOM_TYPES)    { error = "Please choose a room type."; return nullptr; }
    if (rooms < 1 || rooms > MAX_ROOMS)            { error = "You can book from 1 to 5 rooms."; return nullptr; }
    if (nights < 1 || nights > MAX_NIGHTS)         { error = "A stay can be from 1 to 30 nights."; return nullptr; }
    if (trim(guestName).empty())                   { error = "Please enter the guest name."; return nullptr; }
    if (adults < 1 || children < 0)                { error = "At least one adult is required."; return nullptr; }
    if (!isDateAllowed(checkIn)) {
        error = "Check-in must be between " + earliestDate().toString() + " and " + latestDate().toString() + ".";
        return nullptr;
    }
    const RoomType& rt = hotels_[hotelIdx].rooms[roomType];
    if (adults + children > rt.capacity * rooms) {
        error = "This room type fits up to " + std::to_string(rt.capacity * rooms) + " guests for " +
                std::to_string(rooms) + " room(s).";
        return nullptr;
    }
    if (roomsLeft(hotelIdx, roomType, checkIn, nights) < rooms) {
        error = "Not enough rooms left for these dates.";
        return nullptr;
    }

    HotelBooking b;
    b.code = generateCode();
    b.hotel = hotelIdx;
    b.roomType = roomType;
    b.rooms = rooms;
    b.guestName = trim(guestName);
    b.adults = adults;
    b.children = children;
    b.checkIn = checkIn;
    b.checkOut = checkIn.addDays(nights);
    b.nights = nights;
    b.total = totalPrice(hotelIdx, roomType, rooms, nights);

    HotelBooking& stored = bookings_.pushBack(b);                      // Linked List
    codeTable_.getOrCreate(stored.code) = &stored;                     // Hash Table
    for (int n = 0; n < nights; ++n) takenRooms(hotelIdx, roomType, checkIn.addDays(n)) += rooms;
    return &stored;
}

bool HotelSystem::cancel(const std::string& code, std::string& error) {
    HotelBooking* b = findByCode(code);
    if (!b) { error = "No hotel booking with this code."; return false; }
    if (b->cancelled) { error = "This hotel booking is already cancelled."; return false; }
    for (int n = 0; n < b->nights; ++n) takenRooms(b->hotel, b->roomType, b->checkIn.addDays(n)) -= b->rooms;
    b->cancelled = true;
    return true;
}

HotelBooking* HotelSystem::findByCode(const std::string& code) const {
    HotelBooking** p = codeTable_.find(normalize(code));
    return p ? *p : nullptr;
}

int HotelSystem::activeCount() const {
    int c = 0;
    for (auto* n = bookings_.head(); n; n = n->next) if (!n->data.cancelled) ++c;
    return c;
}
