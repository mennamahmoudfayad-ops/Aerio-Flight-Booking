#include "FlightNetwork.h"
#include <cmath>

namespace {

struct AirportRow {
    const char* code; const char* city; const char* country; const char* name;
    double lat, lon; bool hub;
};

// Every airport listed here is connected to the network (see FlightNetwork()).
const AirportRow AIRPORTS[] = {
    // ---- Egypt ----
    {"CAI","Cairo","Egypt","Cairo International",30.1219,31.4056,true},
    {"HBE","Alexandria","Egypt","Borg El Arab",30.9177,29.6964,false},
    {"SSH","Sharm El Sheikh","Egypt","Sharm El Sheikh International",27.9773,34.3948,false},
    {"HRG","Hurghada","Egypt","Hurghada International",27.1783,33.7994,false},
    {"LXR","Luxor","Egypt","Luxor International",25.6710,32.7066,false},
    {"ASW","Aswan","Egypt","Aswan International",23.9644,32.8200,false},
    // ---- Middle East ----
    {"DXB","Dubai","UAE","Dubai International",25.2532,55.3657,true},
    {"AUH","Abu Dhabi","UAE","Zayed International",24.4330,54.6511,false},
    {"DOH","Doha","Qatar","Hamad International",25.2731,51.6081,true},
    {"JED","Jeddah","Saudi Arabia","King Abdulaziz International",21.6796,39.1565,true},
    {"RUH","Riyadh","Saudi Arabia","King Khalid International",24.9576,46.6988,false},
    {"KWI","Kuwait City","Kuwait","Kuwait International",29.2266,47.9689,false},
    {"BAH","Manama","Bahrain","Bahrain International",26.2708,50.6336,false},
    {"MCT","Muscat","Oman","Muscat International",23.5933,58.2844,false},
    {"AMM","Amman","Jordan","Queen Alia International",31.7226,35.9932,false},
    {"BEY","Beirut","Lebanon","Rafic Hariri International",33.8209,35.4884,false},
    // ---- Turkey ----
    {"IST","Istanbul","Turkey","Istanbul Airport",41.2753,28.7519,true},
    {"SAW","Istanbul","Turkey","Sabiha Gokcen",40.8986,29.3092,false},
    {"AYT","Antalya","Turkey","Antalya Airport",36.8987,30.8005,false},
    // ---- Europe ----
    {"LHR","London","United Kingdom","Heathrow",51.4700,-0.4543,true},
    {"LGW","London","United Kingdom","Gatwick",51.1537,-0.1821,false},
    {"CDG","Paris","France","Charles de Gaulle",49.0097,2.5479,true},
    {"FRA","Frankfurt","Germany","Frankfurt Airport",50.0379,8.5622,true},
    {"MUC","Munich","Germany","Munich Airport",48.3538,11.7861,false},
    {"AMS","Amsterdam","Netherlands","Schiphol",52.3105,4.7683,false},
    {"MAD","Madrid","Spain","Barajas",40.4983,-3.5676,false},
    {"BCN","Barcelona","Spain","El Prat",41.2974,2.0833,false},
    {"FCO","Rome","Italy","Fiumicino",41.8003,12.2389,false},
    {"MXP","Milan","Italy","Malpensa",45.6306,8.7281,false},
    {"ATH","Athens","Greece","Eleftherios Venizelos",37.9364,23.9445,false},
    {"ZRH","Zurich","Switzerland","Zurich Airport",47.4647,8.5492,false},
    {"VIE","Vienna","Austria","Vienna International",48.1103,16.5697,false},
    {"LIS","Lisbon","Portugal","Humberto Delgado",38.7742,-9.1342,false},
    // ---- Americas ----
    {"JFK","New York","USA","John F. Kennedy",40.6413,-73.7781,true},
    {"EWR","New York","USA","Newark Liberty",40.6895,-74.1745,false},
    {"LAX","Los Angeles","USA","Los Angeles International",33.9416,-118.4085,false},
    {"SFO","San Francisco","USA","San Francisco International",37.6213,-122.3790,false},
    {"ORD","Chicago","USA","O'Hare",41.9742,-87.9073,false},
    {"MIA","Miami","USA","Miami International",25.7959,-80.2870,false},
    {"YYZ","Toronto","Canada","Pearson",43.6777,-79.6248,false},
    {"MEX","Mexico City","Mexico","Benito Juarez",19.4363,-99.0721,false},
    {"GRU","Sao Paulo","Brazil","Guarulhos",-23.4356,-46.4731,false},
    // ---- Asia ----
    {"SIN","Singapore","Singapore","Changi",1.3644,103.9915,true},
    {"HKG","Hong Kong","China","Hong Kong International",22.3080,113.9185,true},
    {"ICN","Seoul","South Korea","Incheon",37.4602,126.4407,true},
    {"NRT","Tokyo","Japan","Narita",35.7720,140.3929,false},
    {"HND","Tokyo","Japan","Haneda",35.5494,139.7798,false},
    {"PEK","Beijing","China","Capital International",40.0799,116.6031,false},
    {"PVG","Shanghai","China","Pudong",31.1443,121.8083,false},
    {"BKK","Bangkok","Thailand","Suvarnabhumi",13.6900,100.7501,false},
    {"KUL","Kuala Lumpur","Malaysia","KLIA",2.7456,101.7099,false},
    {"CGK","Jakarta","Indonesia","Soekarno-Hatta",-6.1256,106.6559,false},
    {"MNL","Manila","Philippines","Ninoy Aquino",14.5086,121.0194,false},
    {"DEL","Delhi","India","Indira Gandhi",28.5562,77.1000,false},
    {"BOM","Mumbai","India","Chhatrapati Shivaji",19.0896,72.8656,false},
    // ---- Africa & Oceania ----
    {"JNB","Johannesburg","South Africa","O.R. Tambo",-26.1392,28.2460,false},
    {"CMN","Casablanca","Morocco","Mohammed V",33.3675,-7.5898,false},
    {"TUN","Tunis","Tunisia","Tunis-Carthage",36.8510,10.2272,false},
    {"NBO","Nairobi","Kenya","Jomo Kenyatta",-1.3192,36.9278,false},
    {"ADD","Addis Ababa","Ethiopia","Bole International",8.9779,38.7993,false},
    {"LOS","Lagos","Nigeria","Murtala Muhammed",6.5774,3.3212,false},
    {"SYD","Sydney","Australia","Kingsford Smith",-33.9399,151.1753,false},
};

unsigned hash32(const std::string& s) {
    unsigned h = 2166136261u;
    for (unsigned char c : s) { h ^= c; h *= 16777619u; }
    return h;
}

const double INF = 1e18;

double edgeWeight(const Flight& f, WeightMode mode) {
    switch (mode) {
    case WeightMode::Cost:     return f.price;
    case WeightMode::Time:     return f.durationMin + LAYOVER_MIN;       // layover counted per flight
    case WeightMode::Balanced: return f.price + (f.durationMin + LAYOVER_MIN) / 60.0 * 25.0;
    }
    return f.price;
}

} // namespace

// ============================================================================
FlightNetwork::FlightNetwork() : nextFlightNumber_(100) {
    for (const AirportRow& r : AIRPORTS) {
        Airport a{r.code, r.city, r.country, r.name, r.lat, r.lon, r.hub};
        codeIndex_.getOrCreate(a.code) = static_cast<int>(airports_.size());
        airports_.push_back(a);
    }
    const int n = airportCount();
    adj_.assign(n, std::vector<int>());

    // 1) every hub is connected to every other hub (full mesh)
    for (int i = 0; i < n; ++i)
        for (int j = i + 1; j < n; ++j)
            if (airports_[i].hub && airports_[j].hub) link(i, j);

    // 2) every non-hub airport is connected to its 3 nearest hubs
    //    -> the graph is connected: ANY airport can reach ANY other airport
    for (int i = 0; i < n; ++i) {
        if (airports_[i].hub) continue;
        std::vector<bool> used(n, false);
        for (int k = 0; k < 3; ++k) {
            int h = nearest(i, true, used);
            if (h < 0) break;
            used[h] = true;
            link(i, h);
        }
    }

    // 3) every airport also gets short direct flights to its 2 nearest neighbours
    for (int i = 0; i < n; ++i) {
        std::vector<bool> used(n, false);
        used[i] = true;
        for (int k = 0; k < 2; ++k) {
            int j = nearest(i, false, used);
            if (j < 0) break;
            used[j] = true;
            link(i, j);
        }
    }
}

int FlightNetwork::airportIndex(const std::string& code) const {
    const int* p = codeIndex_.find(code);
    return p ? *p : -1;
}

std::string FlightNetwork::pairKey(int a, int b) {
    return std::to_string(a) + ">" + std::to_string(b);
}

double FlightNetwork::distanceKm(const Airport& a, const Airport& b) {
    const double R = 6371.0, rad = 3.14159265358979323846 / 180.0;
    double dLat = (b.lat - a.lat) * rad, dLon = (b.lon - a.lon) * rad;
    double h = std::sin(dLat / 2) * std::sin(dLat / 2) +
               std::cos(a.lat * rad) * std::cos(b.lat * rad) * std::sin(dLon / 2) * std::sin(dLon / 2);
    return 2 * R * std::asin(std::sqrt(h));
}

// Nearest airport (optionally hubs only) that is not marked as used.
int FlightNetwork::nearest(int from, bool hubsOnly, const std::vector<bool>& used) const {
    int best = -1;
    double bestKm = INF;
    for (int j = 0; j < airportCount(); ++j) {
        if (j == from || used[j]) continue;
        if (hubsOnly && !airports_[j].hub) continue;
        double km = distanceKm(airports_[from], airports_[j]);
        if (km < bestKm) { bestKm = km; best = j; }
    }
    return best;
}

int FlightNetwork::addDirected(int from, int to) {
    double km = distanceKm(airports_[from], airports_[to]);
    Flight f;
    f.id = "AR" + std::to_string(nextFlightNumber_++);
    f.from = from;
    f.to = to;
    unsigned h = hash32(airports_[from].code + airports_[to].code);
    int dur = static_cast<int>(km / 800.0 * 60.0) + 35;       // cruise 800 km/h + 35 min
    dur = ((dur + 2) / 5) * 5;                                // round to 5 minutes
    f.durationMin = dur < 50 ? 50 : dur;
    double factor = 0.80 + (h % 60) / 100.0;                  // fare variation 0.80 .. 1.39
    double price = 45.0 + km * 0.075 * factor;
    f.price = std::floor(price + 0.5);
    f.depMinutes = 300 + static_cast<int>((h / 7) % 72) * 15; // 05:00 .. 22:45
    int idx = static_cast<int>(flights_.size());
    flights_.push_back(f);
    adj_[from].push_back(idx);
    flightPairs_.getOrCreate(pairKey(from, to)) = idx;
    return idx;
}

void FlightNetwork::link(int a, int b) {
    if (!flightPairs_.contains(pairKey(a, b))) addDirected(a, b);
    if (!flightPairs_.contains(pairKey(b, a))) addDirected(b, a);
}

int FlightNetwork::addFlight(int from, int to, double price, int durationMin, int depMinutes,
                             std::string& error) {
    if (from < 0 || from >= airportCount() || to < 0 || to >= airportCount()) {
        error = "Please choose valid airports."; return -1;
    }
    if (from == to) { error = "Departure and arrival airports must be different."; return -1; }
    if (flightPairs_.contains(pairKey(from, to))) {
        error = "A flight between these airports already exists."; return -1;
    }
    if (price <= 0 || price > 20000) { error = "Fare must be between 1 and 20000 USD."; return -1; }
    if (durationMin < 30 || durationMin > 1500) { error = "Duration must be between 30 minutes and 25 hours."; return -1; }
    if (depMinutes < 0 || depMinutes >= 1440) { error = "Invalid departure time."; return -1; }

    Flight f;
    f.id = "AR" + std::to_string(nextFlightNumber_++);
    f.from = from; f.to = to;
    f.price = price; f.durationMin = durationMin; f.depMinutes = depMinutes;
    int idx = static_cast<int>(flights_.size());
    flights_.push_back(f);
    adj_[from].push_back(idx);
    flightPairs_.getOrCreate(pairKey(from, to)) = idx;
    return idx;
}

// ============================================================================
RouteOption FlightNetwork::makeOption(const std::vector<int>& flightIdx) const {
    RouteOption r;
    r.flights = flightIdx;
    for (int fi : flightIdx) {
        r.totalMinutes += flights_[fi].durationMin;
        r.adultFare += flights_[fi].price;
    }
    if (!flightIdx.empty()) r.totalMinutes += LAYOVER_MIN * static_cast<int>(flightIdx.size() - 1);
    r.stops = flightIdx.empty() ? 0 : static_cast<int>(flightIdx.size()) - 1;
    return r;
}

std::vector<std::string> FlightNetwork::routeCodes(const RouteOption& r) const {
    std::vector<std::string> codes;
    for (std::size_t i = 0; i < r.flights.size(); ++i) {
        const Flight& f = flights_[r.flights[i]];
        if (i == 0) codes.push_back(airports_[f.from].code);
        codes.push_back(airports_[f.to].code);
    }
    return codes;
}

// ---------------------------------------------------------------------------
//  Dijkstra (array version, O(V^2 + E)) - cheapest / fastest / best value
// ---------------------------------------------------------------------------
RouteOption FlightNetwork::dijkstra(int src, int dst, WeightMode mode, int bannedFlight) const {
    const int n = airportCount();
    if (src < 0 || dst < 0 || src >= n || dst >= n || src == dst) return RouteOption();

    std::vector<double> dist(n, INF);
    std::vector<int> prevFlight(n, -1);
    std::vector<bool> done(n, false);
    dist[src] = 0;

    for (int iter = 0; iter < n; ++iter) {
        int u = -1;
        for (int i = 0; i < n; ++i)
            if (!done[i] && dist[i] < INF && (u == -1 || dist[i] < dist[u])) u = i;
        if (u == -1) break;
        done[u] = true;
        if (u == dst) break;
        for (int fi : adj_[u]) {
            if (fi == bannedFlight) continue;                 // used to find alternatives
            const Flight& f = flights_[fi];
            double nd = dist[u] + edgeWeight(f, mode);
            if (nd < dist[f.to]) { dist[f.to] = nd; prevFlight[f.to] = fi; }
        }
    }
    if (dist[dst] >= INF) return RouteOption();           // unreachable

    std::vector<int> path;
    for (int v = dst; v != src; v = flights_[prevFlight[v]].from) path.push_back(prevFlight[v]);
    return makeOption(std::vector<int>(path.rbegin(), path.rend()));
}

// ---------------------------------------------------------------------------
//  BFS (uses our own Queue) - fewest flights; ties broken by the lowest fare
// ---------------------------------------------------------------------------
RouteOption FlightNetwork::bfsFewestStops(int src, int dst) const {
    const int n = airportCount();
    if (src < 0 || dst < 0 || src >= n || dst >= n || src == dst) return RouteOption();

    std::vector<int> level(n, -1), order;
    Queue<int> q;
    level[src] = 0;
    q.enqueue(src);
    int u;
    while (q.dequeue(u)) {
        order.push_back(u);
        for (int fi : adj_[u]) {
            int v = flights_[fi].to;
            if (level[v] == -1) { level[v] = level[u] + 1; q.enqueue(v); }
        }
    }
    if (level[dst] == -1) return RouteOption();

    std::vector<double> cost(n, INF);
    std::vector<int> prevFlight(n, -1);
    cost[src] = 0;
    for (int x : order) {                                  // BFS order = non-decreasing level
        if (cost[x] >= INF) continue;
        for (int fi : adj_[x]) {
            const Flight& f = flights_[fi];
            if (level[f.to] == level[x] + 1 && cost[x] + f.price < cost[f.to]) {
                cost[f.to] = cost[x] + f.price;
                prevFlight[f.to] = fi;
            }
        }
    }
    std::vector<int> path;
    for (int v = dst; v != src; v = flights_[prevFlight[v]].from) path.push_back(prevFlight[v]);
    return makeOption(std::vector<int>(path.rbegin(), path.rend()));
}

// ---------------------------------------------------------------------------
static bool isBetter(const RouteOption& a, const RouteOption& b, Priority p) {
    switch (p) {
    case Priority::Cheapest:    return a.adultFare < b.adultFare ||
                                       (a.adultFare == b.adultFare && a.totalMinutes < b.totalMinutes);
    case Priority::Fastest:     return a.totalMinutes < b.totalMinutes ||
                                       (a.totalMinutes == b.totalMinutes && a.adultFare < b.adultFare);
    case Priority::FewestStops: return a.stops < b.stops ||
                                       (a.stops == b.stops && a.adultFare < b.adultFare);
    }
    return false;
}

std::vector<RouteOption> FlightNetwork::findRoutes(int from, int to, Priority priority) const {
    std::vector<RouteOption> opts;
    const int MAX_STOPS = 2;                                // routes with more stops are hidden
    auto add = [&opts, MAX_STOPS](RouteOption r, const char* tag) {
        if (r.flights.empty() || r.stops > MAX_STOPS) return;
        for (RouteOption& o : opts)
            if (o.flights == r.flights) {                   // same route, extra label
                bool has = false;
                for (const std::string& t : o.tags) if (t == tag) has = true;
                if (!has) o.tags.push_back(tag);
                return;
            }
        r.tags.push_back(tag);
        opts.push_back(r);
    };
    add(dijkstra(from, to, WeightMode::Cost),     "Cheapest");
    add(dijkstra(from, to, WeightMode::Time),     "Fastest");
    add(bfsFewestStops(from, to),                 "Fewest Stops");
    add(dijkstra(from, to, WeightMode::Balanced), "Best Value");

    // Alternatives: ban the first flight of the best route and search again.
    if (!opts.empty() && opts.size() < 4) {
        int banned = opts[0].flights[0];
        add(dijkstra(from, to, WeightMode::Cost, banned), "Alternative");
        add(dijkstra(from, to, WeightMode::Time, banned), "Alternative");
    }

    // insertion sort by the passenger's priority
    for (std::size_t i = 1; i < opts.size(); ++i) {
        RouteOption key = opts[i];
        std::size_t j = i;
        while (j > 0 && isBetter(key, opts[j - 1], priority)) { opts[j] = opts[j - 1]; --j; }
        opts[j] = key;
    }
    if (!opts.empty()) opts[0].topPick = true;
    return opts;
}
