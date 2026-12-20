#include "banking/CircularQueue.h"
#include "banking/dsa/Algorithms.h"
#include "banking/dsa/HashTable.h"
#include "banking/dsa/RecordIndex.h"

#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
void check(bool condition, const std::string& label) {
    if (!condition)
        throw std::runtime_error("FAIL: " + label);
    std::cout << "PASS: " << label << '\n';
}

struct ConstantHash {
    std::size_t operator()(const std::string&) const noexcept { return 1; }
};

struct SampleRecord {
    std::string id;
    std::string name;
    long long balance = 0;
};
} // namespace

int main() {
    try {
        std::vector<int> values{9, 1, 4, 4, -2, 7, 0};
        banking::dsa::mergeSort(values.begin(), values.end());
        check(std::is_sorted(values.begin(), values.end()), "merge sort orders values");
        auto found = banking::dsa::binarySearch(values.begin(), values.end(), 4);
        check(found != values.end() && *found == 4, "binary search finds an existing value");
        check(banking::dsa::binarySearch(values.begin(), values.end(), 99) == values.end(),
              "binary search reports a missing value");

        banking::dsa::HashTable<std::string, int, ConstantHash> table;
        for (int i = 0; i < 80; ++i)
            table.insertOrAssign("KEY-" + std::to_string(i), i);
        check(table.size() == 80, "hash table grows while inserting records");
        check(table.find("KEY-57") && *table.find("KEY-57") == 57,
              "hash table resolves collisions and retrieves values");
        check(table.erase("KEY-57"), "hash table deletes an existing key");
        check(!table.contains("KEY-57"), "deleted key is no longer visible");
        check(table.find("KEY-58") && *table.find("KEY-58") == 58,
              "deleting a collision does not break later probe-chain lookups");
        table.insertOrAssign("KEY-57", 157);
        check(table.find("KEY-57") && *table.find("KEY-57") == 157,
              "hash table can reuse a deleted slot");

        banking::CircularQueue<int> queue;
        for (int i = 0; i < 10; ++i)
            queue.push(i);
        check(queue.pop() == 0 && queue.pop() == 1, "circular queue removes items FIFO");
        for (int i = 10; i < 15; ++i)
            queue.push(i);
        check(queue.front() == 2, "circular queue wraps and reuses freed positions");
        int expected = 2;
        while (!queue.empty())
            check(queue.pop() == expected++, "circular queue preserves FIFO order after wrap/growth");

        const std::vector<SampleRecord> records{
            {"ACC-30", "Zara", 400}, {"ACC-10", "Ali", 200}, {"ACC-20", "Ali", 300}};
        const auto searchIndex = banking::dsa::makeSearchIndex(records,
            [](const SampleRecord& record) { return record.name; });
        const auto ali = banking::dsa::findRecordIndex(searchIndex, "Ali");
        check(ali && records[*ali].name == "Ali", "record index binary-searches duplicate names");
        check(!banking::dsa::findRecordIndex(searchIndex, "Unknown"),
              "record index reports a missing key");

        const auto byBalance = banking::dsa::sortedIndicesByNumber(records,
            [](const SampleRecord& record) { return record.balance; });
        check(byBalance.size() == 3 && records[byBalance[0]].balance == 200 &&
                  records[byBalance[2]].balance == 400,
              "record index sorts numeric banking fields");

        const auto hashIndex = banking::dsa::makeHashSearchIndex(records,
            [](const SampleRecord& record) { return record.id; });
        const auto* accPosition = hashIndex.find("ACC-20");
        check(accPosition && records[*accPosition].name == "Ali",
              "record ID hash index returns the original vector position");

        std::cout << "ALL DSA TESTS PASSED\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
