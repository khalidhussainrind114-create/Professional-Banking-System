// Storage.cpp
// Saves and loads the whole bank state in our own binary file format.
// File layout: "PBANK001" + version (4 bytes) + body length (8 bytes) + body + checksum (8 bytes).
// The body is a list of records and each record is: type name, number of fields, then the fields.
#include "banking/Storage.h"
#include <fstream>
#include <sstream>
#include <limits>
#include <stdexcept>
#include <system_error>
namespace banking {
namespace {
// Fields is the list of text values that belong to one record.
using Fields = std::vector<std::string>;
// put32/put64 write a number into the byte buffer (little endian). get32/get64 read it back.
void put32(std::string& b, std::uint32_t n) {
    for (int i = 0; i < 4; ++i)
        b += static_cast<char>((n >> (8 * i)) & 255);
}
void put64(std::string& b, std::uint64_t n) {
    for (int i = 0; i < 8; ++i)
        b += static_cast<char>((n >> (8 * i)) & 255);
}
// Reads 4 bytes as a number. It throws an error if the data is too short (damaged file).
std::uint32_t get32(const std::string& b, std::size_t& p) {
    if (p > b.size() || b.size() - p < 4)
        throw std::runtime_error("truncated u32");
    std::uint32_t n = 0;
    for (int i = 0; i < 4; ++i)
        n |= static_cast<std::uint32_t>(static_cast<unsigned char>(b[p++])) << (8 * i);
    return n;
}
std::uint64_t get64(const std::string& b, std::size_t& p) {
    if (p > b.size() || b.size() - p < 8)
        throw std::runtime_error("truncated u64");
    std::uint64_t n = 0;
    for (int i = 0; i < 8; ++i)
        n |= static_cast<std::uint64_t>(static_cast<unsigned char>(b[p++])) << (8 * i);
    return n;
}
// Writes a string as: its length first and then its characters. A field is limited to 1 MB.
void putString(std::string& b, const std::string& s) {
    if (s.size() > 1048576)
        throw std::runtime_error("field too large");
    put32(b, static_cast<std::uint32_t>(s.size()));
    b += s;
}
// Reads a string written by putString and checks that the length is valid.
std::string getString(const std::string& b, std::size_t& p) {
    auto n = get32(b, p);
    if (n > 1048576 || p > b.size() || n > b.size() - p)
        throw std::runtime_error("invalid field length");
    std::string s = b.substr(p, n);
    p += n;
    return s;
}
// Makes a checksum (FNV-1a style hash) of the data. If even one byte changes by accident,
// the number is different and the file is rejected. It is not encryption.
std::uint64_t checksum(const std::string& b) {
    std::uint64_t h = 14695981039346656037ULL;
    for (unsigned char c : b) {
        h ^= c;
        h *= 1099511628211ULL;
    }
    return h;
}
// Small helpers that turn numbers into text (n, nU) and text back into numbers (number, unsignedNumber).
std::string n(std::int64_t x) {
    return std::to_string(x);
}
std::string nU(std::uint64_t x) {
    return std::to_string(x);
}
// Converts text to a signed number and throws an error if extra characters are left.
std::int64_t number(const std::string& s) {
    std::size_t p = 0;
    auto v = std::stoll(s, &p);
    if (p != s.size())
        throw std::runtime_error("invalid integer");
    return v;
}
std::uint64_t unsignedNumber(const std::string& s) {
    std::size_t p = 0;
    auto v = std::stoull(s, &p);
    if (p != s.size())
        throw std::runtime_error("invalid unsigned integer");
    return v;
}
// Adds one record (type name and its fields) to the buffer.
void append(std::string& b, const std::string& type, const Fields& fields) {
    putString(b, type);
    put32(b, static_cast<std::uint32_t>(fields.size()));
    for (const auto& s : fields)
        putString(b, s);
}
// Turns the whole State (customers, accounts, transactions and so on) into bytes. Current format is version 3.
std::string encode(const State& s) {
    std::string body;
    append(body, "META", {nU(s.nextId)});
    for (const auto& x : s.customers)
        append(body, "CUSTOMER", {x.id, x.name, n(x.active)});
    for (const auto& x : s.accounts)
        append(body, "ACCOUNT",
               {x.id, x.customerId, x.type, x.status, n(x.balance), n(x.minimumBalance),
                n(x.overdraftLimit)});
    for (const auto& x : s.transactions)
        append(body, "TX",
               {x.id, x.type, x.from, x.to, x.status, x.description, n(x.amount), n(x.timestamp)});
    for (const auto& x : s.loans)
        append(body, "LOAN",
               {x.id, x.customerId, x.accountId, x.status, n(x.principal), n(x.remainingPrincipal),
                n(x.outstanding), n(x.monthlyPayment), n(x.rateBasisPoints), n(x.months)});
    for (const auto& x : s.events)
        append(body, "EVENT",
               {x.id, x.rule, x.accountId, x.transactionId, x.severity, x.status, x.detail,
                n(x.timestamp)});
    for (const auto& x : s.tickets)
        append(body, "TICKET",
               {x.id, x.customerId, x.category, x.status, n(x.priority), n(x.counter),
                n(x.createdAt)});
    for (const auto& x : s.beneficiaries)
        append(body, "BENEFICIARY",
               {x.id, x.ownerCustomerId, x.destinationAccountId, x.nickname, x.status,
                n(x.createdAt)});
    for (const auto& x : s.standingOrders)
        append(body, "STANDING",
               {x.id, x.ownerCustomerId, x.sourceAccountId, x.beneficiaryId, x.status, n(x.amount),
                n(x.intervalDays), n(x.nextRunAt), n(x.createdAt)});
    for (const auto& x : s.fixedDeposits)
        append(body, "FIXEDDEPOSIT",
               {x.id, x.customerId, x.sourceAccountId, x.status, n(x.principal),
                n(x.maturityAmount), n(x.annualRateBasisPoints), n(x.termDays), n(x.openedAt),
                n(x.maturityAt)});
    for (const auto& x : s.debitCards)
        append(body, "DEBITCARD",
               {x.id, x.customerId, x.accountId, x.lastFour, x.status, n(x.dailyLimit),
                n(x.spentToday), n(x.spendDay), n(x.issuedAt)});
    std::string out = "PBANK001";
    put32(out, 3);
    put64(out, body.size());
    out += body;
    put64(out, checksum(body));
    return out;
}
// Does the opposite of encode: checks the magic text, version, length and checksum and then
// rebuilds the State. Old version 1 and 2 files are accepted. Old USER records are converted
// into customers and their passwords and roles are dropped.
State decode(const std::string& b) {
    if (b.size() < 28 || b.substr(0, 8) != "PBANK001")
        throw std::runtime_error("bad magic");
    std::size_t p = 8;
    const auto version = get32(b, p);
    if (version != 1 && version != 2 && version != 3)
        throw std::runtime_error("unsupported version");
    auto len = get64(b, p);
    if (len != b.size() - 28)
        throw std::runtime_error("invalid payload size");
    std::string body = b.substr(20, static_cast<std::size_t>(len));
    p = 20 + static_cast<std::size_t>(len);
    if (get64(b, p) != checksum(body))
        throw std::runtime_error("checksum mismatch");
    State s;
    std::size_t pos = 0;
    std::size_t count = 0;
    bool meta = false;
    // Read the records one by one. Every record type is turned back into its struct below.
    while (pos < body.size()) {
        if (++count > 1000000)
            throw std::runtime_error("too many records");
        std::string type = getString(body, pos);
        auto fieldsCount = get32(body, pos);
        if (fieldsCount > 32)
            throw std::runtime_error("too many fields");
        Fields f;
        for (std::uint32_t i = 0; i < fieldsCount; ++i)
            f.push_back(getString(body, pos));
        auto require = [&](std::size_t wanted) {
            if (f.size() != wanted)
                throw std::runtime_error("bad field count for " + type);
        };
        if (type == "META") {
            require(1);
            if (meta)
                throw std::runtime_error("duplicate meta");
            s.nextId = unsignedNumber(f[0]);
            meta = true;
        } else if (type == "CUSTOMER") {
            require(3);
            s.customers.push_back({f[0], f[1], number(f[2]) != 0});
        }
        // Version 1/2 snapshots stored customer profiles as customer-role records.
        // Import customer identity fields, but deliberately discard credentials and roles.
        else if (type == "USER") {
            require(8);
            if (f[2] == "Customer")
                s.customers.push_back({f[0], f[1], number(f[5]) != 0});
        } else if (type == "ACCOUNT") {
            require(7);
            s.accounts.push_back(
                {f[0], f[1], f[2], f[3], number(f[4]), number(f[5]), number(f[6])});
        } else if (type == "TX") {
            require(8);
            s.transactions.push_back(
                {f[0], f[1], f[2], f[3], f[4], f[5], number(f[6]), number(f[7])});
        } else if (type == "LOAN") {
            require(10);
            s.loans.push_back({f[0], f[1], f[2], f[3], number(f[4]), number(f[5]), number(f[6]),
                               number(f[7]), static_cast<int>(number(f[8])),
                               static_cast<int>(number(f[9]))});
        } else if (type == "EVENT") {
            require(8);
            s.events.push_back({f[0], f[1], f[2], f[3], f[4], f[5], f[6], number(f[7])});
        } else if (type == "TICKET") {
            require(7);
            s.tickets.push_back({f[0], f[1], f[2], f[3], number(f[4]) != 0,
                                 static_cast<int>(number(f[5])), number(f[6])});
        } else if (type == "BENEFICIARY") {
            require(6);
            s.beneficiaries.push_back({f[0], f[1], f[2], f[3], f[4], number(f[5])});
        } else if (type == "STANDING") {
            require(9);
            s.standingOrders.push_back({f[0], f[1], f[2], f[3], f[4], number(f[5]),
                                        static_cast<int>(number(f[6])), number(f[7]),
                                        number(f[8])});
        } else if (type == "FIXEDDEPOSIT") {
            require(10);
            s.fixedDeposits.push_back({f[0], f[1], f[2], f[3], number(f[4]), number(f[5]),
                                       static_cast<int>(number(f[6])),
                                       static_cast<int>(number(f[7])), number(f[8]), number(f[9])});
        } else if (type == "DEBITCARD") {
            require(9);
            s.debitCards.push_back({f[0], f[1], f[2], f[3], f[4], number(f[5]), number(f[6]),
                                    number(f[7]), number(f[8])});
        } else
            throw std::runtime_error("unknown record type");
    }
    if (!meta || s.nextId == 0)
        throw std::runtime_error("missing meta");
    return s;
}
// Reads and checks one file. It returns false for a missing, too big (over 64 MB) or damaged file.
bool read(const std::filesystem::path& p, State& out) {
    try {
        std::error_code ec;
        if (!std::filesystem::exists(p, ec) || ec ||
            std::filesystem::file_size(p, ec) > 64 * 1024 * 1024 || ec)
            return false;
        std::ifstream f(p, std::ios::binary);
        if (!f)
            return false;
        std::string bytes((std::istreambuf_iterator<char>(f)), {});
        if (f.bad())
            return false;
        State parsed = decode(bytes);
        out = std::move(parsed);
        return true;
    } catch (...) {
        return false;
    }
}
// Writes bytes to a file and returns true only if everything was written.
bool writeBytes(const std::filesystem::path& p, const std::string& bytes) {
    std::ofstream f(p, std::ios::binary | std::ios::trunc);
    if (!f)
        return false;
    f.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    f.flush();
    return static_cast<bool>(f);
}
} // namespace
// Sets the file names: the main file, .bak (backup) and .journal (write ahead copy).
Storage::Storage(std::filesystem::path p)
    : primary_(std::move(p)), backup_(primary_.string() + ".bak"),
      journal_(primary_.string() + ".journal") {
}
// Safe save. Order: (1) write and check the journal, (2) write and check a temp file,
// (3) copy the old file to a backup, (4) put the new file in place, (5) remove the journal.
// If the program crashes in the middle, the journal still has the full new state.
Result Storage::save(const State& state) const {
    try {
        auto dir = primary_.parent_path();
        if (!dir.empty())
            std::filesystem::create_directories(dir);
        const auto tmp = std::filesystem::path(primary_.string() + ".tmp");
        const auto journalTmp = std::filesystem::path(journal_.string() + ".tmp");
        const auto prev = std::filesystem::path(primary_.string() + ".previous");
        const auto bytes = encode(state);
        // Refuse to journal a new commit over a damaged primary. Recovery must
        // be explicitly reviewed first.
        if (std::filesystem::exists(primary_)) {
            State existing;
            if (!read(primary_, existing))
                return failure("primary corrupted: recover before saving");
        }

        // Write-ahead snapshot journal: a complete, checksummed candidate state
        // is persisted before the primary snapshot is replaced.
        if (!writeBytes(journalTmp, bytes))
            return failure("journal write failed");
        State journalCheck;
        if (!read(journalTmp, journalCheck))
            return failure("journal validation failed");
        std::error_code ec;
        std::filesystem::remove(journal_, ec);
        ec.clear();
        std::filesystem::rename(journalTmp, journal_, ec);
        if (ec)
            return failure("journal promotion failed: " + ec.message());

        if (!writeBytes(tmp, bytes))
            return failure("temporary snapshot write failed");
        State check;
        if (!read(tmp, check))
            return failure("temporary snapshot validation failed");

        if (std::filesystem::exists(primary_)) {
            std::filesystem::copy_file(primary_, backup_,
                                       std::filesystem::copy_options::overwrite_existing, ec);
            if (ec)
                return failure("backup failed: " + ec.message());
            std::filesystem::remove(prev, ec);
            ec.clear();
            std::filesystem::rename(primary_, prev, ec);
            if (ec)
                return failure("previous rename failed: " + ec.message());
        }
        std::filesystem::rename(tmp, primary_, ec);
        if (ec) {
            std::error_code ignored;
            if (std::filesystem::exists(prev))
                std::filesystem::rename(prev, primary_, ignored);
            return failure("snapshot promotion failed: " + ec.message());
        }
        std::filesystem::remove(prev, ec);
        ec.clear();
        // The primary now contains the journaled state. Removing the journal
        // completes this snapshot cycle; if interrupted before removal, replay is safe.
        std::filesystem::remove(journal_, ec);
        return success("journaled snapshot saved");
    } catch (const std::exception& e) {
        return failure(e.what());
    }
}

// Writes the recovered state as the new main file. The damaged old file is kept as .corrupt.
Result Storage::restore(const State& state) const {
    try {
        auto dir = primary_.parent_path();
        if (!dir.empty())
            std::filesystem::create_directories(dir);
        const auto bytes = encode(state);
        const auto restoreTmp = std::filesystem::path(primary_.string() + ".restore.tmp");
        if (!writeBytes(restoreTmp, bytes))
            return failure("cannot write restored snapshot");
        State check;
        if (!read(restoreTmp, check))
            return failure("restored snapshot validation failed");
        std::error_code ec;
        if (std::filesystem::exists(primary_)) {
            const auto corrupt = std::filesystem::path(primary_.string() + ".corrupt");
            std::filesystem::remove(corrupt, ec);
            ec.clear();
            std::filesystem::rename(primary_, corrupt, ec);
            if (ec)
                return failure("cannot preserve damaged primary: " + ec.message());
        }
        std::filesystem::rename(restoreTmp, primary_, ec);
        if (ec)
            return failure("cannot promote restored snapshot: " + ec.message());
        std::filesystem::remove(journal_, ec);
        return success("recovered snapshot restored; damaged file preserved as .corrupt");
    } catch (const std::exception& e) {
        return failure(e.what());
    }
}
// Loads data when the program starts. It tries the journal first, then the main file,
// then .previous and then the backup. If it had to use a copy, 'recovered' is set to true.
Result Storage::load(State& state, bool& recovered) const {
    recovered = false;
    State candidate;
    // A valid journal always takes precedence: it was written before the
    // corresponding primary snapshot and may represent an interrupted commit.
    State journalState, primaryState;
    const bool journalValid = read(journal_, journalState);
    const bool primaryValid = read(primary_, primaryState);
    if (journalValid) {
        if (primaryValid && encode(journalState) == encode(primaryState)) {
            state = std::move(primaryState);
            std::error_code ignored;
            std::filesystem::remove(journal_, ignored);
            return success("primary snapshot loaded; matching journal cleaned up");
        }
        state = std::move(journalState);
        recovered = true;
        return success("write-ahead journal replayed; review recovery before writes");
    }
    if (primaryValid) {
        state = std::move(primaryState);
        return success("primary snapshot loaded");
    }
    if (read(std::filesystem::path(primary_.string() + ".previous"), candidate)) {
        state = std::move(candidate);
        recovered = true;
        return success("previous snapshot loaded; primary requires repair");
    }
    if (read(backup_, candidate)) {
        state = std::move(candidate);
        recovered = true;
        return success("backup snapshot loaded; primary requires repair");
    }
    if (!std::filesystem::exists(primary_) && !std::filesystem::exists(backup_) &&
        !std::filesystem::exists(std::filesystem::path(primary_.string() + ".previous")) &&
        !std::filesystem::exists(journal_))
        return failure("no snapshot exists");
    return failure("primary, journal and backup are invalid");
}
} // namespace banking
