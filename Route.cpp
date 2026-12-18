#include "API.h"
#include "structures/MinHeap.hpp"
#include <algorithm>
#include <climits>
#include <list>

using namespace std;

// 一条有向边对应某条线路、某个方向上的一个相邻区间。
struct Edge {
    int edgeId;
    int to;
    int lineId;
    int direction;
    int travelTime;
    int fromIndex;  // 出发站在本方向停靠表中的下标，用来区分重复经过同一站的情况
};

struct Graph {
    vector<Edge> edges;
    vector<list<int>> adj;  // adj[站点编号] 是该站所有出边编号组成的链表

    explicit Graph(const Database& db) {
        edges.push_back({});           // 0 号留给尚未上车的起点
        adj.resize(db.nextStationId);  // 删除过站点后，编号可能不连续
        for (int id : db.lines.keys()) {
            const Line& line = *db.lines.find(id);
            if (!line.isOpen) continue;
            for (int d = 0; d < 2; ++d) {
                const auto& stops = line.stops[d];
                for (int i = 0; i + 1 < stops.size(); ++i) {
                    int edgeId = static_cast<int>(edges.size());
                    const LineStop& next = stops[i + 1];
                    edges.push_back({edgeId, next.stationId, id, d, next.travelTime, i});
                    adj[stops[i].stationId].push_back(edgeId);
                }
            }
        }
    }
};

bool LineAPI::isSameRide(const Edge& prev, const Edge& next) const {
    if (prev.edgeId == 0) return false;
    if (prev.lineId != next.lineId || prev.direction != next.direction) return false;
    if (prev.fromIndex + 1 == next.fromIndex) return true;

    // 环线 A → B → C → A 到末站后可接着乘坐 A → B。
    const Line& line = *getLine(prev.lineId);
    return line.isLoop(prev.direction) && next.fromIndex == 0 &&
           prev.fromIndex + 2 == line.stops[prev.direction].size();
}

int LineAPI::getWeight(const Edge& prev, const Edge& next, Strategy strategy) const {
    switch (strategy) {
        case Strategy::MinStops:
            return db.stations.find(next.to)->isOpen ? 1 : 0;
        case Strategy::MinTime:
            return next.travelTime;
        case Strategy::MinTransfers:
            // 首次上车付票价，但不算换乘。
            return prev.edgeId == 0 || isSameRide(prev, next) ? 0 : 1;
        case Strategy::MinFare:
            return isSameRide(prev, next) ? 0 : getLine(next.lineId)->fare;
    }
    return 0;
}

struct HeapNode {
    int edgeId;
    int cost;

    bool operator<(const HeapNode& other) const {
        return cost < other.cost;
    }
};

int LineAPI::dijkstra(const Graph& graph, int start, int target, Strategy strategy,
                      vector<int>& path) const {
    // 两辆车到达同一站，下一段的换乘代价可能不同。因此用到达边编号区分状态。
    int n = static_cast<int>(graph.edges.size());
    vector<int> dist(n, INT_MAX);
    vector<int> previous(n, -1);
    vector<bool> visited(n, false);
    MinHeap<HeapNode> heap;

    Edge startEdge{};
    startEdge.to = start;
    dist[0] = 0;
    heap.push({0, 0});

    while (!heap.empty()) {
        int u = heap.top().edgeId;
        heap.pop();
        // 同一状态可能多次入堆，第一次以最小代价出堆时才确定最短距离。
        if (visited[u]) continue;
        visited[u] = true;

        const Edge& prev = (u == 0) ? startEdge : graph.edges[u];
        if (prev.to == target) {
            // 前驱链从终点指向起点，翻转后得到乘车顺序。0 号虚拟边不入路径。
            for (int p = u; p != 0; p = previous[p])
                path.push_back(p);
            reverse(path.begin(), path.end());
            return dist[u];
        }

        bool open = db.stations.find(prev.to)->isOpen;
        for (int v : graph.adj[prev.to]) {
            if (visited[v]) continue;
            const Edge& next = graph.edges[v];
            // 站点维修时只能随原车继续通过，不能在这里换车。
            if (!open && !isSameRide(prev, next)) continue;

            // 松弛操作：经 u 到达 v 更便宜时，同时更新最短距离和前驱。
            int weight = getWeight(prev, next, strategy);
            if (dist[u] > INT_MAX - weight) continue;
            int newDist = dist[u] + weight;
            if (newDist < dist[v]) {
                dist[v] = newDist;
                previous[v] = u;
                heap.push({v, dist[v]});
            }
        }
    }
    return -1;
}

void LineAPI::mergePath(const Graph& graph, int start, const vector<int>& path,
                        Route& route) const {
    route.stationIds.push_back(start);
    for (size_t i = 0; i < path.size(); ++i) {
        const Edge& edge = graph.edges[path[i]];
        if (i == 0 || !isSameRide(graph.edges[path[i - 1]], edge)) {
            // 上一段的下车站就是这一段的上车站。仅在新上车时计一次票价。
            int from = route.stationIds.back();
            route.segments.push_back({edge.lineId, edge.direction, from, edge.to});
            route.fare += getLine(edge.lineId)->fare;
        }
        RideSegment& ride = route.segments.back();
        ride.to = edge.to;
        ride.travelTime += edge.travelTime;
        if (db.stations.find(edge.to)->isOpen) ++ride.stopCount;
        route.stationIds.push_back(edge.to);
    }

    for (const RideSegment& ride : route.segments) {
        route.stopCount += ride.stopCount;
        route.travelTime += ride.travelTime;
    }
    if (!route.segments.empty())
        route.transfers = static_cast<int>(route.segments.size()) - 1;
}

Route LineAPI::findRoute(int start, int target, Strategy strategy) const {
    Route route;
    const Station* from = db.stations.find(start);
    const Station* to = db.stations.find(target);
    if (!from || !to || !from->isOpen || !to->isOpen) return route;

    // 一次查询只建一次图。边编号只在这张图中有效，对外返回站点编号和乘车段。
    Graph graph(db);
    vector<int> path;
    route.cost = dijkstra(graph, start, target, strategy, path);
    if (route.cost >= 0) mergePath(graph, start, path, route);
    return route;
}
