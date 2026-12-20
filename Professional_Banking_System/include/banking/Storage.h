// Storage.h
// Saves and loads State using a main file, a backup file and a journal file.
// See Storage.cpp for how the safe save works.
#pragma once
#include "Models.h"
#include <filesystem>
namespace banking {
// save, restore and load are the three main actions. recovered tells if a backup copy was used.
class Storage {
    std::filesystem::path primary_, backup_, journal_;

  public:
    explicit Storage(std::filesystem::path primary);
    Result save(const State& state) const;
    Result restore(const State& state) const;
    Result load(State& state, bool& recovered) const;
    const std::filesystem::path& primaryPath() const {
        return primary_;
    }
    const std::filesystem::path& journalPath() const {
        return journal_;
    }
};
} // namespace banking
