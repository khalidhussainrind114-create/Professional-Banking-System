// RecordIndex.h
// Builds sorted search indexes that point into the original banking record vectors.
#pragma once

#include "Algorithms.h"
#include "HashTable.h"

#include <cstddef>
#include <functional>
#include <iterator>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace banking::dsa {

struct RecordSearchEntry {
    std::string key;
    std::size_t recordIndex = 0;

    // Search compares keys only; several records may share the same display name.
    friend bool operator<(const RecordSearchEntry& left, const RecordSearchEntry& right) {
        return left.key < right.key;
    }
    friend bool operator==(const RecordSearchEntry& left, const RecordSearchEntry& right) {
        return left.key == right.key;
    }
};

template <class Records, class KeyExtractor>
std::vector<RecordSearchEntry> makeSearchIndex(const Records& records, KeyExtractor keyOf) {
    std::vector<RecordSearchEntry> index;
    index.reserve(records.size());
    for (std::size_t i = 0; i < records.size(); ++i)
        index.push_back({keyOf(records[i]), i});
    mergeSort(index.begin(), index.end(), [](const auto& a, const auto& b) {
        if (a.key != b.key)
            return a.key < b.key;
        return a.recordIndex < b.recordIndex;
    });
    return index;
}

// Finds an exact key in O(log n) after makeSearchIndex has built the sorted index.
// Duplicate keys are resolved to the first matching source record.
inline bool findRecordIndex(const std::vector<RecordSearchEntry>& index,
                            const std::string& key, std::size_t& result) {
    auto found = binarySearch(index.begin(), index.end(), RecordSearchEntry{key, 0});
    if (found == index.end())
        return false;
    while (found != index.begin() && std::prev(found)->key == key)
        --found;
    result = found->recordIndex;
    return true;
}

inline std::optional<std::size_t> findRecordIndex(const std::vector<RecordSearchEntry>& index,
                                                   const std::string& key) {
    std::size_t result = 0;
    if (!findRecordIndex(index, key, result))
        return std::nullopt;
    return result;
}

// Fast unique-ID lookup for records such as accounts and transactions.
template <class Records, class KeyExtractor>
HashTable<std::string, std::size_t> makeHashSearchIndex(const Records& records, KeyExtractor keyOf) {
    HashTable<std::string, std::size_t> index(records.size());
    for (std::size_t i = 0; i < records.size(); ++i)
        index.insertOrAssign(keyOf(records[i]), i);
    return index;
}

template <class Records, class KeyExtractor>
std::vector<std::size_t> sortedIndicesByText(const Records& records, KeyExtractor keyOf) {
    std::vector<std::size_t> order(records.size());
    for (std::size_t i = 0; i < order.size(); ++i)
        order[i] = i;
    mergeSort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) {
        const auto left = keyOf(records[a]);
        const auto right = keyOf(records[b]);
        if (left != right)
            return left < right;
        return a < b;
    });
    return order;
}

template <class Records, class KeyExtractor>
std::vector<std::size_t> sortedIndicesByNumber(const Records& records, KeyExtractor keyOf) {
    std::vector<std::size_t> order(records.size());
    for (std::size_t i = 0; i < order.size(); ++i)
        order[i] = i;
    mergeSort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) {
        const auto left = keyOf(records[a]);
        const auto right = keyOf(records[b]);
        if (left != right)
            return left < right;
        return a < b;
    });
    return order;
}

} // namespace banking::dsa
