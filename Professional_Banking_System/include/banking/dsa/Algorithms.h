// Algorithms.h
// Stable merge sort and iterative binary search for the banking record indexes.
#pragma once

#include <algorithm>
#include <cstddef>
#include <functional>
#include <iterator>
#include <type_traits>
#include <utility>
#include <vector>

namespace banking::dsa {

// Stable O(n log n) merge sort. It requires random-access iterators and uses O(n)
// temporary storage. Stability preserves the input order when keys compare equal.
template <class RandomIt, class Compare = std::less<>>
void mergeSort(RandomIt first, RandomIt last, Compare compare = Compare{}) {
    using Category = typename std::iterator_traits<RandomIt>::iterator_category;
    static_assert(std::is_base_of<std::random_access_iterator_tag, Category>::value,
                  "mergeSort requires random-access iterators");

    const auto distance = last - first;
    if (distance < 2)
        return;

    using Value = typename std::iterator_traits<RandomIt>::value_type;
    std::vector<Value> buffer(static_cast<std::size_t>(distance));

    // Bottom-up merge sort avoids recursion and has a predictable O(n) auxiliary buffer.
    for (std::size_t width = 1; width < static_cast<std::size_t>(distance);) {
        for (std::size_t left = 0; left < static_cast<std::size_t>(distance); left += width * 2) {
            const std::size_t middle = std::min(left + width, static_cast<std::size_t>(distance));
            const std::size_t right = std::min(left + width * 2, static_cast<std::size_t>(distance));
            std::size_t i = left;
            std::size_t j = middle;
            std::size_t out = left;

            while (i < middle && j < right) {
                if (compare(*(first + static_cast<typename std::iterator_traits<RandomIt>::difference_type>(j)),
                            *(first + static_cast<typename std::iterator_traits<RandomIt>::difference_type>(i)))) {
                    buffer[out++] = std::move(*(first + static_cast<typename std::iterator_traits<RandomIt>::difference_type>(j++)));
                } else {
                    buffer[out++] = std::move(*(first + static_cast<typename std::iterator_traits<RandomIt>::difference_type>(i++)));
                }
            }
            while (i < middle)
                buffer[out++] = std::move(*(first + static_cast<typename std::iterator_traits<RandomIt>::difference_type>(i++)));
            while (j < right)
                buffer[out++] = std::move(*(first + static_cast<typename std::iterator_traits<RandomIt>::difference_type>(j++)));
        }

        for (std::size_t i = 0; i < static_cast<std::size_t>(distance); ++i)
            *(first + static_cast<typename std::iterator_traits<RandomIt>::difference_type>(i)) =
                std::move(buffer[i]);

        if (width > static_cast<std::size_t>(distance) / 2)
            break; // Avoid overflow when doubling width on very large ranges.
        width *= 2;
    }
}

// Iterative binary search. The range must already be sorted with the same comparator.
// Returns an iterator to an equal element, or last when the value is not present.
template <class RandomIt, class Value,
          class Compare = std::less<>>
RandomIt binarySearch(RandomIt first, RandomIt last, const Value& value,
                      Compare compare = Compare{}) {
    using Difference = typename std::iterator_traits<RandomIt>::difference_type;
    Difference low = 0;
    Difference high = last - first;

    while (low < high) {
        const Difference middle = low + (high - low) / 2;
        RandomIt candidate = first + middle;
        if (compare(*candidate, value)) {
            low = middle + 1;
        } else if (compare(value, *candidate)) {
            high = middle;
        } else {
            return candidate;
        }
    }
    return last;
}

} // namespace banking::dsa
