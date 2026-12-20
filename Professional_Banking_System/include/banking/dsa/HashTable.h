// HashTable.h
// A compact open-addressed hash table using linear probing and tombstones.
#pragma once

#include <algorithm>
#include <cstddef>
#include <functional>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

namespace banking::dsa {

template <class Key, class Value, class Hash = std::hash<Key>,
          class KeyEqual = std::equal_to<Key>>
class HashTable {
    enum class SlotState : unsigned char { Empty, Occupied, Deleted };
    struct Slot {
        SlotState state = SlotState::Empty;
        std::optional<std::pair<Key, Value>> item;
    };

    std::vector<Slot> slots_;
    std::size_t size_ = 0;
    std::size_t deleted_ = 0;
    Hash hash_{};
    KeyEqual equal_{};

    static std::size_t normalizedCapacity(std::size_t requested) {
        std::size_t capacity = 8;
        while (capacity < requested) {
            if (capacity > static_cast<std::size_t>(-1) / 2)
                throw std::length_error("hash table capacity overflow");
            capacity *= 2;
        }
        return capacity;
    }

    std::size_t locate(const Key& key) const {
        if (slots_.empty())
            return slots_.size();
        const std::size_t mask = slots_.size() - 1;
        std::size_t position = hash_(key) & mask;
        for (std::size_t probes = 0; probes < slots_.size(); ++probes) {
            const Slot& slot = slots_[position];
            if (slot.state == SlotState::Empty)
                return slots_.size();
            if (slot.state == SlotState::Occupied && equal_(slot.item->first, key))
                return position;
            position = (position + 1) & mask;
        }
        return slots_.size();
    }

    std::size_t insertionPosition(const Key& key) const {
        const std::size_t mask = slots_.size() - 1;
        std::size_t position = hash_(key) & mask;
        std::size_t firstDeleted = slots_.size();
        for (std::size_t probes = 0; probes < slots_.size(); ++probes) {
            const Slot& slot = slots_[position];
            if (slot.state == SlotState::Occupied) {
                if (equal_(slot.item->first, key))
                    return position;
            } else if (slot.state == SlotState::Deleted) {
                if (firstDeleted == slots_.size())
                    firstDeleted = position;
            } else {
                return firstDeleted == slots_.size() ? position : firstDeleted;
            }
            position = (position + 1) & mask;
        }
        return firstDeleted;
    }

    void rehash(std::size_t requestedCapacity) {
        std::vector<Slot> old = std::move(slots_);
        slots_.clear();
        slots_.resize(normalizedCapacity(requestedCapacity));
        size_ = 0;
        deleted_ = 0;
        for (auto& slot : old) {
            if (slot.state == SlotState::Occupied)
                insertOrAssign(std::move(slot.item->first), std::move(slot.item->second));
        }
    }

    void prepareInsert() {
        if (slots_.empty())
            slots_.resize(8);
        // Keep occupied + deleted slots below 70%, preserving short probe sequences.
        if ((size_ + deleted_ + 1) * 10 >= slots_.size() * 7)
            rehash(slots_.size() * 2);
    }

  public:
    explicit HashTable(std::size_t expectedItems = 0) {
        slots_.resize(normalizedCapacity(expectedItems * 2 + 8));
    }

    bool empty() const noexcept { return size_ == 0; }
    std::size_t size() const noexcept { return size_; }
    double loadFactor() const noexcept {
        return slots_.empty() ? 0.0 : static_cast<double>(size_) / slots_.size();
    }

    // Returns false when the key already exists; it does not overwrite the old value.
    bool insert(const Key& key, const Value& value) {
        prepareInsert();
        const std::size_t position = insertionPosition(key);
        if (position == slots_.size()) {
            rehash(slots_.size() * 2);
            return insert(key, value);
        }
        Slot& slot = slots_[position];
        if (slot.state == SlotState::Occupied)
            return false;
        if (slot.state == SlotState::Deleted)
            --deleted_;
        slot.item.emplace(key, value);
        slot.state = SlotState::Occupied;
        ++size_;
        return true;
    }

    // Inserts a new key or replaces the value for an existing key.
    void insertOrAssign(const Key& key, const Value& value) {
        prepareInsert();
        const std::size_t position = insertionPosition(key);
        if (position == slots_.size()) {
            rehash(slots_.size() * 2);
            insertOrAssign(key, value);
            return;
        }
        Slot& slot = slots_[position];
        if (slot.state == SlotState::Occupied) {
            slot.item->second = value;
            return;
        }
        if (slot.state == SlotState::Deleted)
            --deleted_;
        slot.item.emplace(key, value);
        slot.state = SlotState::Occupied;
        ++size_;
    }

    Value* find(const Key& key) {
        const std::size_t position = locate(key);
        return position == slots_.size() ? nullptr : &slots_[position].item->second;
    }
    const Value* find(const Key& key) const {
        const std::size_t position = locate(key);
        return position == slots_.size() ? nullptr : &slots_[position].item->second;
    }
    bool contains(const Key& key) const { return locate(key) != slots_.size(); }

    bool erase(const Key& key) {
        const std::size_t position = locate(key);
        if (position == slots_.size())
            return false;
        Slot& slot = slots_[position];
        slot.item.reset();
        slot.state = SlotState::Deleted;
        --size_;
        ++deleted_;
        if (slots_.size() > 8 && size_ * 8 < slots_.size())
            rehash(std::max<std::size_t>(8, slots_.size() / 2));
        else if (deleted_ > size_ && deleted_ > 8)
            rehash(slots_.size());
        return true;
    }

    void clear() {
        slots_.assign(8, Slot{});
        size_ = 0;
        deleted_ = 0;
    }
};

} // namespace banking::dsa
