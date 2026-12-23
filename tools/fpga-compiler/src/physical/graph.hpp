#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <limits>
#include <map>
#include <numeric>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

namespace physical {
using std::string;
using std::vector;
using std::to_string;
using std::runtime_error;
using Id=uint32_t;
constexpr Id none=~Id(0);
struct Point {
    int x=0,y=0;
    int distance(Point b) const {return std::abs(x-b.x)+2*std::abs(y-b.y);}
};
struct Edge {Id src,feature;};
struct Graph {
    vector<Point> pos;
    vector<Id> start;
    vector<Edge> arcs;
};
struct Tree {
    Id root;
    vector<Id> sinks;
    struct Step {Id dst,arc;};
    vector<Step> path;
};
void route(const Graph&,vector<Tree>&);
struct Cell {
    Id id;
    uint64_t truth;
    vector<Id> inputs;
    bool ff=false;
};
struct Site {Point pos; Id tile,slot;};
struct Circuit {
    vector<Cell> cells;
    std::map<Id,Point> fixed;
    vector<std::pair<Id,Point>> targets;
};
vector<Site> place(const Circuit&,vector<Site>);
}
