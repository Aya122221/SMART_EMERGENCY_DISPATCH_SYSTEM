# Smart Emergency Response & Ambulance Dispatch Optimization System

A C++17 console-based simulation of an emergency response system. It models a road network, hospitals, ambulances, medical equipment, and emergency requests. The system demonstrates how data structures and algorithms can support ambulance dispatching, route planning, equipment selection, and performance analysis.

> **Note:** This is an academic simulation. It does not connect to real ambulances, hospitals, GPS services, traffic data, or emergency-service networks. Its travel times, locations, equipment utility scores, and sample records are illustrative.

## Features

- **Emergency request management:** Register requests with an incident location, report time, priority, and destination hospital. Track each request as Pending, Assigned, or Completed.
- **Priority-based dispatching:** Process the most urgent pending requests first. For each request, choose the nearest available ambulance using the calculated travel time.
- **Road network management:** Add areas and roads, including one-way and two-way roads, and display the network.
- **Route planning:** Find the fastest route, the route with the fewest roads, and all areas reachable from a selected starting area.
- **Ambulance and hospital management:** Add and list ambulances and hospitals, update ambulance locations and availability, and inspect request details.
- **Equipment optimization:** Add equipment to ambulances and select a high-utility loadout without exceeding the ambulance's carrying capacity.
- **Reports and analysis:** Sort requests, find the k-th most urgent request, calculate the median actual response time, and review ambulance performance.
- **Sorting benchmark:** Compare Merge Sort and Randomized QuickSort using random, already-sorted, and duplicate-heavy input data.
- **Demonstration mode:** Run a predefined scenario that exercises the system's main algorithms and features.

## Algorithms and Data Structures

| Algorithm / Data structure | Purpose in the project |
|---|---|
| Hash Table (separate chaining) | Find ambulances, hospitals, requests, and equipment by ID. |
| Binary Min Heap | Manage pending requests and support Dijkstra's algorithm. |
| Dijkstra's algorithm | Find minimum-travel-time routes using non-negative road weights. |
| Breadth-First Search (BFS) | Find a route with the fewest roads, without considering road travel times. |
| Depth-First Search (DFS) | Visit and report areas reachable from a starting area. |
| 0/1 Knapsack (Dynamic Programming) | Choose equipment items that maximize total utility within a weight limit. |
| Merge Sort | Sort request records in stable `O(n log n)` time. |
| Randomized 3-way QuickSort | Sort request records using randomized pivots. |
| Quickselect | Find an element by its order without fully sorting the collection. |
| Greedy dispatching | Handle requests by priority and assign the closest available ambulance. |

## Requirements

- A C++ compiler that supports **C++17** (for example, GCC or MinGW-w64).
- A terminal or command prompt.

## Build

Save the C++ source code as `main.cpp` in your project folder, then compile it.

### Linux / macOS

```bash
g++ -std=c++17 -O2 -Wall -Wextra -pedantic main.cpp -o emergency_dispatch
```

Run the program:

```bash
./emergency_dispatch
```

### Windows (MinGW-w64 / GCC)

Open PowerShell or Command Prompt in the project folder and run:

```powershell
g++ -std=c++17 -O2 -Wall -Wextra -pedantic main.cpp -o emergency_dispatch.exe
```

Run the interactive program:

```powershell
.\emergency_dispatch.exe
```

If your source file has a different name, replace `main.cpp` in the compile command with that filename. Make sure the compiler's `bin` directory is available in your system `PATH` if the `g++` command is not recognized.

## Run the Demonstration

The program includes a predefined scenario that demonstrates the system without requiring menu input.

### Linux / macOS

```bash
./emergency_dispatch --demo
```

### Windows

```powershell
.\emergency_dispatch.exe --demo
```

The demonstration loads sample areas, roads, hospitals, ambulances, equipment, and emergency requests. It then shows graph algorithms, request sorting and selection, dispatching, request completion, equipment optimization, response-time analysis, and the sorting benchmark.

## Interactive Menu

When started without `--demo`, the program loads the sample data and displays the main menu.

| Option | Action |
|---:|---|
| 1 | Manage ambulances: list, add, or update location/status. |
| 2 | Manage hospitals: list or add. |
| 3 | Manage the road network: show it, add an area or road, calculate a fastest route, find a fewest-roads route, or explore reachable areas. |
| 4 | Register a new emergency request. |
| 5 | Dispatch pending requests. |
| 6 | Complete an assigned request. |
| 7 | Display all requests. |
| 8 | Display details and routes for a request. |
| 9 | Manage ambulance equipment and optimize its loadout using Knapsack. |
| 10 | Open analysis reports: sort requests, find the k-th most urgent request, calculate median response time, or view ambulance performance. |
| 11 | Run the Merge Sort vs. Randomized QuickSort benchmark. |
| 12 | Run the full demonstration. |
| 0 | Exit the program. |

Follow the prompts and enter the requested IDs or values. The program validates most user inputs and reports invalid entries.

## How Dispatching Works

1. A new request is registered with a location, report time, priority (1 = Minor through 5 = Critical), and a destination hospital.
2. Pending requests are stored in a priority queue. Higher-priority requests are processed first; earlier report times break priority ties.
3. The system checks available ambulances and uses Dijkstra's algorithm to calculate each ambulance's travel time to the incident.
4. The closest reachable available ambulance is assigned to the request. If no ambulance or a required route is available, the request remains pending.
5. When the request is marked complete, the system calculates its actual response time, advances the simulation clock, releases the ambulance, and places it at the destination hospital.

## Equipment Optimization

Each equipment item has an ID, name, weight, and utility score. The Knapsack algorithm selects a combination of items that maximizes total utility without exceeding the ambulance's capacity. The utility score is an illustrative value used by the simulation; it is **not** a clinical assessment of medical equipment.

## Sample Data and Simulation Limitations

- Sample areas, roads, hospitals, ambulances, equipment, and requests are loaded by `loadSampleData()` whenever the program starts.
- Changes made through the interactive menus exist only while the program is running. The current implementation does not save data to a file or database.
- Road weights represent travel time in minutes. Roads can be one-way or two-way, and Dijkstra's algorithm assumes non-negative weights.
- BFS minimizes the number of roads, not total travel time. Dijkstra minimizes total travel time.
- The simulation does not model live traffic, ambulance driving time after dispatch in real time, medical treatment, or actual hospital capacity.

## Main Code Components

| Component | Responsibility |
|---|---|
| `HashTable` | ID-to-index lookup using separate chaining. |
| `MinHeap` | Priority queue implementation used by request handling and Dijkstra. |
| `RoadNetwork` | Stores areas and roads and implements BFS, DFS, and Dijkstra. |
| `knapsack()` | Optimizes the equipment loadout using Dynamic Programming. |
| `Dispatcher` | Manages ambulances, hospitals, equipment, requests, and dispatching. |
| Sorting and selection functions | Implement Merge Sort, Randomized QuickSort, and Quickselect. |
| `runBenchmark()` | Measures and validates the sorting algorithms on generated datasets. |
| `runMenu()` / `runDemo()` | Provide interactive operation and a predefined demonstration. |

## Possible Future Improvements

- Save and load system data using files or a database.
- Integrate real map, GPS, and traffic services.
- Add authentication and role-based access for dispatchers and administrators.
- Model ambulance availability and trip progress in more detail.
- Add automated tests for data structures, algorithms, and dispatch scenarios.

## License

No license is specified in this project. Add a `LICENSE` file before distributing or reusing the code if you intend to apply a particular open-source license.
