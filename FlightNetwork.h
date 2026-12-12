#pragma once
// ============================================================================
//  FlightNetwork.h
//  Graph of airports (vertices) and flights (directed edges).
//    - adjacency list stored in a vector of vectors
//    - Dijkstra  : cheapest / fastest / best-value route   O(V^2 + E)
//    - BFS       : route with the fewest stops             O(V + E)
//    - HashTable : airport-code lookup and duplicate-flight check (O(1))
// ============================================================================
#include <string>
#include <vector>
#include "DataStructures.h"
#include "Models.h"

class FlightNetwork {
public:
    FlightNetwork();    // loads the airports and builds the flight network

    // ---- airports & flights management ----
    int  airportCount() const { return static_cast<int>(airports_.size()); }
    const Airport& airport(int i) const { return airports_[i]; }
    int  airportIndex(const std::string& code) const;          // -1 if unknown
    int  flightCount() const { return static_cast<int>(flights_.size()); }
    const Flight& flight(int i) const { return flights_[i]; }
    const std::vector<int>& flightsFrom(int airport) const { return adj_[airport]; }

    // Admin: add a new directed flight. Returns flight index or -1 (error filled).
    int addFlight(int from, int to, double price, int durationMin, int depMinutes,
                  std::string& error);

    // ---- route search ----
    RouteOption dijkstra(int from, int to, WeightMode mode, int bannedFlight = -1) const;
    RouteOption bfsFewestStops(int from, int to) const;
    // Runs all searches, removes duplicates, sorts by the user's priority.
    std::vector<RouteOption> findRoutes(int from, int to, Priority priority) const;

    RouteOption makeOption(const std::vector<int>& flightIdx) const;
    std::vector<std::string> routeCodes(const RouteOption& r) const;   // {"CAI","IST","ICN"}

private:
    int  addDirected(int from, int to);        // generated flight (price/time from distance)
    void link(int a, int b);                   // adds a->b and b->a (once)
    int  nearest(int from, bool hubsOnly, const std::vector<bool>& used) const;
    static double distanceKm(const Airport& a, const Airport& b);
    static std::string pairKey(int a, int b);

    std::vector<Airport> airports_;
    std::vector<Flight>  flights_;
    std::vector<std::vector<int>> adj_;        // adj_[airport] -> outgoing flight indices
    HashTable<int> codeIndex_;                 // "CAI" -> airport index
    HashTable<int> flightPairs_;               // "from>to" -> flight index
    int nextFlightNumber_;
};
