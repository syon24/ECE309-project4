// src/skills/dep_graph.cpp — YOU IMPLEMENT. Spec §6.2.

#include "skills/dep_graph.h"
#include <algorithm>
#include <unordered_set>

namespace{
using Adjacency = std::unordered_map<std::string, std::vector<std::string>>;
enum Color { White, Gray, Black };

bool dfs(const Adjacency& reqs_of, const std::string& node,
         std::unordered_map<std::string, Color>& color,
         std::vector<std::string>& path, std::vector<std::string>* out,
         std::string* error) {
    color[node] = Gray;
    path.push_back(node);

    for (const std::string& next : reqs_of.at(node)) {
        if (reqs_of.count(next) == 0) {
            *error = "missing: " + next + " (required by " + node + ")";
            return false;
        }

        switch (color[next]) {
            case White:
                
                if (!dfs(reqs_of, next, color, path, out, error)) {
                    return false;
                }
                break;

            case Gray: {
                std::string cycle = "cycle: ";
                auto first = std::find(path.begin(), path.end(), next);
                for (auto it = first; it != path.end(); ++it) {
                    cycle += *it + " -> ";
                }
                *error = cycle + next;
                return false;
            }

            case Black:
                break;
        }
    }

    path.pop_back();
    color[node] = Black;
    out->push_back(node);
    return true;
}
}
bool DepGraph::add_node(const std::string& name) {
    // TODO
    if(requires_.find(name) != requires_.end()) {
        return false;
    }
    else{
        requires_[name];
        return true;
    }
}

bool DepGraph::add_edge(const std::string& from, const std::string& to) {
    // TODO
    auto it = requires_.find(from);
    if (it == requires_.end()) {
        return false;
    }

    std::vector<std::string>& reqs = it->second;
    if (std::find(reqs.begin(), reqs.end(), to) != reqs.end()) {
        return false;
    } else {
        reqs.push_back(to);
        required_by_[to].push_back(from);
        return true;
    }
}

bool DepGraph::has_node(const std::string& name) const {
    // TODO
     if (requires_.find(name) != requires_.end()) {
         return true;
    } 
    else {
        return false;
    }
}

std::size_t DepGraph::node_count() const noexcept {
    // TODO
    return requires_.size();
}

const std::vector<std::string>& DepGraph::requirements(const std::string& name) const {
    // TODO: return the stored list; for an unknown name return a reference
    // to an empty vector that outlives the call (e.g. a function-local
    // static const).
    static const std::vector<std::string> kNone;
    auto it = requires_.find(name);
    if( it == requires_.end()) {
        return kNone;
    }
    else{
        return it->second;
    }
}

bool DepGraph::order_from(const std::string& root, std::vector<std::string>* out,
                          std::string* error) const {
    // TODO: DFS with three colors (white / gray = on the current path /
    // black = finished). Spec §6.2 gives the exact error strings, and
    // Appendix D traces the diamond.
    // Clues:
    //  * Keep a vector<string> path of the gray nodes: push_back when a node
    //    turns gray, pop_back when it turns black. When an edge reaches a
    //    gray node x, the cycle is the part of path from x to the end, then
    //    x again. Check yourself with a>b, a>c, c>a: the answer is
    //    "cycle: a -> c -> a" (b is already finished and must not appear).
    //  * Append a node to *out when it turns BLACK (after its requirements),
    //    never when it turns gray.
    //  * Order of checks for each edge: missing node, then gray (cycle),
    //    then white (visit). Black: skip, that is not a cycle.
    //  * Separators are exactly " -> " (space, dash, greater-than, space).
    if(!has_node(root)){
        *error = "unknown: " + root;
        return false;
    }
    out->clear();
    std::unordered_map<std::string,Color> color;
    std::vector<std::string> path;
    if(dfs(requires_, root, color, path, out, error)){
        return true;
    }
    else{
        return false;
    }
}

std::vector<std::string> DepGraph::dependents(const std::string& name) const {
    // TODO: BFS over the reversed edges.
    // Clues:
    //  * Mark `name` itself as seen before you start, so a cycle can't add
    //    it to the result.
    //  * The order is by (distance, name). Easiest: sort each BFS level
    //    alphabetically before appending it. Sorting the whole result by
    //    name alone loses the nearest-first order.
    //  * std::queue<std::pair<std::string, int>> (node, distance) works, or
    //    process one level (a vector) at a time.
    std::vector<std::string> finalvalue;
    std::unordered_set<std::string> seen{name};
    std::vector<std::string> current{name};

    while (!current.empty()) {
        std::vector<std::string> next;
        for (const auto& node : current) {
            auto it = required_by_.find(node);
            if (it == required_by_.end()) {
                continue;
            } 
            
            else {
                for (const auto& dependent : it->second) {
                    if (seen.insert(dependent).second) {
                        next.push_back(dependent);
                    } 
                    
                    else {
                        continue;
                    }
                }
            }
        }

        if (next.empty()) {
            break;
        } 
        
        else {
            std::sort(next.begin(), next.end());
            finalvalue.insert(finalvalue.end(), next.begin(), next.end());
            current.swap(next);
        }
    }
    return finalvalue;
}
