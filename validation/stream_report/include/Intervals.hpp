#pragma once
// Sets of sequence numbers as sorted, non-overlapping inclusive ranges.

#include <algorithm>
#include <cstdint>
#include <utility>
#include <vector>

namespace sr {

using Range  = std::pair<uint32_t, uint32_t>;  // inclusive [first, second]
using Ranges = std::vector<Range>;

// Sorts and merges overlapping or touching ranges.
inline auto Normalize(Ranges ranges_) -> Ranges {
    std::sort(ranges_.begin(), ranges_.end());
    Ranges out;
    for (const auto &r : ranges_) {
        if (r.first > r.second) continue;
        if (!out.empty() && static_cast<uint64_t>(r.first) <= static_cast<uint64_t>(out.back().second) + 1) {
            out.back().second = std::max(out.back().second, r.second);
        } else {
            out.push_back(r);
        }
    }
    return out;
}

inline auto Total(const Ranges &ranges_) -> uint64_t {
    uint64_t n = 0;
    for (const auto &r : ranges_) n += static_cast<uint64_t>(r.second) - r.first + 1;
    return n;
}

// Both inputs normalized.
inline auto Intersect(const Ranges &a_, const Ranges &b_) -> Ranges {
    Ranges out;
    size_t i = 0;
    size_t j = 0;
    while (i < a_.size() && j < b_.size()) {
        const uint32_t lo = std::max(a_[i].first, b_[j].first);
        const uint32_t hi = std::min(a_[i].second, b_[j].second);
        if (lo <= hi) out.emplace_back(lo, hi);
        if (a_[i].second < b_[j].second) {
            ++i;
        } else {
            ++j;
        }
    }
    return out;
}

// a_ minus b_. Both inputs normalized.
inline auto Subtract(const Ranges &a_, const Ranges &b_) -> Ranges {
    Ranges out;
    size_t j = 0;
    for (const auto &r : a_) {
        uint64_t start = r.first;
        while (j < b_.size() && b_[j].second < start) ++j;
        size_t k = j;
        while (k < b_.size() && b_[k].first <= r.second && start <= r.second) {
            if (b_[k].first > start) out.emplace_back(static_cast<uint32_t>(start), b_[k].first - 1);
            start = static_cast<uint64_t>(b_[k].second) + 1;
            ++k;
        }
        if (start <= r.second) out.emplace_back(static_cast<uint32_t>(start), r.second);
    }
    return out;
}

// Count of numbers in [lo_, hi_] that are in the normalized set.
inline auto CountIn(const Ranges &set_, uint32_t lo_, uint32_t hi_) -> uint64_t {
    return Total(Intersect(set_, Ranges{{lo_, hi_}}));
}

}  // namespace sr
