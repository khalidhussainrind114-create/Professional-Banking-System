// Reusable validation rules for values accepted by banking operations.
// Desktop validators mirror these rules and add user-friendly examples.
#pragma once

#include <algorithm>
#include <cstddef>
#include <cctype>
#include <string>

namespace banking::validation {

inline std::string trim(const std::string& value) {
    std::size_t first = 0;
    std::size_t last = value.size();
    while (first < last && std::isspace(static_cast<unsigned char>(value[first])))
        ++first;
    while (last > first && std::isspace(static_cast<unsigned char>(value[last - 1])))
        --last;
    return value.substr(first, last - first);
}

// IDs are deliberately restricted so they are safe as keys and easy to search.
// A hyphen or underscore may appear internally, but not at either end.
inline bool identifier(const std::string& raw) {
    const std::string value = trim(raw);
    if (value.empty() || value.size() > 40 ||
        !std::isalnum(static_cast<unsigned char>(value.front())) ||
        !std::isalnum(static_cast<unsigned char>(value.back())))
        return false;
    return std::all_of(value.begin(), value.end(), [](unsigned char c) {
        return std::isalnum(c) || c == '-' || c == '_';
    });
}

// Printable text allows normal spaces, Unicode UTF-8 bytes and punctuation,
// but rejects line breaks, tabs, DEL and other ASCII control characters.
inline bool printableText(const std::string& raw, std::size_t maximumLength) {
    const std::string value = trim(raw);
    if (value.empty() || value.size() > maximumLength)
        return false;
    return std::none_of(value.begin(), value.end(), [](unsigned char c) {
        return c < 0x20 || c == 0x7f;
    });
}

inline bool customerName(const std::string& raw) {
    const std::string value = trim(raw);
    if (!printableText(value, 80))
        return false;
    // Permit international UTF-8 letters plus conventional name punctuation.
    // ASCII digits and unrelated symbols are not accepted in a person's name.
    bool containsLetter = false;
    for (unsigned char c : value) {
        if (c >= 0x80) {
            containsLetter = true;
            continue;
        }
        if (std::isalpha(c)) {
            containsLetter = true;
            continue;
        }
        if (c != ' ' && c != '.' && c != '\'' && c != '-')
            return false;
    }
    return containsLetter;
}

// External bill references may contain common separators used by providers.
inline bool reference(const std::string& raw) {
    const std::string value = trim(raw);
    if (value.empty() || value.size() > 80 ||
        !std::isalnum(static_cast<unsigned char>(value.front())) ||
        !std::isalnum(static_cast<unsigned char>(value.back())))
        return false;
    return std::all_of(value.begin(), value.end(), [](unsigned char c) {
        return std::isalnum(c) || c == '.' || c == '_' || c == '/' || c == '#' || c == '-';
    });
}

inline bool mobileNumber(const std::string& raw) {
    const std::string value = trim(raw);
    if (value.empty())
        return false;
    const std::size_t firstDigit = value.front() == '+' ? 1 : 0;
    const std::size_t digits = value.size() - firstDigit;
    if (digits < 7 || digits > 16)
        return false;
    return std::all_of(value.begin() + static_cast<std::ptrdiff_t>(firstDigit), value.end(),
                       [](unsigned char c) { return std::isdigit(c) != 0; });
}

} // namespace banking::validation
