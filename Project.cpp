// ============================================================================
//  Smart Emergency Response & Ambulance Dispatch Optimization System (simplified)
//  Algorithms: Hash Table, Binary Heap, Merge Sort, Randomized QuickSort,
//              Quickselect, 0/1 Knapsack (DP), BFS, DFS, Dijkstra, Greedy dispatch
// ============================================================================
#include <algorithm>
#include <chrono>
#include <climits>
#include <iomanip>
#include <iostream>
#include <queue>
#include <random>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>
using namespace std;

const int INF = INT_MAX / 4;   // "unreachable"
mt19937 rng(42);               // random pivots for QuickSort / Quickselect

// ------------------------------ Input helpers -------------------------------
int readInt(const string& prompt, int lo, int hi) {
    while (true) {
        cout << prompt;
        string line;
        if (!getline(cin, line)) throw runtime_error("input closed");
        try {
            size_t pos;
            int v = stoi(line, &pos);
            if (pos == line.size() && v >= lo && v <= hi) return v;
        } catch (...) {}
        cout << "  Enter a number between " << lo << " and " << hi << ".\n";
    }
}
string readString(const string& prompt) {
    while (true) {
        cout << prompt;
        string line;
        if (!getline(cin, line)) throw runtime_error("input closed");
        if (!line.empty()) return line;
        cout << "  Input cannot be empty.\n";
    }
}
void header(const string& t) { cout << "\n" << string(70, '=') << "\n" << t << "\n" << string(70, '=') << "\n"; }
double msSince(chrono::steady_clock::time_point s) {
    return chrono::duration<double, milli>(chrono::steady_clock::now() - s).count();
}

// ------------------------------ Entities ------------------------------------
// Equipment ids are unique across the WHOLE system (every physical item has its own id).
struct Equipment { int id = 0; string name; int weight = 0; int utility = 0; };  // utility = simulation score

struct Ambulance {
    int id = 0, location = 0, capacity = 0;
    bool busy = false;
    vector<Equipment> pool;     // equipment that could be loaded
    vector<int> loadout;        // indexes into pool chosen by the knapsack
};
struct Hospital { int id = 0; string name; int location = 0; };

// status: 0 = Pending, 1 = Assigned, 2 = Completed.  priority: 5 = critical ... 1 = minor
struct Request {
    int id = 0, location = 0, reportTime = 0, priority = 1, hospitalId = 0, status = 0;
    int ambulanceId = -1, ambulanceStart = -1, assignTime = -1;
    int eta = -1;             // travel time ambulance -> incident
    int toHospital = -1;      // travel time incident -> hospital
    int actualResponse = -1;  // (waiting before dispatch) + eta, set on completion
};
const char* statusName[] = {"Pending", "Assigned", "Completed"};
string priorityLabel(int p) {
    const char* names[] = {"", "Minor", "Low", "Medium", "High", "Critical"};
    if (p < 1 || p > 5) return to_string(p);
    return to_string(p) + " " + names[p];
}
int loadoutWeight(const Ambulance& a) { int s = 0; for (int i : a.loadout) s += a.pool[i].weight; return s; }
int loadoutUtility(const Ambulance& a) { int s = 0; for (int i : a.loadout) s += a.pool[i].utility; return s; }

// ------------------------------ Hash table (separate chaining) --------------
// Maps an id to the position of the object in a vector. Average O(1) lookup.
// put() refuses duplicate keys, so one key can never appear twice.
class HashTable {
    vector<vector<pair<int, int>>> buckets;
    size_t bucketOf(int key) const { return (size_t)((unsigned)key % buckets.size()); }
public:
    HashTable() : buckets(101) {}
    bool put(int key, int index) {             // false if the key already exists
        vector<pair<int, int>>& chain = buckets[bucketOf(key)];
        for (const auto& p : chain)
            if (p.first == key) return false;
        chain.push_back({key, index});
        return true;
    }
    int get(int key) const {                   // -1 if missing
        for (const auto& p : buckets[bucketOf(key)])
            if (p.first == key) return p.second;
        return -1;
    }
};

// ------------------------------ Binary heap (priority queue) ----------------
// Smallest (a, b, id) is on top. Requests use a = -priority, b = reportTime.
// Dijkstra uses a = distance.
struct HeapItem { int a, b, id; };
bool heapBefore(const HeapItem& x, const HeapItem& y) {
    if (x.a != y.a) return x.a < y.a;
    if (x.b != y.b) return x.b < y.b;
    return x.id < y.id;
}
class MinHeap {
    vector<HeapItem> h;
public:
    bool empty() const { return h.empty(); }
    size_t size() const { return h.size(); }
    void push(HeapItem x) {                      // O(log n)
        h.push_back(x);
        int i = (int)h.size() - 1;
        while (i > 0 && heapBefore(h[i], h[(i - 1) / 2])) { swap(h[i], h[(i - 1) / 2]); i = (i - 1) / 2; }
    }
    bool pop(HeapItem& out) {                    // O(log n); false if the heap is empty
        if (h.empty()) return false;
        out = h[0];
        h[0] = h.back();
        h.pop_back();
        int i = 0, n = (int)h.size();
        while (true) {
            int l = 2 * i + 1, r = l + 1, best = i;
            if (l < n && heapBefore(h[l], h[best])) best = l;
            if (r < n && heapBefore(h[r], h[best])) best = r;
            if (best == i) break;
            swap(h[i], h[best]);
            i = best;
        }
        return true;
    }
};

// ------------------------------ Sorting and selection -----------------------
// A comparator returns true when a must come BEFORE b.
typedef bool (*Cmp)(const Request&, const Request&);
bool byPriority(const Request& a, const Request& b) {   // high priority first, then earlier report
    if (a.priority != b.priority) return a.priority > b.priority;
    if (a.reportTime != b.reportTime) return a.reportTime < b.reportTime;
    return a.id < b.id;
}
bool byPriorityOnly(const Request& a, const Request& b) { return a.priority > b.priority; }  // many ties (benchmark)
bool byTime(const Request& a, const Request& b) {
    return a.reportTime != b.reportTime ? a.reportTime < b.reportTime : a.id < b.id;
}
bool byEta(const Request& a, const Request& b) {
    return a.eta != b.eta ? a.eta < b.eta : a.id < b.id;
}
bool byActual(const Request& a, const Request& b) {
    return a.actualResponse != b.actualResponse ? a.actualResponse < b.actualResponse : a.id < b.id;
}

// Merge Sort: stable, always O(n log n)
void mergeSort(vector<Request>& a, vector<Request>& tmp, int lo, int hi, Cmp cmp) {  // sorts [lo, hi)
    if (hi - lo < 2) return;
    int mid = lo + (hi - lo) / 2;
    mergeSort(a, tmp, lo, mid, cmp);
    mergeSort(a, tmp, mid, hi, cmp);
    int i = lo, j = mid, k = lo;
    while (i < mid && j < hi) tmp[k++] = cmp(a[j], a[i]) ? a[j++] : a[i++];
    while (i < mid) tmp[k++] = a[i++];
    while (j < hi) tmp[k++] = a[j++];
    for (k = lo; k < hi; k++) a[k] = tmp[k];
}
void mergeSort(vector<Request>& a, Cmp cmp) {
    vector<Request> tmp(a.size());
    mergeSort(a, tmp, 0, (int)a.size(), cmp);
}

// 3-way partition around a random pivot (handles many equal keys, e.g. only 5 priorities).
// Afterwards: a[lo..lt-1] < pivot, a[lt..gt] == pivot, a[gt+1..hi] > pivot.
void partition3(vector<Request>& a, int lo, int hi, Cmp cmp, int& lt, int& gt) {
    Request pivot = a[lo + (int)(rng() % (unsigned)(hi - lo + 1))];
    lt = lo; gt = hi;
    int i = lo;
    while (i <= gt) {
        if (cmp(a[i], pivot)) swap(a[lt++], a[i++]);
        else if (cmp(pivot, a[i])) swap(a[i], a[gt--]);
        else i++;
    }
}
// Randomized QuickSort: expected O(n log n), in place
void quickSort(vector<Request>& a, int lo, int hi, Cmp cmp) {
    if (lo >= hi) return;
    int lt, gt;
    partition3(a, lo, hi, cmp, lt, gt);
    quickSort(a, lo, lt - 1, cmp);
    quickSort(a, gt + 1, hi, cmp);
}
void quickSort(vector<Request>& a, Cmp cmp) { quickSort(a, 0, (int)a.size() - 1, cmp); }

// Quickselect: k-th element (0-based) in the order of cmp, expected O(n), no full sort.
// The caller must make sure 0 <= k < a.size() (a is a copy, the original stays unsorted).
Request quickSelect(vector<Request> a, int k, Cmp cmp) {
    if (a.empty()) throw logic_error("quickSelect on an empty list");
    k = max(0, min(k, (int)a.size() - 1));
    int lo = 0, hi = (int)a.size() - 1, lt, gt;
    while (lo < hi) {
        partition3(a, lo, hi, cmp, lt, gt);
        if (k < lt) hi = lt - 1;
        else if (k > gt) lo = gt + 1;
        else return a[k];
    }
    return a[lo];
}

// ------------------------------ 0/1 Knapsack (Dynamic Programming) ----------
// dp[i][w] = best utility using the first i items with capacity w
//   dp[i][w] = dp[i-1][w]                                       if weight_i > w
//   dp[i][w] = max(dp[i-1][w], dp[i-1][w-weight_i] + utility_i) otherwise
// Returns the indexes of the chosen items.
vector<int> knapsack(const vector<Equipment>& items, int cap, bool showTable) {
    int n = (int)items.size();
    if (cap < 0) cap = 0;
    vector<vector<int>> dp(n + 1, vector<int>(cap + 1, 0));
    for (int i = 1; i <= n; i++)
        for (int w = 0; w <= cap; w++) {
            dp[i][w] = dp[i - 1][w];
            if (items[i - 1].weight <= w)
                dp[i][w] = max(dp[i][w], dp[i - 1][w - items[i - 1].weight] + items[i - 1].utility);
        }
    vector<int> chosen;                      // walk back: if the value changed, item i was taken
    for (int i = n, w = cap; i >= 1; i--)
        if (dp[i][w] != dp[i - 1][w]) { chosen.push_back(i - 1); w -= items[i - 1].weight; }
    reverse(chosen.begin(), chosen.end());
    if (showTable) {
        if (cap > 60) { cout << "  (capacity > 60 kg: DP table not printed, it is too wide)\n"; return chosen; }
        cout << "  DP table (rows = items, columns = capacity in kg):\n  " << setw(22) << "";
        for (int w = 0; w <= cap; w++) cout << setw(4) << w;
        cout << "\n";
        for (int i = 0; i <= n; i++) {
            cout << "  " << left << setw(22) << (i == 0 ? string("(no items)") : items[i - 1].name) << right;
            for (int w = 0; w <= cap; w++) cout << setw(4) << dp[i][w];
            cout << "\n";
        }
    }
    return chosen;
}

// ------------------------------ Road network (graph) ------------------------
struct Edge { int to, w; };                  // w = travel time in minutes
struct Paths { vector<int> dist, prev; };

class RoadNetwork {
public:
    vector<string> names;
    vector<vector<Edge>> adj;                // adjacency list

    int count() const { return (int)names.size(); }
    bool valid(int a) const { return a >= 0 && a < count(); }
    int find(const string& n) const {
        for (int i = 0; i < count(); i++) if (names[i] == n) return i;
        return -1;
    }
    int addArea(const string& n) {
        if (n.empty() || find(n) != -1) return -1;
        names.push_back(n);
        adj.emplace_back();
        return count() - 1;
    }
    void setEdge(int u, int v, int w) {      // add or overwrite u -> v
        for (Edge& e : adj[u]) if (e.to == v) { e.w = w; return; }
        adj[u].push_back({v, w});
    }
    bool addRoad(int u, int v, int w, bool twoWay) {
        if (!valid(u) || !valid(v) || u == v || w < 0) return false;   // no negative times
        setEdge(u, v, w);
        if (twoWay) setEdge(v, u, w);
        return true;
    }
    void print() const {
        for (int u = 0; u < count(); u++) {
            cout << "  [" << setw(2) << u << "] " << left << setw(15) << names[u] << right << "->";
            if (adj[u].empty()) cout << " (no outgoing roads)";
            for (const Edge& e : adj[u]) cout << " " << names[e.to] << "(" << e.w << ")";
            cout << "\n";
        }
    }
    string routeText(const vector<int>& path) const {
        string s;
        for (size_t i = 0; i < path.size(); i++) s += (i ? " -> " : "") + names[path[i]];
        return s;
    }
    int routeMinutes(const vector<int>& path) const {   // total time of a given route
        int total = 0;
        for (size_t i = 0; i + 1 < path.size(); i++)
            for (const Edge& e : adj[path[i]]) if (e.to == path[i + 1]) { total += e.w; break; }
        return total;
    }

    // Dijkstra: fastest routes from src (non-negative weights). O((V+E) log V)
    Paths dijkstra(int src) const {
        Paths p;
        p.dist.assign(count(), INF);
        p.prev.assign(count(), -1);
        if (!valid(src)) return p;           // everything unreachable
        MinHeap heap;
        p.dist[src] = 0;
        heap.push({0, 0, src});
        HeapItem t;
        while (heap.pop(t)) {
            int d = t.a, u = t.id;
            if (d > p.dist[u]) continue;     // outdated heap entry
            for (const Edge& e : adj[u])
                if (d + e.w < p.dist[e.to]) {
                    p.dist[e.to] = d + e.w;
                    p.prev[e.to] = u;
                    heap.push({p.dist[e.to], 0, e.to});
                }
        }
        return p;
    }
    static vector<int> path(const Paths& p, int dst) {   // empty if unreachable
        vector<int> r;
        if (dst < 0 || dst >= (int)p.dist.size() || p.dist[dst] >= INF) return r;
        for (int v = dst; v != -1; v = p.prev[v]) r.push_back(v);
        reverse(r.begin(), r.end());
        return r;
    }
    // BFS: route with the fewest roads (ignores travel time). O(V + E)
    vector<int> bfsPath(int src, int dst) const {
        vector<int> r;
        if (!valid(src) || !valid(dst)) return r;
        vector<int> parent(count(), -2);
        queue<int> q;
        parent[src] = -1;
        q.push(src);
        while (!q.empty()) {
            int u = q.front(); q.pop();
            for (const Edge& e : adj[u])
                if (parent[e.to] == -2) { parent[e.to] = u; q.push(e.to); }
        }
        if (parent[dst] == -2) return r;
        for (int v = dst; v != -1; v = parent[v]) r.push_back(v);
        reverse(r.begin(), r.end());
        return r;
    }
    // DFS: every area reachable from src (in visiting order). O(V + E)
    void dfs(int u, vector<bool>& seen, vector<int>& order) const {
        seen[u] = true;
        order.push_back(u);
        for (const Edge& e : adj[u]) if (!seen[e.to]) dfs(e.to, seen, order);
    }
};

// ------------------------------ Dispatcher ----------------------------------
class Dispatcher {
public:
    RoadNetwork net;
    vector<Ambulance> ambulances;  HashTable ambIndex;     // ambulance id -> position in 'ambulances'
    vector<Hospital> hospitals;    HashTable hospIndex;    // hospital id  -> position in 'hospitals'
    vector<Request> requests;      HashTable reqIndex;     // request id   -> position in 'requests'
    HashTable equipIndex;          // equipment id -> position of the OWNING ambulance (global uniqueness check)
    MinHeap pending;               // priority queue of pending requests
    int nextRequestId = 1, simTime = 0;

    Ambulance* findAmbulance(int id) { int i = ambIndex.get(id); return i < 0 ? nullptr : &ambulances[i]; }
    Hospital* findHospital(int id) { int i = hospIndex.get(id); return i < 0 ? nullptr : &hospitals[i]; }
    Request* findRequest(int id) { int i = reqIndex.get(id); return i < 0 ? nullptr : &requests[i]; }
    string area(int a) const { return net.valid(a) ? net.names[a] : "?"; }
    void listAreas() const {
        cout << "  Areas: ";
        for (int i = 0; i < net.count(); i++) cout << (i ? ", " : "") << i << "=" << net.names[i];
        cout << "\n";
    }
    int chooseArea(const string& prompt) {      // returns -1 if the network has no areas
        if (net.count() == 0) { cout << "  There are no areas yet.\n"; return -1; }
        listAreas();
        return readInt(prompt, 0, net.count() - 1);
    }

    // ---- ambulances, hospitals, equipment (duplicate checks live here, not in the menus)
    bool addAmbulance(int id, int loc, int cap) {
        if (id <= 0 || !net.valid(loc) || cap < 0) {
            cout << "  Error: invalid ambulance id, location or capacity.\n";
            return false;
        }
        if (findAmbulance(id)) { cout << "  Error: ambulance id " << id << " already exists.\n"; return false; }
        Ambulance a;
        a.id = id; a.location = loc; a.capacity = cap;
        ambIndex.put(id, (int)ambulances.size());   // cannot fail: id was checked above
        ambulances.push_back(a);
        return true;
    }
    bool hasActiveRequest(int ambId) const {
        for (const Request& r : requests) if (r.status == 1 && r.ambulanceId == ambId) return true;
        return false;
    }
    bool addHospital(int id, const string& name, int loc) {
        if (id <= 0 || name.empty() || !net.valid(loc)) {
            cout << "  Error: invalid hospital id, name or location.\n";
            return false;
        }
        if (findHospital(id)) { cout << "  Error: hospital id " << id << " already exists.\n"; return false; }
        Hospital h;
        h.id = id; h.name = name; h.location = loc;
        hospIndex.put(id, (int)hospitals.size());
        hospitals.push_back(h);
        return true;
    }
    bool addEquipment(int ambId, const Equipment& e) {
        int ai = ambIndex.get(ambId);
        if (ai < 0) { cout << "  Error: ambulance " << ambId << " not found.\n"; return false; }
        if (e.id <= 0 || e.name.empty() || e.weight <= 0 || e.utility < 0) {
            cout << "  Error: bad item id, name, weight or utility.\n";
            return false;
        }
        int owner = equipIndex.get(e.id);
        if (owner >= 0) {
            cout << "  Error: equipment id " << e.id << " is already used (by ambulance " << ambulances[owner].id << ").\n";
            return false;
        }
        equipIndex.put(e.id, ai);
        ambulances[ai].pool.push_back(e);
        ambulances[ai].loadout.clear();   // old optimization is outdated
        return true;
    }
    void optimizeLoadout(Ambulance& a, bool verbose, bool showTable) {
        if (verbose) cout << "Ambulance " << a.id << ": capacity " << a.capacity << " kg, " << a.pool.size()
                          << " items in pool (utility = simulation score)\n";
        a.loadout = knapsack(a.pool, a.capacity, showTable);
        if (!verbose) return;
        for (int i : a.loadout)
            cout << "    #" << setw(2) << a.pool[i].id << " " << left << setw(22) << a.pool[i].name << right
                 << setw(3) << a.pool[i].weight << " kg, utility " << a.pool[i].utility << "\n";
        cout << "  Total: " << loadoutWeight(a) << " / " << a.capacity << " kg, utility " << loadoutUtility(a) << "\n";
    }
    void printAmbulances() {
        cout << "  " << left << setw(6) << "ID" << setw(16) << "Location" << setw(11) << "Status" << setw(10) << "Capacity"
             << "Loadout\n" << right;
        for (const Ambulance& a : ambulances)
            cout << "  " << left << setw(6) << a.id << setw(16) << area(a.location) << setw(11) << (a.busy ? "Busy" : "Available")
                 << setw(10) << a.capacity << a.loadout.size() << " items, " << loadoutWeight(a) << " kg, utility "
                 << loadoutUtility(a) << "\n" << right;
        if (ambulances.empty()) cout << "  (no ambulances)\n";
    }
    void printHospitals() {
        for (const Hospital& h : hospitals)
            cout << "  " << h.id << "  " << left << setw(32) << h.name << right << area(h.location) << "\n";
        if (hospitals.empty()) cout << "  (no hospitals)\n";
    }

    // ---- requests (ids are generated automatically, so they are always unique)
    int registerRequest(int loc, int time, int priority, int hospId, bool show = true) {
        if (!net.valid(loc) || time < 0 || priority < 1 || priority > 5 || !findHospital(hospId)) {
            cout << "  Error: invalid area, time, priority or hospital.\n";
            return -1;
        }
        Request r;
        r.id = nextRequestId++;
        r.location = loc; r.reportTime = time; r.priority = priority; r.hospitalId = hospId;
        reqIndex.put(r.id, (int)requests.size());
        requests.push_back(r);
        pending.push({-priority, time, r.id});   // high priority first, then earlier time
        if (show) cout << "  Registered request #" << r.id << " (" << priorityLabel(priority) << ") at " << area(loc) << "\n";
        return r.id;
    }
    void printRequests() {
        cout << "  " << left << setw(5) << "ID" << setw(12) << "Priority" << setw(6) << "Time" << setw(15) << "Incident"
             << setw(32) << "Hospital" << setw(11) << "Status" << setw(6) << "Amb" << setw(6) << "ETA" << "Actual\n" << right;
        for (const Request& r : requests) {
            Hospital* h = findHospital(r.hospitalId);
            cout << "  " << left << setw(5) << r.id << setw(12) << priorityLabel(r.priority) << setw(6) << r.reportTime
                 << setw(15) << area(r.location) << setw(32) << (h ? h->name : "?") << setw(11) << statusName[r.status]
                 << setw(6) << (r.ambulanceId < 0 ? string("-") : to_string(r.ambulanceId))
                 << setw(6) << (r.eta < 0 ? string("-") : to_string(r.eta))
                 << (r.actualResponse < 0 ? string("-") : to_string(r.actualResponse)) << "\n" << right;
        }
        if (requests.empty()) cout << "  (no requests)\n";
    }
    void printRequestDetail(int id) {
        Request* r = findRequest(id);   // hash table lookup
        if (!r) { cout << "  Request not found.\n"; return; }
        Hospital* h = findHospital(r->hospitalId);
        cout << "  Request #" << r->id << ": " << priorityLabel(r->priority) << " at " << area(r->location)
             << ", reported t=" << r->reportTime << ", status " << statusName[r->status]
             << ", hospital " << (h ? h->name : string("?")) << "\n";
        if (r->status == 0 || !h) { cout << "  (not assigned yet)\n"; return; }
        Paths p1 = net.dijkstra(r->ambulanceStart), p2 = net.dijkstra(r->location);
        cout << "  Ambulance " << r->ambulanceId << " dispatched at t=" << r->assignTime << "\n"
             << "  To incident : " << net.routeText(RoadNetwork::path(p1, r->location)) << " [" << r->eta << " min]\n"
             << "  To hospital : " << net.routeText(RoadNetwork::path(p2, h->location)) << " [" << r->toHospital << " min]\n";
        if (r->actualResponse >= 0) cout << "  Actual response time (waiting + travel): " << r->actualResponse << " min\n";
    }

    // ---- GREEDY DISPATCH: most urgent request first, closest available ambulance (Dijkstra)
    int dispatchPending() {
        if (pending.empty()) { cout << "  No pending requests.\n"; return 0; }
        vector<HeapItem> deferred;   // requests that cannot be served now
        int assigned = 0;
        HeapItem item;
        while (pending.pop(item)) {
            Request* rp = findRequest(item.id);
            if (!rp) continue;       // should never happen
            Request& r = *rp;
            Hospital* hp = findHospital(r.hospitalId);
            if (!hp) continue;       // should never happen
            Hospital& h = *hp;
            cout << "\nRequest #" << r.id << " [" << priorityLabel(r.priority) << ", t=" << r.reportTime << "] at " << area(r.location) << "\n";

            int best = -1, bestEta = INF;
            bool anyFree = false;
            for (int i = 0; i < (int)ambulances.size(); i++) {
                if (ambulances[i].busy) continue;
                anyFree = true;
                int eta = net.dijkstra(ambulances[i].location).dist[r.location];
                if (eta >= INF) continue;
                cout << "    candidate: ambulance " << ambulances[i].id << " at " << area(ambulances[i].location) << ", ETA " << eta << " min\n";
                if (best == -1 || eta < bestEta || (eta == bestEta && ambulances[i].id < ambulances[best].id)) { best = i; bestEta = eta; }
            }
            if (!anyFree) {
                cout << "  !! No available ambulance. This and all lower-priority requests stay pending.\n";
                deferred.push_back(item);
                break;
            }
            int toHosp = net.dijkstra(r.location).dist[h.location];
            if (best == -1 || toHosp >= INF) {
                cout << "  !! Unreachable (no ambulance route to the incident, or no route to the hospital). Stays pending.\n";
                deferred.push_back(item);
                continue;
            }
            Ambulance& a = ambulances[best];
            a.busy = true;
            r.status = 1; r.ambulanceId = a.id; r.ambulanceStart = a.location;
            r.assignTime = max(simTime, r.reportTime);
            r.eta = bestEta; r.toHospital = toHosp;
            assigned++;
            cout << "  => ASSIGNED ambulance " << a.id << " (ETA " << bestEta << " min), dispatched at t=" << r.assignTime << "\n"
                 << "     To incident: " << net.routeText(RoadNetwork::path(net.dijkstra(a.location), r.location)) << "\n"
                 << "     To hospital: " << net.routeText(RoadNetwork::path(net.dijkstra(r.location), h.location)) << " [" << toHosp << " min]\n";
        }
        for (const HeapItem& d : deferred) pending.push(d);
        cout << "\nRound finished: " << assigned << " assigned, " << pending.size() << " still pending.\n";
        return assigned;
    }
    bool completeRequest(int id) {
        Request* r = findRequest(id);
        if (!r || r->status != 1) { cout << "  Error: request not found or not in Assigned state.\n"; return false; }
        Ambulance* a = findAmbulance(r->ambulanceId);
        Hospital* h = findHospital(r->hospitalId);
        if (!a || !h) { cout << "  Error: ambulance or hospital record is missing.\n"; return false; }
        r->status = 2;
        r->actualResponse = (r->assignTime - r->reportTime) + r->eta;
        simTime = max(simTime, r->assignTime + r->eta + r->toHospital);
        a->busy = false;
        a->location = h->location;   // the ambulance now waits at the hospital
        cout << "  Request #" << id << " completed. Ambulance " << a->id << " is available at " << h->name
             << ". Actual response " << r->actualResponse << " min. Clock t=" << simTime << "\n";
        return true;
    }

    // ---- analysis (sorting and selection)
    void sortReport(int criterion, bool useMerge) {   // 1 priority, 2 report time, 3 estimated response
        vector<Request> v;
        for (const Request& r : requests) if (criterion != 3 || r.eta >= 0) v.push_back(r);
        Cmp cmp = criterion == 1 ? byPriority : criterion == 2 ? byTime : byEta;
        if (useMerge) mergeSort(v, cmp); else quickSort(v, cmp);
        cout << "  Sorted with " << (useMerge ? "Merge Sort" : "Randomized QuickSort") << " by "
             << (criterion == 1 ? "priority" : criterion == 2 ? "report time" : "estimated response (assigned only)") << ":\n";
        for (const Request& r : v)
            cout << "    #" << setw(2) << r.id << "  " << left << setw(11) << priorityLabel(r.priority) << right << " t=" << setw(3)
                 << r.reportTime << "  ETA " << setw(3) << (r.eta < 0 ? string("-") : to_string(r.eta)) << "  " << statusName[r.status] << "\n";
        if (v.empty()) cout << "    (nothing to show)\n";
    }
    void kthPriorityReport(int k) {
        if (k < 1 || k > (int)requests.size()) { cout << "  k must be between 1 and " << requests.size() << ".\n"; return; }
        Request r = quickSelect(requests, k - 1, byPriority);
        cout << "  #" << k << " most urgent request (Quickselect): request #" << r.id << ", " << priorityLabel(r.priority)
             << ", " << area(r.location) << ", reported t=" << r.reportTime << "\n";
    }
    void medianReport() {
        vector<Request> done;
        for (const Request& r : requests) if (r.status == 2) done.push_back(r);
        int n = (int)done.size();
        if (n == 0) { cout << "  No completed requests yet.\n"; return; }
        double median = quickSelect(done, n / 2, byActual).actualResponse;
        if (n % 2 == 0) median = (median + quickSelect(done, n / 2 - 1, byActual).actualResponse) / 2.0;
        cout << "  Median actual response time over " << n << " completed request(s) (Quickselect): "
             << fixed << setprecision(1) << median << " min\n";
    }
    void performanceReport() {
        cout << "  Ambulance performance (completed requests):\n";
        for (const Ambulance& a : ambulances) {
            int count = 0, total = 0;
            for (const Request& r : requests)
                if (r.status == 2 && r.ambulanceId == a.id) { count++; total += r.actualResponse; }
            cout << "    Ambulance " << a.id << ": " << count << " completed";
            if (count > 0) cout << ", average response " << fixed << setprecision(1) << (double)total / count << " min";
            cout << "\n";
        }
        int pend = 0, ass = 0, comp = 0;
        for (const Request& r : requests) { if (r.status == 0) pend++; else if (r.status == 1) ass++; else comp++; }
        cout << "  Requests: " << pend << " pending, " << ass << " assigned, " << comp << " completed\n";
    }

    // ---- sample data
    void loadSampleData() {
        const char* areas[] = {"Tanta", "El Mahalla", "Kafr El Zayat", "Mansoura", "Damietta", "Samannoud",
                               "Zefta", "Talkha", "Mit Ghamr", "Faraskur", "Kafr El Sheikh", "Remote Village"};
        for (const char* n : areas) net.addArea(n);
        auto road = [&](const char* a, const char* b, int w, bool two) { net.addRoad(net.find(a), net.find(b), w, two); };
        road("Tanta", "El Mahalla", 25, true);      road("Tanta", "Kafr El Zayat", 20, true);
        road("Tanta", "Samannoud", 22, true);       road("Tanta", "Kafr El Sheikh", 30, true);
        road("El Mahalla", "Samannoud", 15, true);  road("El Mahalla", "Kafr El Zayat", 30, true);
        road("El Mahalla", "Mansoura", 35, true);   road("Kafr El Zayat", "Zefta", 18, true);
        road("Zefta", "Mit Ghamr", 14, true);       road("Mit Ghamr", "Mansoura", 20, true);
        road("Samannoud", "Mansoura", 28, true);    road("Mansoura", "Talkha", 8, true);
        road("Mansoura", "Damietta", 45, true);     road("Faraskur", "Damietta", 15, true);
        road("Talkha", "Faraskur", 35, false);      road("Kafr El Sheikh", "Talkha", 40, false);  // one-way roads
        // "Remote Village" has no roads on purpose (unreachable).

        auto at = [&](const char* n) { return net.find(n); };
        addHospital(1, "Tanta University Hospital", at("Tanta"));
        addHospital(2, "El Mahalla General Hospital", at("El Mahalla"));
        addHospital(3, "Mansoura University Hospital", at("Mansoura"));
        addHospital(4, "Damietta General Hospital", at("Damietta"));
        addHospital(5, "Kafr El Zayat General Hospital", at("Kafr El Zayat"));

        // Catalog = item types. Every ambulance gets its own physical copies, and each copy
        // needs a globally unique id, so the real id is ambulanceId * 100 + catalog number.
        vector<Equipment> catalog = {{1, "Defibrillator", 8, 95}, {2, "Oxygen Cylinder", 10, 90}, {3, "Trauma Kit", 6, 80},
                                     {4, "Suction Unit", 5, 55},  {5, "Spine Board", 9, 60},      {6, "ECG Monitor", 7, 65},
                                     {7, "IV Fluid Set", 4, 50},  {8, "Splint Set", 3, 40},       {9, "Portable Ventilator", 15, 85},
                                     {10, "Burn Dressing Kit", 2, 35}};
        addAmbulance(101, at("Tanta"), 45);       addAmbulance(102, at("El Mahalla"), 38);
        addAmbulance(103, at("Kafr El Zayat"), 50); addAmbulance(104, at("Mansoura"), 60);
        addAmbulance(105, at("Damietta"), 30);    addAmbulance(106, at("Samannoud"), 42);
        findAmbulance(106)->busy = true;
        for (int id = 101; id <= 106; id++) {
            for (Equipment e : catalog) {
                if (id == 105 && (e.id == 9 || e.id == 5)) continue;   // small ambulance: no ventilator/spine board
                e.id = id * 100 + e.id;
                addEquipment(id, e);
            }
            optimizeLoadout(*findAmbulance(id), false, false);
        }
        registerRequest(at("Samannoud"), 0, 5, 2, false);   registerRequest(at("Tanta"), 2, 3, 1, false);
        registerRequest(at("Talkha"), 3, 4, 3, false);      registerRequest(at("Zefta"), 4, 5, 5, false);
        registerRequest(at("Damietta"), 5, 2, 4, false);    registerRequest(at("Faraskur"), 6, 4, 4, false);
        registerRequest(at("Mit Ghamr"), 8, 3, 3, false);
    }
};

// ------------------------------ Benchmark -----------------------------------
// Both algorithms receive a copy of the SAME base vector. Each result is checked:
// it must be sorted and contain exactly the same records (id checksum).
// Total orders (random / sorted) give identical output. With duplicate keys Merge Sort is stable
// and QuickSort is not, so equal records may appear in a different order; both are still valid.
bool validSort(const vector<Request>& v, long long idSum, Cmp cmp) {
    long long s = 0;
    for (const Request& r : v) s += r.id;
    if (s != idSum) return false;
    for (size_t i = 1; i < v.size(); i++) if (cmp(v[i], v[i - 1])) return false;
    return true;
}
void runBenchmark() {
    cout << "  Merge Sort vs Randomized QuickSort on request records (same input copy for both)\n"
         << "  Times are the average of several runs, in milliseconds.\n";
    cout << "  " << left << setw(9) << "size" << setw(26) << "input" << right << setw(12) << "merge ms"
         << setw(12) << "quick ms" << setw(10) << "valid?" << "\n";
    mt19937 dataRng(12345);                      // separate generator: the data never depends on QuickSort's pivots
    for (int n : {100, 1000, 10000, 100000}) {
        int reps = n <= 100 ? 200 : n <= 1000 ? 50 : n <= 10000 ? 10 : 3;
        for (int kind = 0; kind < 3; kind++) {   // 0 random, 1 already sorted, 2 duplicate-heavy
            vector<Request> base(n);
            long long idSum = 0;
            for (int i = 0; i < n; i++) {
                base[i].id = i;
                idSum += i;
                base[i].priority = 1 + (int)(dataRng() % 5);                     // only 5 distinct values
                base[i].reportTime = kind == 1 ? i : (int)(dataRng() % 1000000);
            }
            Cmp cmp = kind == 2 ? byPriorityOnly : byTime;
            double mergeMs = 0, quickMs = 0;
            bool ok = true;
            for (int rep = 0; rep < reps; rep++) {
                vector<Request> a = base, b = base;
                auto t1 = chrono::steady_clock::now(); mergeSort(a, cmp); mergeMs += msSince(t1);
                auto t2 = chrono::steady_clock::now(); quickSort(b, cmp);  quickMs += msSince(t2);
                if (rep == 0) ok = validSort(a, idSum, cmp) && validSort(b, idSum, cmp);
            }
            cout << "  " << left << setw(9) << n
                 << setw(26) << (kind == 0 ? "random" : kind == 1 ? "already sorted" : "duplicate-heavy (5 keys)")
                 << right << fixed << setprecision(3) << setw(12) << mergeMs / reps << setw(12) << quickMs / reps
                 << setw(10) << (ok ? "yes" : "NO") << "\n";
        }
    }
}

// ------------------------------ Menus ---------------------------------------
void ambulanceMenu(Dispatcher& d) {
    while (true) {
        cout << "\n[Ambulances] 1 List  2 Add  3 Update location/status  0 Back\n";
        int c = readInt("Choice: ", 0, 3);
        if (c == 0) return;
        if (c == 1) d.printAmbulances();
        else if (c == 2) {
            int id = readInt("New ambulance id: ", 1, 100000);
            if (d.findAmbulance(id)) { cout << "  Error: ambulance id " << id << " already exists.\n"; continue; }
            int loc = d.chooseArea("Location id: ");
            int cap = readInt("Carrying capacity (kg): ", 0, 1000);
            if (d.addAmbulance(id, loc, cap)) cout << "  Added. Give it equipment in the Equipment menu.\n";
        } else {
            Ambulance* a = d.findAmbulance(readInt("Ambulance id: ", 1, 100000));
            if (!a) { cout << "  Not found.\n"; continue; }
            if (d.hasActiveRequest(a->id)) { cout << "  Error: it is serving a request; complete the request first.\n"; continue; }
            int loc = d.chooseArea("New location id: ");
            if (!d.net.valid(loc)) continue;
            int st = readInt("Status (0 = Available, 1 = Busy): ", 0, 1);
            a->location = loc; a->busy = (st == 1);
            cout << "  Updated.\n";
        }
    }
}
void hospitalMenu(Dispatcher& d) {
    while (true) {
        cout << "\n[Hospitals] 1 List  2 Add  0 Back\n";
        int c = readInt("Choice: ", 0, 2);
        if (c == 0) return;
        if (c == 1) d.printHospitals();
        else {
            int id = readInt("New hospital id: ", 1, 100000);
            if (d.findHospital(id)) { cout << "  Error: hospital id " << id << " already exists.\n"; continue; }
            string name = readString("Name: ");
            if (d.addHospital(id, name, d.chooseArea("Location id: "))) cout << "  Added.\n";
        }
    }
}
void roadMenu(Dispatcher& d) {
    while (true) {
        cout << "\n[Road network] 1 Show  2 Add area  3 Add road  4 Fastest route (Dijkstra)\n"
             << "               5 Fewest roads (BFS)  6 Reachable areas (DFS)  0 Back\n";
        int c = readInt("Choice: ", 0, 6);
        RoadNetwork& n = d.net;
        if (c == 0) return;
        if (c == 1) n.print();
        else if (c == 2) cout << (n.addArea(readString("Area name: ")) >= 0 ? "  Added.\n" : "  Error: empty or duplicate name.\n");
        else if (n.count() == 0) cout << "  There are no areas yet.\n";
        else if (c == 3) {
            int u = d.chooseArea("From area id: "), v = d.chooseArea("To area id: ");
            int w = readInt("Travel time (minutes): ", 0, 100000);
            int two = readInt("Two-way? (1 = yes, 0 = one-way): ", 0, 1);
            cout << (n.addRoad(u, v, w, two == 1) ? "  Road saved.\n" : "  Error: invalid road (same area, or bad data).\n");
        } else if (c == 4 || c == 5) {
            int u = d.chooseArea("From area id: "), v = d.chooseArea("To area id: ");
            Paths p = n.dijkstra(u);
            vector<int> route = c == 4 ? RoadNetwork::path(p, v) : n.bfsPath(u, v);
            if (route.empty()) cout << "  " << n.names[v] << " is unreachable from " << n.names[u] << ".\n";
            else if (c == 4) cout << "  Fastest (" << p.dist[v] << " min): " << n.routeText(route) << "\n";
            else cout << "  Fewest roads (" << route.size() - 1 << " roads, " << n.routeMinutes(route) << " min): "
                      << n.routeText(route) << "\n";
        } else {
            int u = d.chooseArea("Start area id: ");
            vector<bool> seen(n.count(), false);
            vector<int> order;
            n.dfs(u, seen, order);
            cout << "  Reachable (DFS order): " << n.routeText(order) << "\n  Unreachable: ";
            bool any = false;
            for (int i = 0; i < n.count(); i++) if (!seen[i]) { cout << (any ? ", " : "") << n.names[i]; any = true; }
            cout << (any ? "\n" : "(none)\n");
        }
    }
}
void equipmentMenu(Dispatcher& d) {
    while (true) {
        cout << "\n[Equipment] 1 Show ambulance equipment  2 Add item  3 Optimize loadout (Knapsack)  0 Back\n";
        int c = readInt("Choice: ", 0, 3);
        if (c == 0) return;
        d.printAmbulances();
        Ambulance* a = d.findAmbulance(readInt("Ambulance id: ", 1, 100000));
        if (!a) { cout << "  Not found.\n"; continue; }
        if (c == 1) {
            for (int i = 0; i < (int)a->pool.size(); i++) {
                bool loaded = find(a->loadout.begin(), a->loadout.end(), i) != a->loadout.end();
                cout << "   [" << (loaded ? "X" : " ") << "] #" << setw(2) << a->pool[i].id << " " << left << setw(22) << a->pool[i].name
                     << right << setw(3) << a->pool[i].weight << " kg  utility " << a->pool[i].utility << "\n";
            }
            if (a->pool.empty()) cout << "   (empty pool)\n";
        } else if (c == 2) {
            Equipment e;
            e.id = readInt("Item id (must be unique in the whole system): ", 1, 100000000);
            if (d.equipIndex.get(e.id) >= 0) { cout << "  Error: equipment id " << e.id << " is already used.\n"; continue; }
            e.name = readString("Item name: ");
            e.weight = readInt("Weight (kg): ", 1, 1000);
            e.utility = readInt("Utility score (simulation value): ", 0, 100000);
            if (d.addEquipment(a->id, e)) cout << "  Added. Run the optimizer to refresh the loadout.\n";
        } else {
            d.optimizeLoadout(*a, true, readInt("Show the DP table? (1 = yes, 0 = no): ", 0, 1) == 1);
        }
    }
}
void analysisMenu(Dispatcher& d) {
    while (true) {
        cout << "\n[Analysis] 1 Sort requests  2 k-th most urgent request  3 Median response time\n"
             << "           4 Ambulance performance  0 Back\n";
        int c = readInt("Choice: ", 0, 4);
        if (c == 0) return;
        if (c == 1) {
            int crit = readInt("Sort by 1 = priority, 2 = report time, 3 = estimated response: ", 1, 3);
            d.sortReport(crit, readInt("Algorithm 1 = Merge Sort, 2 = Randomized QuickSort: ", 1, 2) == 1);
        } else if (c == 2) d.kthPriorityReport(readInt("k: ", 1, 100000));
        else if (c == 3) d.medianReport();
        else d.performanceReport();
    }
}

void runDemo() {
    Dispatcher d;
    d.loadSampleData();
    RoadNetwork& n = d.net;
    int tanta = n.find("Tanta"), damietta = n.find("Damietta"), mansoura = n.find("Mansoura");

    header("1. Sample data");
    n.print();
    cout << "\n"; d.printAmbulances();
    cout << "\n"; d.printRequests();

    header("2. Graph algorithms: BFS, Dijkstra, DFS");
    Paths p = n.dijkstra(tanta);
    for (int target : {damietta, mansoura}) {
        vector<int> bfs = n.bfsPath(tanta, target);
        cout << "  BFS      Tanta -> " << n.names[target] << " (" << bfs.size() - 1 << " roads, " << n.routeMinutes(bfs) << " min): "
             << n.routeText(bfs) << "\n";
        cout << "  Dijkstra Tanta -> " << n.names[target] << " (" << p.dist[target] << " min): "
             << n.routeText(RoadNetwork::path(p, target)) << "\n";
    }
    vector<bool> seen(n.count(), false);
    vector<int> order;
    n.dfs(tanta, seen, order);
    cout << "  DFS from Tanta reaches " << order.size() << " of " << n.count() << " areas; unreachable: ";
    for (int i = 0; i < n.count(); i++) if (!seen[i]) cout << n.names[i] << " ";
    cout << "\n";

    header("3. Sorting and Quickselect (before dispatch)");
    d.sortReport(1, true);
    d.sortReport(1, false);
    d.kthPriorityReport(3);

    header("4. Greedy dispatch, round 1");
    d.dispatchPending();
    header("5. Complete assigned requests, then round 2");
    for (int id = 1; id <= 7; id++) if (d.findRequest(id)->status == 1) d.completeRequest(id);
    d.dispatchPending();
    for (int id = 1; id <= 7; id++) if (d.findRequest(id)->status == 1) d.completeRequest(id);
    cout << "\n"; d.printRequests();
    cout << "\n"; d.medianReport();
    d.sortReport(3, true);
    d.performanceReport();

    header("6. Knapsack for ambulance 105 (with DP table)");
    d.optimizeLoadout(*d.findAmbulance(105), true, true);

    header("7. Benchmark");
    runBenchmark();
    cout << "\nDemo finished.\n";
}

void runMenu(Dispatcher& d) {
    while (true) {
        cout << "\n" << string(58, '=') << "\n SMART EMERGENCY DISPATCH SYSTEM   (clock t=" << d.simTime << " min)\n" << string(58, '=') << "\n"
             << " 1 Ambulances         2 Hospitals          3 Road network\n"
             << " 4 Register emergency 5 Dispatch pending   6 Complete a request\n"
             << " 7 Show requests      8 Request details    9 Equipment / Knapsack\n"
             << "10 Analysis          11 Sort benchmark     12 Run full demo\n"
             << " 0 Exit\n";
        int c = readInt("Choice: ", 0, 12);
        if (c == 0) { cout << "Goodbye.\n"; return; }
        if (c == 1) ambulanceMenu(d);
        else if (c == 2) hospitalMenu(d);
        else if (c == 3) roadMenu(d);
        else if (c == 4) {
            d.printHospitals();
            int loc = d.chooseArea("Incident location id: ");
            int t = readInt("Report time (minutes): ", 0, 1000000);
            int pr = readInt("Priority (1 minor ... 5 critical): ", 1, 5);
            d.registerRequest(loc, t, pr, readInt("Hospital id: ", 1, 100000));
        } else if (c == 5) d.dispatchPending();
        else if (c == 6) { d.printRequests(); d.completeRequest(readInt("Request id to complete: ", 1, 100000)); }
        else if (c == 7) d.printRequests();
        else if (c == 8) d.printRequestDetail(readInt("Request id: ", 1, 100000));
        else if (c == 9) equipmentMenu(d);
        else if (c == 10) analysisMenu(d);
        else if (c == 11) runBenchmark();
        else runDemo();
    }
}

int main(int argc, char** argv) {
    try {
        if (argc > 1 && string(argv[1]) == "--demo") { runDemo(); return 0; }
        Dispatcher d;
        d.loadSampleData();
        runMenu(d);
    } catch (const runtime_error&) {
        cout << "\nInput closed. Exiting.\n";
    }
    return 0;
}