#include "banking/BankSystem.h"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
void check(bool condition, const std::string& label) {
    if (!condition)
        throw std::runtime_error("FAIL: " + label);
    std::cout << "PASS: " << label << '\n';
}

void put32(std::string& bytes, std::uint32_t value) {
    for (int i = 0; i < 4; ++i)
        bytes.push_back(static_cast<char>((value >> (8 * i)) & 0xff));
}
void put64(std::string& bytes, std::uint64_t value) {
    for (int i = 0; i < 8; ++i)
        bytes.push_back(static_cast<char>((value >> (8 * i)) & 0xff));
}
void putString(std::string& bytes, const std::string& value) {
    put32(bytes, static_cast<std::uint32_t>(value.size()));
    bytes += value;
}
void appendRecord(std::string& body, const std::string& type,
                  const std::vector<std::string>& fields) {
    putString(body, type);
    put32(body, static_cast<std::uint32_t>(fields.size()));
    for (const auto& field : fields)
        putString(body, field);
}
std::uint64_t checksum(const std::string& bytes) {
    std::uint64_t hash = 14695981039346656037ULL;
    for (unsigned char byte : bytes) {
        hash ^= byte;
        hash *= 1099511628211ULL;
    }
    return hash;
}
std::string makeVersionTwoFixture() {
    std::string body;
    appendRecord(body, "META", {"5"});
    // Historical USER shape: ID, display name, role, username, password, active, and two legacy fields.
    appendRecord(body, "USER", {"CUS-OLD", "Legacy Customer", "Customer", "legacy-user",
                                 "legacy-password-must-not-survive", "1", "legacy-a", "legacy-b"});
    appendRecord(body, "USER", {"USR-OLD", "Legacy Operator", "Admin", "operator",
                                 "old-secret", "1", "legacy-a", "legacy-b"});
    appendRecord(body, "ACCOUNT", {"ACC-OLD", "CUS-OLD", "Savings", "Active", "125000",
                                    "0", "0"});

    std::string file = "PBANK001";
    put32(file, 2);
    put64(file, body.size());
    file += body;
    put64(file, checksum(body));
    return file;
}
std::string readAll(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}
std::uint32_t versionOf(const std::string& bytes) {
    if (bytes.size() < 12)
        return 0;
    std::uint32_t version = 0;
    for (int i = 0; i < 4; ++i)
        version |= static_cast<std::uint32_t>(static_cast<unsigned char>(bytes[8 + i])) << (i * 8);
    return version;
}
} // namespace

int main() {
    try {
        const std::string folder = "migration_output";
        std::filesystem::remove_all(folder);
        std::filesystem::create_directories(folder);
        const std::string path = folder + "/legacy-v2.dat";
        {
            std::ofstream fixture(path, std::ios::binary);
            const std::string bytes = makeVersionTwoFixture();
            fixture.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
        }

        banking::BankSystem bank(path);
        check(bank.startup().ok, "version-2 snapshot is accepted");
        check(bank.state().customers.size() == 1, "legacy customer profile is migrated");
        check(bank.state().customers.front().id == "CUS-OLD" &&
                  bank.state().customers.front().name == "Legacy Customer",
              "migrated customer identity is preserved");
        check(bank.state().accounts.size() == 1 &&
                  bank.state().accounts.front().customerId == "CUS-OLD",
              "account-to-customer relationship is preserved");
        check(bank.createAccount("ACC-NEW", "CUS-OLD", "Current", 50000).ok,
              "migrated customer can be used by the current application");

        const std::string migrated = readAll(path);
        check(versionOf(migrated) == 3, "next successful save writes current version 3 format");
        check(migrated.find("legacy-password-must-not-survive") == std::string::npos &&
                  migrated.find("old-secret") == std::string::npos,
              "legacy credentials are not copied into the new snapshot");
        std::filesystem::remove_all(folder);
        std::cout << "ALL MIGRATION TESTS PASSED\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
