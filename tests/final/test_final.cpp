// tests/final/test_final.cpp — YOUR TEST SUITE (spec §8).
//
// You need at least 20 tests. The 8 examples below are given and count:
//   Memory  (4): heap, lru, bst, ctx
//   Policy  (2): pol x2
//   Skills  (2): graph, index
// Write at least 12 more of your own, covering the list in spec §8.
// Name tests <area>_<what> with the areas heap, lru, bst, ctx, pol, graph,
// index, so the summary groups them.
//
//   ./build/test_final              run everything
//   ./build/test_final lru_         only tests whose names start with lru_
//   ./build/test_final =lru_evicts_least_recently_used    one test, exactly
//   ./build/test_final --list       list test names
//
// If a sanitizer error (ASan/UBSan) aborts the run, the tests after it do
// not run: rerun the failing test alone with =its_name and read the FIRST
// stack frame that is in your own file.
//
// CHECK_EQ(a, b) prints both values when it fails (vectors too), so prefer
// it over CHECK(a == b).
//
// Helpers you can use (tests/test_helpers.h): TempDir, write_text,
// write_skill, FixedPolicy, ScriptedConfirmer, LinesInput, StringOutput,
// parse_ok, args1. ManualClock is in policy/policy.h.

#include "../mini_test.h"
#include "../test_helpers.h"

#include "memory/context_builder.h"
#include "memory/memory_index.h"
#include "memory/memory_store.h"
#include "policy/policies.h"
#include "policy/policy_chain.h"
#include "skills/dep_graph.h"
#include "skills/skill_catalog.h"
#include "skills/skill_index.h"
#include "util/lru_cache.h"
#include "util/min_heap.h"

#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include <initializer_list>
#include <random>
#include <chrono>
#include <algorithm>
#include <functional>
#include <iostream>
#include <numeric>
#include <random>
#include <algorithm>
#include <iostream>
// =========================================================================
// Memory — 4 examples
// =========================================================================

// Example 1 (heap): items come back smallest first, duplicates included.
TEST(heap_pops_in_order) {
    MinHeap<int> h;
    for (int x : {5, 1, 4, 1, 3}) h.push(x);
    CHECK_EQ(h.size(), std::size_t{5});
    CHECK_EQ(h.top(), 1);
    std::vector<int> got;
    while (!h.empty()) got.push_back(h.pop());
    CHECK_EQ(got, (std::vector<int>{1, 1, 3, 4, 5}));
}

// Example 2 (lru): the least recently USED entry is evicted, and get()
// counts as a use.
TEST(lru_evicts_least_recently_used) {
    LruCache<std::string, int> c(2);
    c.put("a", 1);
    c.put("b", 2);
    REQUIRE(c.get("a") != nullptr);   // "a" is now the most recent
    c.put("c", 3);                    // full: "b" must go
    CHECK(c.contains("a"));
    CHECK(!c.contains("b"));
    CHECK_EQ(c.keys_mru_to_lru(), (std::vector<std::string>{"c", "a"}));
    CHECK_EQ(c.stats().evictions, std::size_t{1});
}

// Example 3 (bst): removing a node with two children keeps the tree sorted,
// keeps every other record, and lowers size() by exactly one.
TEST(bst_remove_two_children) {
    MemoryIndex t;
    for (std::uint64_t id : {50, 30, 70, 60, 80}) REQUIRE(t.insert(MemoryRecord{id, "m" + std::to_string(id)}));
    REQUIRE(t.remove(70));
    std::vector<std::uint64_t> ids;
    t.for_each_in_order([&](const MemoryRecord& r) { ids.push_back(r.id); });
    CHECK_EQ(ids, (std::vector<std::uint64_t>{30, 50, 60, 80}));
    CHECK(t.find(70) == nullptr);
    REQUIRE(t.find(80) != nullptr);
    CHECK_EQ(t.find(80)->text, std::string("m80"));
    CHECK_EQ(t.size(), std::size_t{4});
}

// Example 4 (ctx): the worked example in spec §4.4.
TEST(ctx_spec_example) {
    std::vector<ContextItem> items{
        {Role::System, 10, false},     // 0  protected
        {Role::User, 10, false},       // 1
        {Role::Assistant, 10, false},  // 2  dropped 3rd (oldest assistant)
        {Role::Tool, 10, false},       // 3  dropped 1st
        {Role::Assistant, 10, false},  // 4
        {Role::Tool, 10, false},       // 5  dropped 2nd
        {Role::User, 10, false},       // 6  recent: protected
        {Role::Assistant, 10, false}}; // 7  recent: protected
    ContextPlan p = select_context(items, 50, 2);
    CHECK_EQ(p.keep, (std::vector<std::size_t>{0, 1, 4, 6, 7}));
    CHECK_EQ(p.total_tokens, std::size_t{50});
    CHECK(!p.over_budget);
}

// =========================================================================
// Policy — 2 examples
// =========================================================================

// Example 5 (pol): the sliding window. A request exactly `window` seconds
// after an allowed one no longer counts it.
TEST(pol_rate_limit_window_boundary) {
    ManualClock clock(100);
    RateLimitPolicy p(2, 10.0, clock);   // at most 2 per 10 s
    CommandRequest req;
    req.program = "ls";
    CHECK(p.evaluate(req).kind == Decision::Kind::Allow);   // t = 100
    clock.advance(1);
    CHECK(p.evaluate(req).kind == Decision::Kind::Allow);   // t = 101
    clock.advance(1);
    CHECK(p.evaluate(req).kind == Decision::Kind::Deny);    // t = 102: two in the window
    clock.advance(8);
    CHECK(p.evaluate(req).kind == Decision::Kind::Allow);   // t = 110: 100 has left (110 - 100 = 10)
    CHECK(p.tracked() <= 2u);
}

// Example 6 (pol): first Deny wins and later policies are not asked; with no
// Deny, the FIRST Ask is returned unchanged.
TEST(pol_chain_first_deny_stops_first_ask_wins) {
    auto ask1 = std::make_unique<FixedPolicy>(Decision::Kind::Ask, "ask1");
    auto ask2 = std::make_unique<FixedPolicy>(Decision::Kind::Ask, "ask2");
    PolicyChain chain;
    REQUIRE(chain.add(std::make_unique<FixedPolicy>(Decision::Kind::Allow, "ok")));
    REQUIRE(chain.add(std::move(ask1)));
    REQUIRE(chain.add(std::move(ask2)));
    CommandRequest req;
    req.program = "git";
    Decision d = chain.evaluate(req);
    CHECK(d.kind == Decision::Kind::Ask);
    CHECK_EQ(d.policy, std::string("ask1"));

    auto deny = std::make_unique<FixedPolicy>(Decision::Kind::Deny, "no");
    auto after = std::make_unique<FixedPolicy>(Decision::Kind::Allow, "after");
    FixedPolicy* after_ptr = after.get();   // still valid: the chain owns it now
    REQUIRE(chain.add(std::move(deny)));
    REQUIRE(chain.add(std::move(after)));
    d = chain.evaluate(req);
    CHECK(d.kind == Decision::Kind::Deny);
    CHECK_EQ(d.policy, std::string("no"));
    CHECK_EQ(after_ptr->calls, 0);     // never evaluated: the chain stopped at the Deny
}

// =========================================================================
// Skills — 2 examples
// =========================================================================

// Example 7 (graph): post-order load order, and a cycle message that lists
// only the nodes still on the DFS path (b is already finished).
TEST(graph_order_and_cycle_message) {
    DepGraph g;
    for (const char* n : {"a", "b", "c", "d"}) g.add_node(n);
    g.add_edge("a", "b");   // a requires b
    g.add_edge("a", "c");
    g.add_edge("b", "d");
    g.add_edge("c", "d");   // diamond: d is reached twice, but it is not a cycle
    std::vector<std::string> order;
    std::string error;
    REQUIRE(g.order_from("a", &order, &error));
    CHECK_EQ(order, (std::vector<std::string>{"d", "b", "c", "a"}));

    g.add_edge("c", "a");   // now a -> c -> a is a cycle
    CHECK(!g.order_from("a", &order, &error));
    CHECK_EQ(error, std::string("cycle: a -> c -> a"));
}

// Example 8 (index): rank by number of distinct query words; ties go to the
// smaller doc id.
TEST(index_ranking_and_ties) {
    SkillIndex ix;
    ix.add(0, "format numbers");
    ix.add(1, "csv report with table and numbers");
    ix.add(2, "table format");
    ix.add(3, "unrelated");
    CHECK_EQ(ix.search("csv table numbers", 10), (std::vector<std::size_t>{1, 0, 2}));
    CHECK_EQ(ix.search("format table", 1), (std::vector<std::size_t>{2}));
    REQUIRE(ix.postings("numbers") != nullptr);
    CHECK_EQ(*ix.postings("numbers"), (std::vector<std::size_t>{0, 1}));
}

// =========================================================================
// Your tests (at least 12 more). Spec §8 lists what they must cover.
// =========================================================================
// One element is both the root and the last space, used so pop() can't move the last element from the root

//Heap tests from line 198 to 233
TEST(heap_pop_single_element){
    MinHeap<int> h;
    h.push(42);
    CHECK_EQ(h.pop(),42);
    CHECK(h.empty());
    CHECK_THROWS(h.pop(), std::out_of_range);
}
//mixes the pushes and the pops
//checks that sift-down leaves the heap so it is valid for the next push to happen
TEST(heap_alternating_push_pop){
    MinHeap<int> h;
    h.push(5);
    h.push(3);
    CHECK_EQ(h.pop(), 3);
    h.push(1);
    h.push(4);
    CHECK_EQ(h.pop(), 1);
    CHECK_EQ(h.pop(), 4);
    h.push(2);
    CHECK_EQ(h.pop(), 2);
    CHECK_EQ(h.pop(), 5);
    CHECK(h.empty());
}
//Duplicates can often tie with the top of the heap
// Let top be less than item so an equal values can not replace it
TEST(heap_top_k_similar){
    CHECK_EQ(top_k(std::vector<int>{3,1,3,2,3}, 2), (std::vector<int>{3,3}));
    CHECK_EQ(top_k(std::vector<int>{2,2,2}, 2), (std::vector<int>{2,2}));

}
// With std::greater as less, the largest means the smalles
// top_k returns these htings: k smallest items as well as the smallest first
TEST(heap_top_k_great_give_small){
    std::vector<int> items{4,9,1,7,3,8};
    CHECK_EQ(top_k(items,3,std::greater<int>()), (std::vector<int>{1,3,4}));
}

//lru_cache tests as well as otherhelpers including intchache keys and ids. Even insert_all and in_order are there
using IntCache = LruCache<int, std::string>;
using Keys = std::vector<int>;
using Ids = std::vector<std::uint64_t>;
using Names = std::vector<std::string>;
using documents = std::vector<std::size_t>;

static void insert_all(MemoryIndex& tree, std::initializer_list<std::uint64_t> ids) {
    for (std::uint64_t id : ids) {
        MemoryRecord record{id, "m" + std::to_string(id)};
        REQUIRE(tree.insert(record));
    }
}

static Ids in_order(const MemoryIndex& tree) {
    Ids ids;

    auto collect_id = [&ids](const MemoryRecord& record) {
        ids.push_back(record.id);
    };

    tree.for_each_in_order(collect_id);
    return ids;
}
static void fill_LRUcache(IntCache& c){
    c.put(6,"a");
    c.put(5,"b");
    c.put(7,"c");
}
TEST(Erase_head_of_Lru){
    IntCache c(3);
    fill_LRUcache(c);
    
    CHECK(c.erase(7));
    CHECK_EQ(c.keys_mru_to_lru(), (Keys{5,6}));
    
    c.put(8,"d");
    c.put(8, "d");
    c.put(9, "e");
    CHECK_EQ(c.keys_mru_to_lru(), (Keys{9, 8, 5}));
    CHECK(!c.contains(6));
}

TEST(Lru_Erase_middle){
    IntCache c(3);
    fill_LRUcache(c);
    CHECK(c.erase(5) );
    CHECK_EQ(c.keys_mru_to_lru(),  (Keys{7,6}));
    c.put(8,  "d");
    c.put(9, "e");
    CHECK_EQ(c.keys_mru_to_lru(), (Keys{9, 8, 7}));
    CHECK(!c.contains(6));
}
TEST(bst_remove_tree){
    MemoryIndex tree;
    CHECK_EQ(tree.size(), std::size_t{0});
    CHECK_EQ(tree.height(), std::size_t{0});
    CHECK(tree.find(1) == nullptr);
    CHECK(!tree.remove(1));
    CHECK(in_order(tree).empty());
}

TEST(bst_remove_one_child_left){
    MemoryIndex tree;
    insert_all(tree, {50,30,70,20});
    REQUIRE(tree.remove(20));
    CHECK_EQ(in_order(tree), (Ids{30,50,70}));
    CHECK(tree.find(20) == nullptr);
    CHECK_EQ(tree.size(),std::size_t{3});
    CHECK_EQ(tree.height(), std::size_t{2});
}
TEST(bst_remove_one_child_right) {
    MemoryIndex tree;
    insert_all(tree, {50, 30, 70, 40, 45});

    REQUIRE(tree.remove(30));
    CHECK(tree.find(30) == nullptr);

    const Ids expected{40, 45, 50, 70};
    CHECK_EQ(in_order(tree), expected);
    CHECK_EQ(tree.size(), expected.size());

    const MemoryRecord* record = tree.find(45);
    REQUIRE(record != nullptr);
    CHECK_EQ(record->text, std::string("m45"));
}
//policy checks
TEST(pol_empty_chain_rejects_deny) {
     PolicyChain chain;
    CHECK(!chain.add(nullptr));
    CHECK_EQ(chain.size(), std::size_t{0});

    const Decision result = chain.evaluate({"iron", {"man"}, {}});
    CHECK(result.kind == Decision::Kind::Deny);
    CHECK_EQ(result.policy, std::string("chain"));
    CHECK(!result.reason.empty());
}

TEST(pol_patterns_check_iron_man_command_words) {
    ArgumentPatternPolicy policy({"", "iron man", "arc reactor"});
    CHECK(policy.evaluate({"iron", {"man"}, {}}).kind == Decision::Kind::Deny);
    CHECK(policy.evaluate({"jarvis", {"arc", "reactor"}, {}}).kind == Decision::Kind::Deny);
    CHECK(policy.evaluate({"jarvis", {"suit", "status"}, {}}).kind == Decision::Kind::Allow);
}
//dfs and graph tests
TEST(graph_unknown_and_missing){
    DepGraph graph;
    graph.add_node("a");
    graph.add_node("b");
    graph.add_edge("a", "b");
    graph.add_edge("b", "ghost");
    Names order;
    std::string error;
    CHECK(!graph.order_from("zzz", &order, &error));
    CHECK_EQ(error, std::string("unknown: zzz"));
    CHECK(!graph.order_from("a", &order, &error));
    CHECK_EQ(error, std::string("missing: ghost (required by b)"));
}

TEST(graph_dependents_nearest_then_alphabetical) {
    DepGraph graph;
    for (const char* node : {"fastbreak", "layup", "crossover", "dribble", "alleyoop"}) graph.add_node(node);
    graph.add_edge("layup", "dribble");
    graph.add_edge("crossover", "dribble");
    graph.add_edge("fastbreak", "layup");
    graph.add_edge("alleyoop", "crossover");
    graph.add_edge("fastbreak", "crossover");
    CHECK_EQ(graph.dependents("dribble"), (Names{"crossover", "layup", "alleyoop", "fastbreak"}));
    CHECK(graph.dependents("fastbreak").empty());

   
    graph.add_edge("dribble", "fastbreak");
    CHECK_EQ(graph.dependents("dribble"), (Names{"crossover", "layup", "alleyoop", "fastbreak"}));

    DepGraph secondgraph;
    secondgraph.add_node("rookie");
    secondgraph.add_edge("rookie", "freethrow");
    CHECK_EQ(secondgraph.dependents("freethrow"), Names{"rookie"});
}
//index tests
TEST(index_postings_once_and_ties_to_smaller_id) {
    SkillIndex si;
    si.add(0, "Table table TABLE chart");
    si.add(1, "table");
    REQUIRE(si.postings("table") != nullptr);
    CHECK_EQ(*si.postings("table"), (documents{0, 1}));
    CHECK_EQ(si.word_count(), std::size_t{2});
    CHECK(si.postings("missing") == nullptr);

    SkillIndex tied;
    for (std::size_t i = 0; i < 6; i++) {
        tied.add(i, "shared word");
    }
    CHECK_EQ(tied.search("shared", 3), (documents{0, 1, 2}));
}

// Heap tests

TEST(heap_top_on_empty_throws) {
    MinHeap<int> heap;
    CHECK_THROWS(heap.top(), std::out_of_range);
}

TEST(heap_top_k_zero_and_larger_than_input) {
    const std::vector<int> values{4, 1, 4, 7};

    CHECK(top_k(values, 0).empty());
    CHECK_EQ(top_k(values, 10), (std::vector<int>{7, 4, 4, 1}));
}

TEST(heap_top_k_matches_sort_and_prints_time) {
    std::mt19937 randomish(309);
    std::uniform_int_distribution<int> pick(-1000000, 1000000);
    std::vector<int> values(100000);

    for (int& value : values) {
        value = pick(randomish);
    }

    auto sorted = values;
    using Timer = std::chrono::steady_clock;
    using Milliseconds = std::chrono::duration<double, std::milli>;

    auto start = Timer::now();
    const auto best = top_k(values, 10);
    const Milliseconds heap_time = Timer::now() - start;

    start = Timer::now();
    std::sort(sorted.begin(), sorted.end(), std::greater<int>{});
    const Milliseconds sort_time = Timer::now() - start;

    sorted.resize(10);
    CHECK_EQ(best, sorted);

    std::cout << "100000 numbers: top_k(10) = " << heap_time.count()
              << " ms, full sort = " << sort_time.count() << " ms\n";
}
// LRU cache
TEST(lru_update_existing_key_without_eviction) {
    IntCache cache(2);
    cache.put(1, "old");
    cache.put(2, "second");
    cache.put(1, "new");

    CHECK_EQ(cache.size(), std::size_t{2});
    CHECK_EQ(cache.stats().evictions, std::size_t{0});
    CHECK_EQ(cache.stats().hits, std::size_t{0});
    CHECK_EQ(cache.keys_mru_to_lru(), (Keys{1, 2}));

    const auto* value = cache.get(1);
    REQUIRE(value != nullptr);
    CHECK_EQ(*value, std::string("new"));
}

TEST(lru_capacity_zero) {
    IntCache cache(0);
    cache.put(1, "first");

    CHECK_EQ(cache.size(), std::size_t{0});
    CHECK(cache.get(1) == nullptr);
    CHECK_EQ(cache.stats().misses, std::size_t{1});
    CHECK_EQ(cache.stats().evictions, std::size_t{0});
}

TEST(lru_capacity_one_counts_hits_and_misses) {
    IntCache cache(1);
    cache.put(1, "first");
    CHECK(cache.get(1) != nullptr);

    cache.put(2, "second");
    CHECK(cache.get(1) == nullptr);
    CHECK(cache.get(2) != nullptr);

    CHECK_EQ(cache.keys_mru_to_lru(), (Keys{2}));
    CHECK_EQ(cache.stats().hits, std::size_t{2});
    CHECK_EQ(cache.stats().misses, std::size_t{1});
    CHECK_EQ(cache.stats().evictions, std::size_t{1});
}

TEST(lru_erase_tail_then_evict_new_tail) {
    IntCache cache(3);
    cache.put(1, "a");
    cache.put(2, "b");
    cache.put(3, "c");

    REQUIRE(cache.erase(1));
    CHECK(!cache.contains(1));
    CHECK_EQ(cache.keys_mru_to_lru(), (Keys{3, 2}));
    CHECK_EQ(cache.stats().evictions, std::size_t{0});

    cache.put(4, "d");
    cache.put(5, "e");
    CHECK(!cache.contains(2));
    CHECK_EQ(cache.keys_mru_to_lru(), (Keys{5, 4, 3}));
    CHECK_EQ(cache.stats().evictions, std::size_t{1});
}

// BST

TEST(bst_remove_root) {
    MemoryIndex tree;
    insert_all(tree, {50, 30, 70, 60, 65, 80});

    REQUIRE(tree.remove(50));
    CHECK(tree.find(50) == nullptr);
    CHECK_EQ(in_order(tree), (Ids{30, 60, 65, 70, 80}));
    CHECK_EQ(tree.size(), std::size_t{5});
}

TEST(bst_duplicate_insert_keeps_original) {
    MemoryIndex tree;
    REQUIRE(tree.insert({42, "original"}));
    CHECK(!tree.insert({42, "replacement"}));

    CHECK_EQ(tree.size(), std::size_t{1});
    const auto* record = tree.find(42);
    REQUIRE(record != nullptr);
    CHECK_EQ(record->text, std::string("original"));
}

TEST(bst_print_ordered_and_shuffled_heights) {
    Ids ids(1000);
    std::iota(ids.begin(), ids.end(), std::uint64_t{1});

    MemoryIndex ordered;
    for (auto id : ids) {
        REQUIRE(ordered.insert({id, "record"}));
    }

    std::mt19937 randomnumber(309);
    std::shuffle(ids.begin(), ids.end(), randomnumber);

    MemoryIndex shuffled;
    for (auto id : ids) {
        REQUIRE(shuffled.insert({id, "record"}));
    }

    const auto ordered_height = ordered.height();
    const auto shuffled_height = shuffled.height();
    CHECK_EQ(ordered_height, std::size_t{1000});
    CHECK_EQ(shuffled.size(), ordered.size());
    CHECK(shuffled_height > 0 && shuffled_height < ordered_height);

    std::cout << "BST heights for IDs 1-1000: ordered = " << ordered_height
              << ", shuffled = " << shuffled_height << '\n';
}

// Context

TEST(ctx_pinned_item_survives_at_budget) {
    const std::vector<ContextItem> items{
        {Role::Tool, 8, true},
        {Role::User, 5, false}
    };

    const auto plan = select_context(items, 8, 0);
    CHECK_EQ(plan.keep, (std::vector<std::size_t>{0}));
    CHECK_EQ(plan.total_tokens, std::size_t{8});
    CHECK(!plan.over_budget);
}

TEST(ctx_protected_items_exceed_budget) {
    const std::vector<ContextItem> items{
        {Role::System, 5, false},
        {Role::Tool, 4, true},
        {Role::Assistant, 3, false}
    };

    const auto plan = select_context(items, 8, 0);
    CHECK_EQ(plan.keep, (std::vector<std::size_t>{0, 1}));
    CHECK_EQ(plan.total_tokens, std::size_t{9});
    CHECK(plan.over_budget);
}
// Policy
TEST(pol_allowlist_allows_and_denies) {
    AllowlistPolicy policy({"jarvis"});
    CHECK(policy.evaluate({"jarvis", {"status"}, {}}).kind == Decision::Kind::Allow);
    CHECK(policy.evaluate({"jarvis2", {}, {}}).kind == Decision::Kind::Deny);
}

TEST(pol_confirm_asks_and_allows) {
    ConfirmPolicy policy({"deploy"});
    CHECK(policy.evaluate({"deploy", {"suit"}, {}}).kind == Decision::Kind::Ask);
    CHECK(policy.evaluate({"jarvis", {"deploy"}, {}}).kind == Decision::Kind::Allow);
}

TEST(pol_nested_chain_returns_leaf_denied) {
    const CommandRequest req{"jarvis", {"launch"}, {}};
    auto blocked = std::make_unique<ArgumentPatternPolicy>(Names{"launch"});
    const Decision expected = blocked->evaluate(req);

    auto inner = std::make_unique<PolicyChain>();
    
    REQUIRE(inner->add(std::move(blocked)));

    PolicyChain outer;
    REQUIRE(outer.add(std::make_unique<ConfirmPolicy>(Names{"jarvis"})));
    REQUIRE(outer.add(std::move(inner)));
    const Decision result = outer.evaluate(req);
    CHECK(result.kind == Decision::Kind::Deny);
    CHECK_EQ(result.policy, expected.policy);
    CHECK_EQ(result.reason, expected.reason);
}
// Graph

TEST(graph_simple_chain) {
    DepGraph graph;
    for (const auto* name : {"a", "b", "c"}) {
        REQUIRE(graph.add_node(name));
    }
    REQUIRE(graph.add_edge("a", "b"));
    REQUIRE(graph.add_edge("b", "c"));

    Names order;
    std::string error;
    REQUIRE(graph.order_from("a", &order, &error));
    CHECK_EQ(order, (Names{"c", "b", "a"}));
}

TEST(graph_self_looping) {
    DepGraph graph;
    REQUIRE(graph.add_node("a"));
    REQUIRE(graph.add_edge("a", "a"));

    Names order;
    std::string error;
    CHECK(!graph.order_from("a", &order, &error));
    CHECK_EQ(error, std::string("cycle: a -> a"));
}

TEST(graph_exactly_three_node_cycle) {
    DepGraph graph;
    for (const auto* name : {"root", "a", "b", "c"}) {
        REQUIRE(graph.add_node(name));
    }
    REQUIRE(graph.add_edge("root", "a"));
    REQUIRE(graph.add_edge("a", "b"));
    REQUIRE(graph.add_edge("b", "c"));
    REQUIRE(graph.add_edge("c", "a"));

    Names order;
    std::string error;
    CHECK(!graph.order_from("root", &order, &error));
    CHECK_EQ(error, std::string("cycle: a -> b -> c -> a"));
}

// Index

TEST(index_print_average_search_times) {
    const Names terms{"motor", "sensor", "battery", "display", "radio", "clock"};
    const Names queries{"motor", "battery display", "radio clock", "missing"};
    constexpr int rounds = 5;

    using Timer = std::chrono::steady_clock;
    using Milliseconds = std::chrono::duration<double, std::milli>;

    std::cout << "documents\tindex (ms/query)\tlinear (ms/query)\n";

    for (std::size_t count : {100, 1000, 5000}) {
        Names docs;
        docs.reserve(count);
        SkillIndex index;

        for (std::size_t id = 0; id < count; ++id) {
            docs.push_back(terms[id % terms.size()] + " " +
                           terms[(id / terms.size()) % terms.size()]);
            index.add(id, docs.back());
        }

        double index_ms = 0.0;
        double linear_ms = 0.0;

        for (int round = 0; round < rounds; ++round) {
            for (const auto& query : queries) {
                auto start = Timer::now();
                const auto indexed = index.search(query, 10);
                index_ms += Milliseconds(Timer::now() - start).count();

                start = Timer::now();
                const auto linear = linear_search(docs, query, 10);
                linear_ms += Milliseconds(Timer::now() - start).count();

                CHECK_EQ(indexed, linear);
            }
        }

        const auto query_count = rounds * queries.size();
        std::cout << count << '\t' << index_ms / query_count
                  << '\t' << linear_ms / query_count << '\n';
    }
}

int main(int argc, char** argv) { return mt::run_all(argc, argv); }
