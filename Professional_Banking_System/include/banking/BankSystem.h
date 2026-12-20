// BankSystem.h
// Declares the BankSystem class, the service layer used by the screens.
// The functions are written in BankSystem.cpp.
#pragma once
#include "Models.h"
#include "Storage.h"
#include "CircularQueue.h"
#include "dsa/HashTable.h"
#include <string>
namespace banking {
// Totals used by the report: counts of accounts and transactions and the money amounts.
struct Report {
    std::size_t accounts = 0, activeAccounts = 0, transactions = 0, successful = 0, failed = 0,
                activeLoans = 0, openAlerts = 0;
    Money totalBalances = 0, deposits = 0, withdrawals = 0, transfers = 0, loanExposure = 0;
};
// BankSystem keeps the current State and the Storage object.
// Public functions are the banking actions. Private functions are internal helpers.
class BankSystem {
    State state_;
    Storage storage_;
    bool recoveryMode_ = false;
    // ID indexes are rebuilt after load/commit. Vector positions remain valid because
    // records are appended or updated, never reordered by banking operations.
    dsa::HashTable<std::string, std::size_t> customerIds_;
    dsa::HashTable<std::string, std::size_t> accountIds_;
    dsa::HashTable<std::string, std::size_t> transactionIds_;
    dsa::HashTable<std::string, std::size_t> loanIds_;
    dsa::HashTable<std::string, std::size_t> eventIds_;
    dsa::HashTable<std::string, std::size_t> ticketIds_;
    dsa::HashTable<std::string, std::size_t> beneficiaryIds_;
    dsa::HashTable<std::string, std::size_t> standingOrderIds_;
    dsa::HashTable<std::string, std::size_t> fixedDepositIds_;
    dsa::HashTable<std::string, std::size_t> debitCardIds_;
    void rebuildIndexes();
    // Private helpers: commit saves a candidate state, postTransaction is the shared money workflow, scanFraud checks the fraud rules.
    Result commit(const State& candidate);
    Result postTransaction(const std::string& type, const std::string& from, const std::string& to,
                           Money amount, const std::string& description);
    void scanFraud(State& s, const Transaction& t);
    static std::string id(State& s, const std::string& prefix);

  public:
    explicit BankSystem(const std::string& path);
    // Loads the saved data.
    Result startup();
    // Customers and accounts
    Result createCustomer(const std::string& customerId, const std::string& customerName);
    Result createAccount(const std::string& id, const std::string& customerId,
                         const std::string& type, Money initial, Money minimum = 0,
                         Money overdraft = 0);
    Result setAccountStatus(const std::string& accountId, const std::string& status);
    // Core money operations
    Result deposit(const std::string& id, Money amount);
    Result withdraw(const std::string& id, Money amount);
    Result transfer(const std::string& from, const std::string& to, Money amount);
    Result reverseTransaction(const std::string& transactionId, const std::string& reason);
    // Extra services: bills, top-up, beneficiaries, standing orders, fixed deposits, debit cards
    Result payBill(const std::string& accountId, const std::string& biller,
                   const std::string& reference, Money amount);
    Result mobileTopUp(const std::string& accountId, const std::string& mobileNumber, Money amount);
    Result addBeneficiary(const std::string& sourceAccountId,
                          const std::string& destinationAccountId, const std::string& nickname);
    Result setBeneficiaryStatus(const std::string& beneficiaryId, const std::string& status);
    Result transferToBeneficiary(const std::string& sourceAccountId,
                                 const std::string& beneficiaryId, Money amount);
    Result createStandingOrder(const std::string& sourceAccountId, const std::string& beneficiaryId,
                               Money amount, int intervalDays, std::int64_t firstRunAt);
    Result setStandingOrderStatus(const std::string& orderId, const std::string& status);
    Result processDueStandingOrders(std::int64_t asOf);
    Result openFixedDeposit(const std::string& accountId, const std::string& depositId,
                            Money principal, int annualRateBasisPoints, int termDays);
    Result closeFixedDeposit(const std::string& depositId, bool early = false);
    Result issueDebitCard(const std::string& accountId, const std::string& cardId,
                          const std::string& lastFour, Money dailyLimit);
    Result setDebitCardStatus(const std::string& cardId, const std::string& status);
    Result debitCardPurchase(const std::string& cardId, Money amount, const std::string& merchant);
    // Loans
    Result applyLoan(const std::string& loanId, const std::string& accountId, Money principal,
                     int annualRateBasisPoints, int months, Money monthlyIncome,
                     Money monthlyObligations);
    Result approveLoan(const std::string& loanId);
    Result rejectLoan(const std::string& loanId);
    Result disburseLoan(const std::string& loanId);
    Result repayLoan(const std::string& loanId, Money amount);
    // Service desk, alerts and recovery
    Result createTicket(const std::string& customerId, const std::string& category, bool priority);
    Result serveNext(int counter);
    Result finishTicket(int counter);
    Result resolveAlert(const std::string& eventId);
    Result repairPrimaryFromRecoveredState();
    // Report and read-only access to the data (used by the screens to fill tables).
    Report report(std::int64_t from = 0, std::int64_t to = INT64_MAX) const;
    const State& snapshot() const {
        return state_;
    }
    const State& state() const {
        return state_;
    }
    bool recoveryMode() const {
        return recoveryMode_;
    }
};
} // namespace banking
