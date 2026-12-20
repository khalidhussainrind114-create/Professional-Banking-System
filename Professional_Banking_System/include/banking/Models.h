// Models.h
// The data structures (records) of the banking system. They only store data and have no logic.
// State at the bottom holds everything that gets saved to the file.
#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include <deque>
#include <ctime>

namespace banking {
// Money is stored as a whole number of paisa (Rs. 1 = 100 paisa) to avoid decimal errors.
using Money = std::int64_t; // integer paisa
// Customer information is stored independently from application access.
// The desktop project uses a single operator workspace and has no login roles.
// A bank customer. This is data only, it is not a login account.
struct Customer {
    std::string id, name;
    bool active = true;
};
// A savings or current account that belongs to one customer (customerId).
struct Account {
    std::string id, customerId, type = "Savings", status = "Active";
    Money balance = 0, minimumBalance = 0, overdraftLimit = 0;
};
// One history record. 'from' or 'to' can be empty (deposit has no from, withdrawal has no to).
struct Transaction {
    std::string id, type, from, to, status, description;
    Money amount = 0;
    std::int64_t timestamp = 0;
};
// A loan with its status (Pending, Approved, Active ...) and the amounts still to pay.
struct Loan {
    std::string id, customerId, accountId, status = "Pending";
    Money principal = 0, remainingPrincipal = 0, outstanding = 0, monthlyPayment = 0;
    int rateBasisPoints = 0, months = 0;
};
// A fraud monitor alert created by one of the fraud rules.
struct SecurityEvent {
    std::string id, rule, accountId, transactionId, severity, status = "Open", detail;
    std::int64_t timestamp = 0;
};
// A customer service ticket. 'priority' tickets are served first.
struct Ticket {
    std::string id, customerId, category, status = "Waiting";
    bool priority = false;
    int counter = 0;
    std::int64_t createdAt = 0;
};
// A saved recipient of money. It must be Verified before transfers are allowed.
struct Beneficiary {
    std::string id, ownerCustomerId, destinationAccountId, nickname, status = "Pending";
    std::int64_t createdAt = 0;
};
// A repeating payment to a beneficiary (intervalDays and nextRunAt tell when it runs).
struct StandingOrder {
    std::string id, ownerCustomerId, sourceAccountId, beneficiaryId, status = "Active";
    Money amount = 0;
    int intervalDays = 30;
    std::int64_t nextRunAt = 0, createdAt = 0;
};
// Money locked for some days. maturityAmount is what is paid at the end.
struct FixedDeposit {
    std::string id, customerId, sourceAccountId, status = "Active";
    Money principal = 0, maturityAmount = 0;
    int annualRateBasisPoints = 0, termDays = 0;
    std::int64_t openedAt = 0, maturityAt = 0;
};
// A simulated debit card with a daily limit and the amount spent today.
struct DebitCard {
    std::string id, customerId, accountId, lastFour, status = "Active";
    Money dailyLimit = 0, spentToday = 0;
    std::int64_t spendDay = 0, issuedAt = 0;
};
// The complete bank data. This whole object is what Storage saves and loads.
struct State {
    std::vector<Customer> customers;
    std::vector<Account> accounts;
    std::vector<Transaction> transactions;
    std::vector<Loan> loans;
    std::vector<SecurityEvent> events;
    std::vector<Ticket> tickets;
    std::vector<Beneficiary> beneficiaries;
    std::vector<StandingOrder> standingOrders;
    std::vector<FixedDeposit> fixedDeposits;
    std::vector<DebitCard> debitCards;
    std::uint64_t nextId = 1;
};
// Result of an operation: ok is true or false and message explains it.
// It can be used directly in an if statement.
struct Result {
    bool ok;
    std::string message;
    explicit operator bool() const {
        return ok;
    }
};
// Quick way to make a successful Result.
inline Result success(std::string s = "OK") {
    return {true, std::move(s)};
}
// Quick way to make a failed Result with an error message.
inline Result failure(std::string s) {
    return {false, std::move(s)};
}
std::string moneyText(Money paisa);
std::int64_t nowSeconds();
} // namespace banking
