// src/skills/skill_index.cpp — YOU IMPLEMENT. Spec §6.3.

#include "skills/skill_index.h"
#include "util/min_heap.h"
#include "util/text.h"

#include <utility>

void SkillIndex::add(std::size_t doc_id, std::string_view text) {
    // TODO
    // Clue: use unique_tokens(text), not tokenize(text): a word that appears
    // twice in one document must post its doc_id only once.
    const std::vector<std::string> words = unique_tokens(text);
    if (words.empty()) {
            return;
}

for (const std::string& word : words) {
    std::vector<std::size_t>& list = postings_[word];
    if (list.empty() || list.back() != doc_id) {
        list.push_back(doc_id);
    } 
    else {
        continue;
    }
}
}

const std::vector<std::size_t>* SkillIndex::postings(std::string_view word) const {
    // TODO
    // Clue: the map's keys are std::string, so find(word) with a
    // string_view does not compile in C++17: use find(std::string(word)).
    // Return the address of the vector inside the map (&it->second).
    auto it = postings_.find(std::string(word));
    if( it == postings_.end()){
        return nullptr;
    }
    else{
        return &it->second;
    }
}

std::size_t SkillIndex::word_count() const noexcept {
    // TODO
    std::size_t count = postings_.size();
    return count;
}

std::vector<std::size_t> SkillIndex::search(std::string_view query, std::size_t k) const {
    // TODO: score documents using only the posting lists of the query's
    // words, then rank with top_k().
    // Clues:
    //  * Count with  std::unordered_map<std::size_t, std::size_t> score;
    //    walking the posting list of each word of unique_tokens(query)
    //    (a repeated query word counts once).
    //  * Put (score, doc_id) pairs in a vector and call top_k with a
    //    comparator meaning "a is WORSE than b": lower score is worse; with
    //    equal scores the LARGER doc_id is worse.
    //  * Don't copy the lambda in skill_index_linear.cpp: that one is a
    //    std::sort order ("a comes first"), the opposite direction.
    if( k == 0){
        return {};
    }
    const std::vector<std::string> words = unique_tokens(query);
    if(words.empty()){
        return {};
    }
    std::unordered_map<std::size_t, std::size_t> score;
     for (const std::string& word : words) {
        auto it = postings_.find(word);
        if (it == postings_.end()) {
            continue;
        } else {
            for (std::size_t doc : it->second) {
                score[doc]++;
            }
        }
    }

    if (score.empty()) {
        return {};
    }

    std::vector<std::pair<std::size_t, std::size_t>> scored;
    scored.reserve(score.size());
    for (const auto& [doc, hits] : score) {
        if (hits >= 1) {
            scored.emplace_back(hits, doc);
        }
    }

    auto worse = [](const std::pair<std::size_t, std::size_t>& a,
                    const std::pair<std::size_t, std::size_t>& b) {
        if (a.first != b.first) {
            return a.first < b.first;
        } else {
            return a.second > b.second;
        }
    };

    std::vector<std::size_t> result;
    for (const auto& [hits, doc] : top_k(scored, k, worse)) {
        result.push_back(doc);
    }
    return result;
}
