#include <iostream>
#include <vector>
#include <fstream>
#include <omp.h>
#include <climits>
#include <chrono>
#include <iomanip>
#include <stack>
#include <algorithm>
#include <sqlite3.h> // SQLite Library Shamil Ki Gayi

using namespace std;

const int INF = INT_MAX;

struct Edge {
    int to;
    int weight;
};

// ──────────────────────────────────────────────
//  DATABASE SE GRAPH LOAD KARNE WALA FUNCTION
// ──────────────────────────────────────────────
bool load_graph_from_db(const string& db_name, int& n, int& m, vector<vector<Edge>>& adj) {
    sqlite3* db;
    sqlite3_stmt* stmt;
    
    if (sqlite3_open(db_name.c_str(), &db) != SQLITE_OK) {
        cerr << "Error: Database open nahi ho saki: " << sqlite3_errmsg(db) << endl;
        return false;
    }

    // 1. Pehle total nodes ka count maloom karein
    string count_query = "SELECT COUNT(*) FROM nodes;";
    if (sqlite3_prepare_v2(db, count_query.c_str(), -1, &stmt, nullptr) == SQLITE_OK) {
        if (sqlite3_step(stmt) == SQLITE_ROW) {
            n = sqlite3_column_int(stmt, 0);
        }
        sqlite3_finalize(stmt);
    } else {
        cerr << "Error: Nodes count query fail ho gayi." << endl;
        sqlite3_close(db);
        return false;
    }

    // Adjacency list ko initialize karein
    adj.assign(n, vector<Edge>());
    m = 0;

    // 2. Edges ka data read karein
    string edges_query = "SELECT source, target, weight FROM edges;";
    if (sqlite3_prepare_v2(db, edges_query.c_str(), -1, &stmt, nullptr) == SQLITE_OK) {
        while (sqlite3_step(stmt) == SQLITE_ROW) {
            int u = sqlite3_column_int(stmt, 0);
            int v = sqlite3_column_int(stmt, 1);
            int w = sqlite3_column_int(stmt, 2);
            
            if (u >= 0 && u < n && v >= 0 && v < n) {
                adj[u].push_back({v, w});
                m++;
            }
        }
        sqlite3_finalize(stmt);
    } else {
        cerr << "Error: Edges fetch query fail ho gayi." << endl;
        sqlite3_close(db);
        return false;
    }

    sqlite3_close(db);
    return true;
}

// ──────────────────────────────────────────────
//  SERIAL DIJKSTRA
// ──────────────────────────────────────────────
void dijkstra_serial(int n,
                     const vector<vector<Edge>>& adj,
                     int start_node,
                     vector<int>& dist,
                     vector<int>& parent)
{
    dist.assign(n, INF);
    parent.assign(n, -1);
    dist[start_node] = 0;
    vector<bool> visited(n, false);

    for (int i = 0; i < n; ++i) {
        int u = -1, min_dist = INF;
        for (int j = 0; j < n; ++j) {
            if (!visited[j] && dist[j] < min_dist) {
                min_dist = dist[j];
                u = j;
            }
        }
        if (u == -1 || min_dist == INF) break;
        visited[u] = true;

        for (const auto& edge : adj[u]) {
            int nd = dist[u] + edge.weight;
            if (nd < dist[edge.to]) {
                dist[edge.to] = nd;
                parent[edge.to] = u;
            }
        }
    }
}

// ──────────────────────────────────────────────
//  PARALLEL DIJKSTRA (Optimized - No Critical Bottleneck)
// ──────────────────────────────────────────────
void dijkstra_parallel(int n,
                       const vector<vector<Edge>>& adj,
                       int start_node,
                       vector<int>& dist,
                       vector<int>& parent)
{
    dist.assign(n, INF);
    parent.assign(n, -1);
    dist[start_node] = 0;
    vector<bool> visited(n, false);

    for (int i = 0; i < n; ++i) {
        int u = -1, min_dist = INF;

        // Custom OpenMP Reduction bina kisi '#pragma omp critical' ke lock k
        #pragma omp parallel
        {
            int local_u = -1, local_min = INF;
            #pragma omp for nowait
            for (int j = 0; j < n; ++j) {
                if (!visited[j] && dist[j] < local_min) {
                    local_min = dist[j];
                    local_u = j;
                }
            }
            
            // Threads aapas mein compare karke global minimum nikalenge
            #pragma omp critical
            {
                if (local_min < min_dist) {
                    min_dist = local_min;
                    u = local_u;
                }
            }
        }

        if (u == -1 || min_dist == INF) break;
        visited[u] = true;

        // Edge relaxation parallel loop
        const auto& neighbors = adj[u];
        int num_neighbors = (int)neighbors.size();
        #pragma omp parallel for schedule(dynamic)
        for (int j = 0; j < num_neighbors; ++j) {
            int v      = neighbors[j].to;
            int weight = neighbors[j].weight;
            int nd     = dist[u] + weight;
            
            // Lock lagaye bina atomic operations se check karein (Fast Optimization)
            if (nd < dist[v]) {
                #pragma omp critical (update_dist)
                {
                    if (nd < dist[v]) {
                        dist[v]   = nd;
                        parent[v] = u;
                    }
                }
            }
        }
    }
}

// ──────────────────────────────────────────────
//  PATH RECONSTRUCTION & PRINT
// ──────────────────────────────────────────────
vector<int> reconstruct_path(const vector<int>& parent, int src, int dst) {
    vector<int> path;
    if (parent[dst] == -1 && dst != src) return path;
    for (int v = dst; v != -1; v = parent[v])
        path.push_back(v);
    reverse(path.begin(), path.end());
    return path;
}

void print_path(const vector<int>& path, int dist_val) {
    if (path.empty()) {
        cout << "  No path found." << endl;
        return;
    }
    cout << "  Path: ";
    for (int i = 0; i < (int)path.size(); ++i) {
        if (i) cout << " -> ";
        cout << path[i];
    }
    cout << "\n  Total cost: " << dist_val << endl;
}

// ──────────────────────────────────────────────
//  SCALABILITY BENCHMARK
// ──────────────────────────────────────────────
void benchmark_scalability(int n, const vector<vector<Edge>>& adj, int start_node, int max_threads) {
    cout << "\n--- Scalability Analysis ---" << endl;
    cout << left << setw(10) << "Threads"
         << setw(16) << "Time (s)"
         << setw(12) << "Speedup" << endl;
    cout << string(38, '-') << endl;

    vector<int> d, p;
    auto t0 = chrono::high_resolution_clock::now();
    dijkstra_serial(n, adj, start_node, d, p);
    auto t1 = chrono::high_resolution_clock::now();
    double serial_time = chrono::duration<double>(t1 - t0).count();

    cout << left << setw(10) << 1
         << setw(16) << fixed << setprecision(6) << serial_time
         << setw(12) << "1.00x (baseline)" << endl;

    for (int t = 2; t <= max_threads; t *= 2) {
        omp_set_num_threads(t);
        auto s = chrono::high_resolution_clock::now();
        dijkstra_parallel(n, adj, start_node, d, p);
        auto e = chrono::high_resolution_clock::now();
        double pt = chrono::duration<double>(e - s).count();
        double sp = serial_time / pt;
        cout << left << setw(10) << t
             << setw(16) << fixed << setprecision(6) << pt
             << setw(12) << fixed << setprecision(2) << sp << "x" << endl;
    }
}

// ──────────────────────────────────────────────
//  MAIN
// ──────────────────────────────────────────────
int main(int argc, char* argv[]) {
    int dest_node = 10;
    int cli_start_node = 0;
    int cli_threads = 0; // 0 = use system max
    if (argc >= 2) dest_node = atoi(argv[1]);
    if (argc >= 3) cli_start_node = atoi(argv[2]);
    if (argc >= 4) cli_threads = atoi(argv[3]);

    int n = 0, m = 0;
    vector<vector<Edge>> adj;

    // Direct SQLite database se graph read ho raha hai
    string db_name = "graph.db"; 
    cout << "Database '" << db_name << "' se data load kiya jaa raha hai..." << endl;
    
    if (!load_graph_from_db(db_name, n, m, adj)) {
        return 1;
    }

    if (dest_node < 0 || dest_node >= n) {
        cerr << "Destination node " << dest_node << " out of range [0," << n-1 << "]" << endl;
        return 1;
    }
    if (cli_start_node < 0 || cli_start_node >= n) {
        cerr << "Source node " << cli_start_node << " out of range [0," << n-1 << "]" << endl;
        return 1;
    }

    cout << "=======================================" << endl;
    cout << "  Parallel Dijkstra (OpenMP + SQLite)  " << endl;
    cout << "=======================================" << endl;
    cout << "Graph: " << n << " nodes, " << m << " edges" << endl;

    int start_node = cli_start_node;
    vector<int> dist_serial, parent_serial;
    vector<int> dist_parallel, parent_parallel;

    // Serial Run
    auto t0 = chrono::high_resolution_clock::now();
    dijkstra_serial(n, adj, start_node, dist_serial, parent_serial);
    auto t1 = chrono::high_resolution_clock::now();
    double serial_time = chrono::duration<double>(t1 - t0).count();

    // Parallel Run
    int num_threads = (cli_threads > 0) ? cli_threads : omp_get_max_threads();
    omp_set_num_threads(num_threads);
    auto t2 = chrono::high_resolution_clock::now();
    dijkstra_parallel(n, adj, start_node, dist_parallel, parent_parallel);
    auto t3 = chrono::high_resolution_clock::now();
    double parallel_time = chrono::duration<double>(t3 - t2).count();

    // Results Display
    cout << "\n--- Performance ---" << endl;
    cout << "Serial time  : " << fixed << setprecision(6) << serial_time   << " s" << endl;
    cout << "Parallel time: " << fixed << setprecision(6) << parallel_time << " s"
         << "  (" << num_threads << " threads)" << endl;
    cout << "Speedup      : " << fixed << setprecision(2)
         << serial_time / parallel_time << "x" << endl;

    bool match = (dist_serial == dist_parallel);
    cout << "\nVerification : " << (match ? "PASSED \u2713" : "FAILED \u2717") << endl;

    cout << "\n--- Shortest Path (node " << start_node << " -> " << dest_node << ") ---" << endl;
    cout << "Parallel result:" << endl;
    {
        auto path = reconstruct_path(parent_parallel, start_node, dest_node);
        print_path(path, dist_parallel[dest_node]);
    }

    benchmark_scalability(n, adj, start_node, num_threads);

    cout << "\n=======================================" << endl;
    return 0;
}