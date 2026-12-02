// src/memory/context_builder.cpp — YOU IMPLEMENT. Spec §4.4.

#include "memory/context_builder.h"
#include "util/min_heap.h"

#include <algorithm>
#include <utility>

ContextPlan select_context(const std::vector<ContextItem>& items,
                           std::size_t budget, std::size_t keep_recent) {
    // TODO: total the tokens; if they fit, keep everything. Otherwise push
    // every unprotected item onto a MinHeap keyed on (drop_rank(role), index)
    // and pop/drop until the total fits or the heap is empty.
    //
    // Clues:
    //  * Heap entries:  MinHeap<std::pair<int, std::size_t>> heap;
    //    std::pair compares .first, then .second, which is exactly
    //    "lowest rank first, then oldest first".
    //  * "The last keep_recent items" start at index items.size() - keep_recent,
    //    but these are unsigned: if keep_recent > items.size() that
    //    subtraction wraps around to a huge number. Handle that case first.
    //  * A vector<bool> keep(items.size(), true) makes the final pass easy:
    //    collect the indices still marked true, in ascending order.
    //  * total_tokens is the sum of the KEPT items; over_budget is
    //    total_tokens > budget.
    ContextPlan Plan;
    for (const auto& item : items) {
        Plan.total_tokens += item.tokens;
    }

    std::vector<bool> dropped(items.size(), false);
    if (Plan.total_tokens > budget) {
        MinHeap<std::pair<int, std::size_t>> persons;
        const auto recent_begin = items.size() - std::min(keep_recent,  items.size());

        for (std::size_t i = 0; i < recent_begin; ++i) {
            const auto&  item =  items[i];
            if (!item.pinned &&  item.role != Role::System) {
                persons.push(std::make_pair(drop_rank(item.role),  i));
            }
        }

        while (Plan.total_tokens >   budget &&  !persons.empty()) {
            const auto i = persons.top().second;
            persons.pop();
            dropped[i] =  true;
            Plan.total_tokens -= items[i].tokens;
        }
    }
    for (std::size_t i = 0; i < items.size(); ++i) {
        if (!dropped[i]) {
            Plan.keep.push_back(i);
        }
    }
    Plan.over_budget = Plan.total_tokens >  budget;
    return Plan;
}

