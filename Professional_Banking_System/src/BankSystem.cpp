// BankSystem.cpp
// This file is the "brain" of our banking project. Every banking rule is checked here
// (customers, accounts, deposit, withdraw, transfer, loans, cards, tickets and so on).
// The screen (Qt) only collects input and calls these functions, and every function
// returns a Result object that says if it worked (ok) and gives a message.
#include "banking/BankSystem.h"
#include "banking/Validation.h"
#include <algorithm>
#include <cmath>
#include <cctype>
#include <ctime>
#include <iomanip>
#include <limits>
#include <sstream>
#include <unordered_set>
namespace banking {
// Returns the current time as seconds since 1970. We use it as the timestamp of every record.
std::int64_t nowSeconds() {
    return static_cast<std::int64_t>(std::time(nullptr));
}
// Converts money stored in paisa (a whole number) into text like "Rs. 25.50".
// Money is kept as an integer so we never get floating point rounding errors.
// The magnitude trick is used so that even the smallest negative number does not overflow.
std::string moneyText(Money x) {
    std::uint64_t mag =
        x < 0 ? static_cast<std::uint64_t>(-(x + 1)) + 1 : static_cast<std::uint64_t>(x);
    std::ostringstream s;
    if (x < 0)
        s << '-';
    s << "Rs. " << mag / 100 << '.' << std::setw(2) << std::setfill('0') << mag % 100;
    return s.str();
}
// Helper functions below are only used inside this file (anonymous namespace).
namespace {
// Looks up an existing record through the custom hash index in expected O(1) time.
// Candidate states can contain a just-appended record not yet present in the committed index;
// the fallback checks that uncommon case without changing the banking transaction workflow.
template <class T>
T* findById(std::vector<T>& list, const std::string& id,
            dsa::HashTable<std::string, std::size_t>& index) {
    if (const auto* position = index.find(id)) {
        if (*position < list.size() && list[*position].id == id)
            return &list[*position];
    }
    auto it = std::find_if(list.begin(), list.end(), [&](const T& item) {
        return item.id == id;
    });
    return it == list.end() ? nullptr : &*it;
}

template <class T>
const T* findById(const std::vector<T>& list, const std::string& id,
                  const dsa::HashTable<std::string, std::size_t>& index) {
    if (const auto* position = index.find(id)) {
        if (*position < list.size() && list[*position].id == id)
            return &list[*position];
    }
    auto it = std::find_if(list.begin(), list.end(), [&](const T& item) {
        return item.id == id;
    });
    return it == list.end() ? nullptr : &*it;
}

template <class T>
dsa::HashTable<std::string, std::size_t> buildIdIndex(const std::vector<T>& records) {
    dsa::HashTable<std::string, std::size_t> index(records.size());
    for (std::size_t i = 0; i < records.size(); ++i)
        index.insertOrAssign(records[i].id, i);
    return index;
}
// Adds two money values safely. If a + b would go past the int64 limit it returns false
// instead of overflowing, so the caller can reject the operation.
bool plusSafe(Money a, Money b, Money& out) {
    if (b > 0 && a > INT64_MAX - b)
        return false;
    if (b < 0 && a < INT64_MIN - b)
        return false;
    out = a + b;
    return true;
}
// Compares two ids ignoring upper/lower case, so CUS-1 and cus-1 count as the same id.
bool sameIdIgnoringCase(const std::string& a, const std::string& b) {
    return a.size() == b.size() &&
           std::equal(a.begin(), a.end(), b.begin(), [](unsigned char x, unsigned char y) {
               return std::tolower(x) == std::tolower(y);
           });
}
// Removes spaces from the start and end of a string.
std::string trimText(const std::string& value) {
    return validation::trim(value);
}
bool validIdentifier(const std::string& value) {
    return validation::identifier(value);
}
bool validCustomerName(const std::string& value) {
    return validation::customerName(value);
}
bool validMobileNumber(const std::string& value) {
    return validation::mobileNumber(value);
}
} // namespace
// Constructor. It only gives the data file path to the Storage object.
BankSystem::BankSystem(const std::string& path) : storage_(path) {
}
// Loads saved data from the file when the program starts.
// If there is no file yet, it starts with an empty system. If the data came from a
// backup or journal, recovery mode is turned on so nothing is changed until it is repaired.
Result BankSystem::startup() {
    bool restored = false;
    auto r = storage_.load(state_, restored);
    if (r) {
        recoveryMode_ = restored;
        rebuildIndexes();
        return r;
    }
    if (r.message == "no snapshot exists") {
        state_ = State{};
        recoveryMode_ = false;
        rebuildIndexes();
        return success("new empty system");
    }
    return r;
}
// Saves a new candidate state. All operations first change a COPY of the data and call
// commit(). The real state_ is replaced only if saving succeeds, so a failed save can never
// leave half-finished changes. Writes are blocked while recovery mode is on.
Result BankSystem::commit(const State& candidate) {
    if (recoveryMode_)
        return failure("recovery mode: repair primary before making changes");
    auto r = storage_.save(candidate);
    if (r) {
        state_ = candidate;
        rebuildIndexes();
    }
    return r;
}

// Rebuild all secondary ID indexes after loading or committing a state snapshot.
// The source-of-truth records remain in vectors for persistence and sequential reporting.
void BankSystem::rebuildIndexes() {
    customerIds_ = buildIdIndex(state_.customers);
    accountIds_ = buildIdIndex(state_.accounts);
    transactionIds_ = buildIdIndex(state_.transactions);
    loanIds_ = buildIdIndex(state_.loans);
    eventIds_ = buildIdIndex(state_.events);
    ticketIds_ = buildIdIndex(state_.tickets);
    beneficiaryIds_ = buildIdIndex(state_.beneficiaries);
    standingOrderIds_ = buildIdIndex(state_.standingOrders);
    fixedDepositIds_ = buildIdIndex(state_.fixedDeposits);
    debitCardIds_ = buildIdIndex(state_.debitCards);
}
// Makes a new unique id like TX-5 by using and then increasing the nextId counter.
std::string BankSystem::id(State& s, const std::string& prefix) {
    return prefix + "-" + std::to_string(s.nextId++);
}
// Adds a new customer after checking the id format, the name and that the id is not already used.
Result BankSystem::createCustomer(const std::string& customerId, const std::string& customerName) {
    const std::string cleanId = trimText(customerId), cleanName = trimText(customerName);
    if (!validIdentifier(cleanId))
        return failure("customer ID must contain 1-40 letters/digits; hyphens or underscores are allowed inside (example: CUS-1001)");
    if (!validCustomerName(cleanName))
        return failure("customer name must contain letters; spaces, dots, apostrophes and hyphens are allowed (example: O'Neil Ali)");
    for (const auto& c : state_.customers)
        if (sameIdIgnoringCase(c.id, cleanId))
            return failure("duplicate customer ID");
    State candidate = state_;
    candidate.customers.push_back({cleanId, cleanName, true});
    return commit(candidate);
}
// Opens a Savings or Current account for an existing active customer.
// It checks the id, the account type, that amounts are not negative and that a savings
// account starts with at least its minimum balance.
Result BankSystem::createAccount(const std::string& id, const std::string& customerId,
                                 const std::string& type, Money initial, Money minimum,
                                 Money overdraft) {
    if (!validIdentifier(id))
        return failure("account ID must contain 1-40 letters/digits; use hyphens or underscores only inside (example: ACC-1001)");
    if (!validIdentifier(customerId))
        return failure("customer ID must contain 1-40 letters/digits; use hyphens or underscores only inside (example: CUS-1001)");
    if (initial < 0 || minimum < 0 || overdraft < 0)
        return failure("opening balance, minimum balance and overdraft limit must be zero or greater; enter amounts like 1,250.50");
    if (type != "Savings" && type != "Current")
        return failure("account type must be Savings or Current");
    if (type == "Savings" && initial < minimum)
        return failure("opening balance must be at least the minimum balance for a Savings account");
    Money initialAvailable = 0;
    if (type == "Current" && !plusSafe(initial, overdraft, initialAvailable))
        return failure("opening balance plus overdraft limit is too large; lower one of the amounts");
    for (const auto& a : state_.accounts)
        if (sameIdIgnoringCase(a.id, id))
            return failure("duplicate account ID");
    const auto* customer = findById(state_.customers, customerId, customerIds_);
    if (!customer || !customer->active)
        return failure("active customer does not exist");
    State candidate = state_;
    candidate.accounts.push_back({id, customerId, type, "Active", initial, minimum, overdraft});
    return commit(candidate);
}
// Changes an account status (Active, Frozen or Closed).
// An account can be closed only when its balance is zero and it has no active fixed deposit or open loan.
// A closed account can never be opened again.
Result BankSystem::setAccountStatus(const std::string& id, const std::string& status) {
    if (!validIdentifier(id))
        return failure("account ID must use 1-40 letters/digits with internal hyphens or underscores (example: ACC-1001)");
    if (status != "Active" && status != "Frozen" && status != "Closed")
        return failure("invalid status");
    State s = state_;
    auto* a = findById(s.accounts, id, accountIds_);
    if (!a)
        return failure("account not found");
    if (a->status == "Closed" && status != "Closed")
        return failure("closed accounts cannot reopen");
    if (status == "Closed" && a->balance != 0)
        return failure("close requires zero balance");
    if (status == "Closed") {
        for (const auto& d : s.fixedDeposits)
            if (d.sourceAccountId == id && d.status == "Active")
                return failure("close the active fixed deposit first");
        for (const auto& l : s.loans)
            if (l.accountId == id && (l.status == "Pending" || l.status == "Approved" ||
                                      l.status == "Active" || l.status == "Defaulted"))
                return failure("account has an open loan");
    }
    a->status = status;
    return commit(s);
}
// Simple rule based fraud monitor. It runs after every transaction and creates an alert for:
// HIGH_VALUE (Rs. 500,000 or more), REPEATED_FAILURE (3 failed attempts in 10 minutes),
// FROZEN_ACTIVITY (failed attempt on a frozen account) and RAPID_OUTGOING
// (5 outgoing payments in 10 minutes). An alert is only a hint, it is not proof of fraud.
void BankSystem::scanFraud(State& s, const Transaction& t) {
    auto alert = [&](const std::string& rule, const std::string& acct, const std::string& severity,
                     const std::string& detail) {
        for (const auto& e : s.events)
            if (e.rule == rule && e.transactionId == t.id && e.accountId == acct)
                return;
        SecurityEvent e;
        e.id = id(s, "SEC");
        e.rule = rule;
        e.accountId = acct;
        e.transactionId = t.id;
        e.severity = severity;
        e.detail = detail;
        e.timestamp = t.timestamp;
        s.events.push_back(e);
    };
    if (t.status == "Success" && t.amount >= 50000000)
        alert("HIGH_VALUE", t.from.empty() ? t.to : t.from, "High", "Transaction >= Rs. 500,000");
    if (t.status == "Failed" && !t.from.empty()) {
        int failures = 0;
        for (const auto& x : s.transactions)
            if (x.status == "Failed" && x.from == t.from && x.timestamp >= t.timestamp - 600 &&
                x.timestamp <= t.timestamp)
                ++failures;
        if (failures >= 3)
            alert("REPEATED_FAILURE", t.from, "High",
                  "At least three failed transactions within ten minutes");
        const auto* a = findById(s.accounts, t.from, accountIds_);
        if (a && a->status == "Frozen")
            alert("FROZEN_ACTIVITY", t.from, "Medium", "Attempt involving frozen account");
    }
    if (t.status == "Success" &&
        (t.type == "Withdrawal" || t.type == "Transfer" || t.type == "BillPayment" ||
         t.type == "MobileTopUp" || t.type == "StandingOrder" || t.type == "CardPurchase")) {
        int rapid = 0;
        for (const auto& x : s.transactions)
            if (x.status == "Success" && x.from == t.from &&
                (x.type == "Withdrawal" || x.type == "Transfer" || x.type == "BillPayment" ||
                 x.type == "MobileTopUp" || x.type == "StandingOrder" ||
                 x.type == "CardPurchase") &&
                x.timestamp >= t.timestamp - 600 && x.timestamp <= t.timestamp)
                ++rapid;
        if (rapid >= 5)
            alert("RAPID_OUTGOING", t.from, "Medium",
                  "At least five outgoing transactions within ten minutes");
    }
}
// The main transaction workflow. Deposit, withdraw, transfer, bill payment and mobile
// top-up all pass through here (objective 2 of our project). Steps:
// 1. validate the type, amount, accounts and their status
// 2. check the available funds (savings keeps its minimum balance, current may use the overdraft)
// 3. check that the destination balance will not overflow
// 4. change the balances on a copy, add the history record, run the fraud scan and commit once.
// Failed attempts are also recorded in the history.
Result BankSystem::postTransaction(const std::string& type, const std::string& from,
                                   const std::string& to, Money amount,
                                   const std::string& description) {
    // All deposit, withdrawal and transfer requests pass through this single
    // workflow so account ownership, active status, positive amounts and funds
    // checks are applied consistently before any balance is changed.
    if (type != "Deposit" && type != "Withdrawal" && type != "Transfer" && type != "BillPayment" &&
        type != "MobileTopUp")
        return failure("invalid transaction type");
    if ((type == "Deposit" && !validIdentifier(to)) ||
        (type != "Deposit" && !validIdentifier(from)) ||
        ((type == "Deposit" || type == "Transfer") && !validIdentifier(to)))
        return failure("account ID must use 1-40 letters/digits with internal hyphens or underscores (example: ACC-1001)");
    State s = state_;
    auto* src = from.empty() ? nullptr : findById(s.accounts, from, accountIds_);
    auto* dst = to.empty() ? nullptr : findById(s.accounts, to, accountIds_);
    std::string error;
    Money newBalance = 0;
    if (amount <= 0)
        error = "amount must be positive";
    else if (type == "Transfer" && from == to)
        error = "cannot transfer to same account";
    else if ((type != "Deposit" && !src) || ((type == "Deposit" || type == "Transfer") && !dst))
        error = "account not found";
    else if ((src && src->status != "Active") || (dst && dst->status != "Active"))
        error = "account is not active";
    else if (src) {
        Money available = 0;
        bool validAvailable = false;
        if (src->type == "Savings") {
            validAvailable = src->balance >= src->minimumBalance;
            if (validAvailable)
                available = src->balance - src->minimumBalance;
        } else {
            validAvailable = plusSafe(src->balance, src->overdraftLimit, available);
        }
        if (!validAvailable || amount > available)
            error = "insufficient available funds";
    }
    if (error.empty() && dst && !plusSafe(dst->balance, amount, newBalance))
        error = "balance overflow";
    // Apply the requested balance changes to a copy. The copy is committed once,
    // together with the history record, so a failed save cannot leave half a transfer.
    Transaction t;
    t.id = id(s, "TX");
    t.type = type;
    t.from = from;
    t.to = to;
    t.amount = amount;
    t.timestamp = nowSeconds();
    t.description = description;
    t.status = error.empty() ? "Success" : "Failed";
    if (error.empty()) {
        if (src)
            src->balance -= amount;
        if (dst)
            dst->balance = newBalance;
    }
    s.transactions.push_back(t);
    scanFraud(s, t);
    auto saved = commit(s);
    if (!saved)
        return saved;
    return error.empty() ? success(t.id) : failure(error + " [recorded as " + t.id + "]");
}
// Deposit: money comes into the account (only a To account is needed).
Result BankSystem::deposit(const std::string& id, Money amount) {
    return postTransaction("Deposit", "", id, amount, "Cash deposit");
}
// Withdraw: money goes out of the account (only a From account is needed).
Result BankSystem::withdraw(const std::string& id, Money amount) {
    return postTransaction("Withdrawal", id, "", amount, "Cash withdrawal");
}
// Transfer: money moves from one account to another, so both accounts are needed.
Result BankSystem::transfer(const std::string& from, const std::string& to, Money amount) {
    return postTransaction("Transfer", from, to, amount, "Account transfer");
}
// Reverses an earlier successful transaction. The old record is never deleted.
// A new compensating record is added instead, so the history stays complete.
// A reason is required for the audit trail.
Result BankSystem::reverseTransaction(const std::string& transactionId, const std::string& reason) {

    if (!validIdentifier(transactionId) || !validation::printableText(reason, 160))
        return failure("transaction ID must use letters/digits/hyphens/underscores; audit reason must contain 1-160 printable characters (example: Customer requested correction)");
    const auto* original = findById(state_.transactions, transactionId, transactionIds_);
    if (!original || original->status != "Success")
        return failure("successful original transaction not found");
    if (original->type != "Deposit" && original->type != "Withdrawal" &&
        original->type != "Transfer" && original->type != "BillPayment" &&
        original->type != "MobileTopUp")
        return failure("this transaction type is not eligible for reversal");
    for (const auto& t : state_.transactions)
        if (t.type == "Reversal" &&
            t.description.find("Original " + transactionId + " |") != std::string::npos)
            return failure("transaction has already been reversed");
    if (original->amount <= 0)
        return failure("original transaction amount is invalid");
    State candidate = state_;
    std::string debitId, creditId;
    if (original->type == "Deposit")
        debitId = original->to;
    else if (original->type == "Transfer") {
        debitId = original->to;
        creditId = original->from;
    } else
        creditId = original->from;
    auto* debit = debitId.empty() ? nullptr : findById(candidate.accounts, debitId, accountIds_);
    auto* credit = creditId.empty() ? nullptr : findById(candidate.accounts, creditId, accountIds_);
    if ((!debitId.empty() && !debit) || (!creditId.empty() && !credit))
        return failure("linked account no longer exists");
    if ((debit && debit->status != "Active") || (credit && credit->status != "Active"))
        return failure("linked account must be active to reverse");
    if (debit) {
        Money available = 0;
        bool valid = false;
        if (debit->type == "Savings") {
            valid = debit->balance >= debit->minimumBalance;
            if (valid)
                available = debit->balance - debit->minimumBalance;
        } else
            valid = plusSafe(debit->balance, debit->overdraftLimit, available);
        if (!valid || original->amount > available)
            return failure("reversal would exceed available funds in the credited account");
        debit->balance -= original->amount;
    }
    if (credit) {
        Money next = 0;
        if (!plusSafe(credit->balance, original->amount, next))
            return failure("reversal would overflow the original source account");
        credit->balance = next;
    }
    Transaction reversal;
    reversal.id = id(candidate, "TX");
    reversal.type = "Reversal";
    reversal.from = debitId;
    reversal.to = creditId;
    reversal.amount = original->amount;
    reversal.status = "Success";
    reversal.timestamp = nowSeconds();
    reversal.description =
        "Original " + transactionId + " | Reversed by operator | Reason: " + trimText(reason);
    candidate.transactions.push_back(reversal);
    return commit(candidate);
}
// Pays a utility bill from an account. The biller name and reference must not be empty.
Result BankSystem::payBill(const std::string& accountId, const std::string& biller,
                           const std::string& reference, Money amount) {
    const std::string cleanBiller = trimText(biller), cleanReference = trimText(reference);
    if (!validation::printableText(cleanBiller, 80) || !validation::reference(cleanReference))
        return failure("biller must contain 1-80 printable characters; reference must contain 1-80 letters/digits and may use . _ / # - (example: INV-2026/001)");
    return postTransaction("BillPayment", accountId, "", amount,
                           "Bill payment: " + cleanBiller + " | Ref: " + cleanReference);
}
// Buys mobile balance from an account. The mobile number is validated first.
Result BankSystem::mobileTopUp(const std::string& accountId, const std::string& mobileNumber,
                               Money amount) {
    if (!validMobileNumber(mobileNumber))
        return failure("mobile number must contain 7-16 digits with an optional leading + (example: +923001234567)");
    return postTransaction("MobileTopUp", accountId, "", amount, "Mobile top-up: " + mobileNumber);
}
// Creates a loan application with status Pending after checking the rules:
// amount limit, rate 0 to 100%, term 1 to 60 months, minimum income, and that the monthly
// payments stay within 40% of the income. The arithmetic is overflow safe.
Result BankSystem::applyLoan(const std::string& loanId, const std::string& accountId,
                             Money principal, int annualRateBasisPoints, int months, Money income,
                             Money obligations) {
    if (!validIdentifier(accountId))
        return failure("account ID must use 1-40 letters/digits with internal hyphens or underscores (example: ACC-1001)");
    const auto* a = findById(state_.accounts, accountId, accountIds_);
    if (!a || a->status != "Active")
        return failure("active account required");
    if (!validIdentifier(loanId) || findById(state_.loans, loanId, loanIds_))
        return failure(
            "loan ID must use 1-40 letters, digits, hyphens or underscores and must be unique");
    if (principal <= 0 || principal > 500000000 || months < 1 || months > 60 ||
        annualRateBasisPoints < 0 || annualRateBasisPoints > 10000 || income < 3000000 ||
        obligations < 0)
        return failure("loan values are outside policy: principal Rs. 0.01-Rs. 5,000,000; rate 0-100%; term 1-60 months; monthly income at least Rs. 30,000; obligations zero or more");
    const Money maxPrincipal = income > INT64_MAX / 24 ? INT64_MAX : income * 24;
    if (principal > maxPrincipal)
        return failure("loan exceeds 24 months of income");
    long double monthlyRate = static_cast<long double>(annualRateBasisPoints) / 120000.0L;
    long double payment = monthlyRate == 0 ? static_cast<long double>(principal) / months
                                           : static_cast<long double>(principal) * monthlyRate /
                                                 (1.0L - std::pow(1.0L + monthlyRate, -months));
    if (!std::isfinite(static_cast<double>(payment)) ||
        payment > static_cast<long double>(INT64_MAX))
        return failure("invalid installment");
    Money installment = static_cast<Money>(std::ceil(payment));
    Money combinedObligations = 0;
    const Money maxDti = (income / 5) * 2 + ((income % 5) * 2) / 5;
    if (!plusSafe(installment, obligations, combinedObligations))
        return failure("debt-to-income exceeds 40 percent");
    for (const auto& l : state_.loans)
        if (l.customerId == a->customerId && (l.status == "Pending" || l.status == "Approved" ||
                                              l.status == "Active" || l.status == "Defaulted"))
            if (!plusSafe(combinedObligations, l.monthlyPayment, combinedObligations))
                return failure("loan overflow");
    if (combinedObligations > maxDti)
        return failure("debt-to-income exceeds 40 percent");
    Money outstanding = 0;
    if (installment > INT64_MAX / months)
        return failure("loan overflow");
    outstanding = installment * months;
    State s = state_;
    s.loans.push_back({loanId, a->customerId, accountId, "Pending", principal, principal,
                       outstanding, installment, annualRateBasisPoints, months});
    return commit(s);
}
// Approves a loan. Only a Pending loan can be approved.
Result BankSystem::approveLoan(const std::string& loanId) {
    State s = state_;
    auto* l = findById(s.loans, loanId, loanIds_);
    if (!l || l->status != "Pending")
        return failure("pending loan not found");
    l->status = "Approved";
    return commit(s);
}
// Rejects a loan. Only a Pending loan can be rejected.
Result BankSystem::rejectLoan(const std::string& loanId) {
    State s = state_;
    auto* l = findById(s.loans, loanId, loanIds_);
    if (!l || l->status != "Pending")
        return failure("pending loan not found");
    l->status = "Rejected";
    return commit(s);
}
// Puts the approved loan money into the customer account. A loan can be disbursed only once.
Result BankSystem::disburseLoan(const std::string& loanId) {
    State s = state_;
    auto* l = findById(s.loans, loanId, loanIds_);
    if (!l || l->status != "Approved")
        return failure("approved loan not found");
    auto* a = findById(s.accounts, l->accountId, accountIds_);
    if (!a || a->status != "Active")
        return failure("account inactive");
    Money next;
    if (!plusSafe(a->balance, l->principal, next))
        return failure("balance overflow");
    a->balance = next;
    l->status = "Active";
    Transaction t;
    t.id = id(s, "TX");
    t.type = "LoanDisbursement";
    t.to = a->id;
    t.amount = l->principal;
    t.status = "Success";
    t.description = "Loan " + loanId;
    t.timestamp = nowSeconds();
    s.transactions.push_back(t);
    scanFraud(s, t);
    return commit(s);
}
// Takes a repayment from the account and reduces the outstanding loan amount.
Result BankSystem::repayLoan(const std::string& loanId, Money amount) {
    State s = state_;
    auto* l = findById(s.loans, loanId, loanIds_);
    if (!l || l->status != "Active")
        return failure("active loan not found");
    auto* a = findById(s.accounts, l->accountId, accountIds_);
    if (!a || a->status != "Active")
        return failure("account inactive");
    if (amount <= 0 || amount > l->outstanding)
        return failure("invalid repayment");
    Money available = 0;
    bool validAvailable = false;
    if (a->type == "Savings") {
        validAvailable = a->balance >= a->minimumBalance;
        if (validAvailable)
            available = a->balance - a->minimumBalance;
    } else {
        validAvailable = plusSafe(a->balance, a->overdraftLimit, available);
    }
    if (!validAvailable || amount > available)
        return failure("insufficient funds");
    Money interestOutstanding = l->outstanding - l->remainingPrincipal;
    Money interestPaid = std::min(amount, interestOutstanding);
    Money principalPaid = amount - interestPaid;
    a->balance -= amount;
    l->outstanding -= amount;
    l->remainingPrincipal -= principalPaid;
    if (l->outstanding == 0) {
        l->remainingPrincipal = 0;
        l->status = "PaidOff";
    }
    Transaction t;
    t.id = id(s, "TX");
    t.type = "LoanRepayment";
    t.from = a->id;
    t.amount = amount;
    t.status = "Success";
    t.description = "Loan " + loanId;
    t.timestamp = nowSeconds();
    s.transactions.push_back(t);
    scanFraud(s, t);
    return commit(s);
}

// Saves a recipient (payee) for a source account. It starts as Pending until verified.
Result BankSystem::addBeneficiary(const std::string& sourceAccountId,
                                  const std::string& destinationAccountId,
                                  const std::string& nickname) {

    if (!validIdentifier(sourceAccountId) || !validIdentifier(destinationAccountId))
        return failure("account IDs must use 1-40 letters/digits; internal hyphens or underscores are allowed (example: ACC-1001)");
    const auto* src = findById(state_.accounts, sourceAccountId, accountIds_);
    const auto* dst = findById(state_.accounts, destinationAccountId, accountIds_);
    if (!src || src->status != "Active" || !dst || dst->status != "Active")
        return failure("both source and destination accounts must be active");
    if (src->customerId == dst->customerId)
        return failure("beneficiary must be another customer account");
    const std::string cleanNickname = trimText(nickname);
    if (!validation::printableText(cleanNickname, 60))
        return failure("nickname must contain 1-60 printable characters (example: Family Account)");
    for (const auto& b : state_.beneficiaries)
        if (b.ownerCustomerId == src->customerId &&
            b.destinationAccountId == destinationAccountId && b.status != "Removed")
            return failure("beneficiary already exists");
    State candidate = state_;
    Beneficiary b;
    b.id = id(candidate, "BEN");
    b.ownerCustomerId = src->customerId;
    b.destinationAccountId = destinationAccountId;
    b.nickname = cleanNickname;
    b.createdAt = nowSeconds();
    candidate.beneficiaries.push_back(b);
    auto r = commit(candidate);
    return r ? success(b.id) : r;
}
// Verifies or rejects a beneficiary.
Result BankSystem::setBeneficiaryStatus(const std::string& beneficiaryId,
                                        const std::string& status) {
    if (!validIdentifier(beneficiaryId))
        return failure("beneficiary ID must use 1-40 letters/digits with internal hyphens or underscores (example: BEN-1001)");
    if (status != "Verified" && status != "Rejected" && status != "Removed")
        return failure("invalid beneficiary status");
    State candidate = state_;
    auto* b = findById(candidate.beneficiaries, beneficiaryId, beneficiaryIds_);
    if (!b)
        return failure("beneficiary not found");
    b->status = status;
    return commit(candidate);
}
// Transfers money to a verified beneficiary. The source account must belong to the beneficiary owner.
Result BankSystem::transferToBeneficiary(const std::string& sourceAccountId,
                                         const std::string& beneficiaryId, Money amount) {

    if (!validIdentifier(sourceAccountId) || !validIdentifier(beneficiaryId))
        return failure("source account and beneficiary IDs must use letters/digits with internal hyphens or underscores (examples: ACC-1001, BEN-1001)");
    const auto* source = findById(state_.accounts, sourceAccountId, accountIds_);
    const auto* b = findById(state_.beneficiaries, beneficiaryId, beneficiaryIds_);
    if (!source || !validIdentifier(beneficiaryId) || !b ||
        b->ownerCustomerId != source->customerId || b->status != "Verified")
        return failure("verified beneficiary not available for this source customer");
    return transfer(sourceAccountId, b->destinationAccountId, amount);
}
// Creates a repeating payment to a verified beneficiary (every 1 to 365 days).
Result BankSystem::createStandingOrder(const std::string& sourceAccountId,
                                       const std::string& beneficiaryId, Money amount,
                                       int intervalDays, std::int64_t firstRunAt) {

    if (!validIdentifier(sourceAccountId) || !validIdentifier(beneficiaryId))
        return failure("source account and beneficiary IDs must use letters/digits with internal hyphens or underscores (examples: ACC-1001, BEN-1001)");
    const auto* a = findById(state_.accounts, sourceAccountId, accountIds_);
    const auto* b = findById(state_.beneficiaries, beneficiaryId, beneficiaryIds_);
    if (!a || a->status != "Active" || !b || b->ownerCustomerId != a->customerId ||
        b->status != "Verified")
        return failure("active source account and verified owned beneficiary required");
    if (!validIdentifier(beneficiaryId) || amount <= 0 || intervalDays < 1 || intervalDays > 365 ||
        firstRunAt < nowSeconds())
        return failure("standing order requires a positive amount, interval 1-365 whole days, an active source account, a verified beneficiary and a future first-run date");
    State candidate = state_;
    StandingOrder o;
    o.id = id(candidate, "SO");
    o.ownerCustomerId = a->customerId;
    o.sourceAccountId = sourceAccountId;
    o.beneficiaryId = beneficiaryId;
    o.amount = amount;
    o.intervalDays = intervalDays;
    o.nextRunAt = firstRunAt;
    o.createdAt = nowSeconds();
    candidate.standingOrders.push_back(o);
    auto r = commit(candidate);
    return r ? success(o.id) : r;
}
// Pauses, resumes or cancels a standing order.
Result BankSystem::setStandingOrderStatus(const std::string& orderId, const std::string& status) {
    if (!validIdentifier(orderId) ||
        (status != "Active" && status != "Paused" && status != "Cancelled"))
        return failure("invalid standing order ID or status");
    State candidate = state_;
    auto* o = findById(candidate.standingOrders, orderId, standingOrderIds_);
    if (!o)
        return failure("standing order not found");
    if (o->status == "Cancelled" && status != "Cancelled")
        return failure("cancelled standing order cannot be reactivated");
    o->status = status;
    return commit(candidate);
}
// Runs every active standing order that is due at the given time.
// There is no background timer in this project, the operator presses a button to run it.
Result BankSystem::processDueStandingOrders(std::int64_t asOf) {
    if (asOf < 0)
        return failure("invalid processing timestamp");
    std::vector<std::string> due;
    for (const auto& o : state_.standingOrders)
        if (o.status == "Active" && o.nextRunAt <= asOf)
            due.push_back(o.id);
    int processed = 0;
    for (const auto& oid : due) {
        State c = state_;
        auto* o = findById(c.standingOrders, oid, standingOrderIds_);
        if (!o || o->status != "Active")
            continue;
        auto* b = findById(c.beneficiaries, o->beneficiaryId, beneficiaryIds_);
        auto* src = findById(c.accounts, o->sourceAccountId, accountIds_);
        auto* dst = b ? findById(c.accounts, b->destinationAccountId, accountIds_) : nullptr;
        if (!b || b->status != "Verified" || !src || !dst || src->status != "Active" ||
            dst->status != "Active") {
            o->status = "Paused";
            auto r = commit(c);
            if (!r)
                return r;
            continue;
        }
        Money available = 0;
        bool valid = false;
        if (src->type == "Savings") {
            valid = src->balance >= src->minimumBalance;
            if (valid)
                available = src->balance - src->minimumBalance;
        } else
            valid = plusSafe(src->balance, src->overdraftLimit, available);
        Money nextBalance = 0;
        if (!valid || o->amount <= 0 || o->amount > available ||
            !plusSafe(dst->balance, o->amount, nextBalance)) {
            o->status = "Paused";
            auto r = commit(c);
            if (!r)
                return r;
            continue;
        }
        src->balance -= o->amount;
        dst->balance = nextBalance;
        Transaction tx;
        tx.id = id(c, "TX");
        tx.type = "StandingOrder";
        tx.from = src->id;
        tx.to = dst->id;
        tx.amount = o->amount;
        tx.status = "Success";
        tx.description = "Standing order " + o->id;
        tx.timestamp = asOf;
        c.transactions.push_back(tx);
        scanFraud(c, tx);
        const std::int64_t step = static_cast<std::int64_t>(o->intervalDays) * 86400;
        if (o->intervalDays < 1 || o->nextRunAt > INT64_MAX - step)
            o->status = "Paused";
        else
            o->nextRunAt += step;
        auto r = commit(c);
        if (!r)
            return r;
        ++processed;
    }
    return success("standing orders processed: " + std::to_string(processed));
}
// Locks money from an account for a number of days (30 to 1825) at a yearly rate
// (0 to 3000 basis points, where 100 basis points = 1%). The maturity amount is calculated with a simple formula.
Result BankSystem::openFixedDeposit(const std::string& accountId, const std::string& depositId,
                                    Money principal, int annualRateBasisPoints, int termDays) {

    if (!validIdentifier(accountId) || !validIdentifier(depositId))
        return failure("account and fixed-deposit IDs must use 1-40 letters/digits with internal hyphens or underscores (example: FD-1001)");
    const auto* a = findById(state_.accounts, accountId, accountIds_);
    if (!a || a->status != "Active" || principal <= 0 || !validIdentifier(depositId) ||
        findById(state_.fixedDeposits, depositId, fixedDepositIds_) || annualRateBasisPoints < 0 ||
        annualRateBasisPoints > 3000 || termDays < 30 || termDays > 1825)
        return failure("fixed deposit requires a valid unique ID, an active account, positive principal, annual rate 0-3000 basis points and term 30-1825 days");
    Money available = 0;
    bool valid = false;
    if (a->type == "Savings") {
        valid = a->balance >= a->minimumBalance;
        if (valid)
            available = a->balance - a->minimumBalance;
    } else
        valid = plusSafe(a->balance, a->overdraftLimit, available);
    if (!valid || principal > available)
        return failure("insufficient available funds");
    const long double interest =
        static_cast<long double>(principal) * annualRateBasisPoints * termDays / 3650000.0L;
    if (interest > static_cast<long double>(INT64_MAX - principal))
        return failure("maturity amount overflow");
    Money maturity = principal + static_cast<Money>(std::floor(interest));
    State c = state_;
    auto* source = findById(c.accounts, accountId, accountIds_);
    source->balance -= principal;
    const auto now = nowSeconds();
    FixedDeposit fd;
    fd.id = depositId;
    fd.customerId = a->customerId;
    fd.sourceAccountId = accountId;
    fd.principal = principal;
    fd.maturityAmount = maturity;
    fd.annualRateBasisPoints = annualRateBasisPoints;
    fd.termDays = termDays;
    fd.openedAt = now;
    fd.maturityAt = now + static_cast<std::int64_t>(termDays) * 86400;
    c.fixedDeposits.push_back(fd);
    Transaction tx;
    tx.id = id(c, "TX");
    tx.type = "FixedDepositOpen";
    tx.from = accountId;
    tx.amount = principal;
    tx.status = "Success";
    tx.description = "Fixed deposit " + depositId;
    tx.timestamp = now;
    c.transactions.push_back(tx);
    scanFraud(c, tx);
    return commit(c);
}
// Closes a fixed deposit and pays the money into the account.
// After maturity the full maturity amount is paid. Closing early is allowed only when early is true
// and a 2% penalty is taken from the principal.
Result BankSystem::closeFixedDeposit(const std::string& depositId, bool early) {
    if (!validIdentifier(depositId))
        return failure("fixed-deposit ID must use 1-40 letters/digits with internal hyphens or underscores (example: FD-1001)");
    State c = state_;
    auto* fd = findById(c.fixedDeposits, depositId, fixedDepositIds_);
    if (!fd || fd->status != "Active")
        return failure("active fixed deposit not found");

    const auto now = nowSeconds();
    const bool matured = now >= fd->maturityAt;
    if (!matured && !early)
        return failure("fixed deposit has not matured");
    Money payout = fd->maturityAmount;
    if (!matured) {
        const Money penalty = static_cast<Money>(
            std::floor(static_cast<long double>(fd->principal) * 200 / 10000.0L));
        payout = fd->principal > penalty ? fd->principal - penalty : 0;
    }
    auto* a = findById(c.accounts, fd->sourceAccountId, accountIds_);
    Money next = 0;
    if (!a || a->status != "Active" || !plusSafe(a->balance, payout, next))
        return failure("destination account unavailable or balance overflow");
    a->balance = next;
    fd->status = matured ? "Matured" : "ClosedEarly";
    Transaction tx;
    tx.id = id(c, "TX");
    tx.type = "FixedDepositClose";
    tx.to = a->id;
    tx.amount = payout;
    tx.status = "Success";
    tx.description = "Fixed deposit " + depositId + (matured ? " matured" : " early closure");
    tx.timestamp = now;
    c.transactions.push_back(tx);
    return commit(c);
}
// Creates a simulated debit card. Only the last 4 digits are stored, never a full card number.
Result BankSystem::issueDebitCard(const std::string& accountId, const std::string& cardId,
                                  const std::string& lastFour, Money dailyLimit) {

    if (!validIdentifier(accountId) || !validIdentifier(cardId))
        return failure("account and card IDs must use 1-40 letters/digits with internal hyphens or underscores (example: CARD-1001)");
    const auto* a = findById(state_.accounts, accountId, accountIds_);
    if (!a || a->status != "Active" || !validIdentifier(cardId) ||
        findById(state_.debitCards, cardId, debitCardIds_) || lastFour.size() != 4 ||
        !std::all_of(lastFour.begin(), lastFour.end(),
                     [](unsigned char c) {
                         return std::isdigit(c);
                     }) ||
        dailyLimit <= 0)
        return failure("card requires a valid unique card ID, active account, exactly four numeric digits for the last-four field, and a positive daily limit (example: 25,000.00)");
    State c = state_;
    DebitCard card;
    card.id = cardId;
    card.customerId = a->customerId;
    card.accountId = accountId;
    card.lastFour = lastFour;
    card.dailyLimit = dailyLimit;
    card.issuedAt = nowSeconds();
    c.debitCards.push_back(card);
    return commit(c);
}
// Blocks or unblocks a debit card.
Result BankSystem::setDebitCardStatus(const std::string& cardId, const std::string& status) {
    if (!validIdentifier(cardId) || (status != "Active" && status != "Blocked"))
        return failure("invalid card ID or status");
    State c = state_;
    auto* card = findById(c.debitCards, cardId, debitCardIds_);
    if (!card)
        return failure("card not found");
    card->status = status;
    return commit(c);
}
// Records a card purchase. The card must be active and the daily spending limit must not be crossed.
Result BankSystem::debitCardPurchase(const std::string& cardId, Money amount,
                                     const std::string& merchant) {
    if (!validIdentifier(cardId))
        return failure("card ID must use 1-40 letters/digits with internal hyphens or underscores (example: CARD-1001)");
    State c = state_;
    auto* card = findById(c.debitCards, cardId, debitCardIds_);
    if (!card || card->status != "Active")
        return failure("active debit card not found");

    const std::string cleanMerchant = trimText(merchant);
    if (amount <= 0 || !validation::printableText(cleanMerchant, 80))
        return failure("purchase amount must be positive and merchant must contain 1-80 printable characters (example: ABC Supermarket)");
    const auto today = nowSeconds() / 86400;
    if (card->spendDay != today) {
        card->spendDay = today;
        card->spentToday = 0;
    }
    Money dailyTotal = 0;
    if (!plusSafe(card->spentToday, amount, dailyTotal) || dailyTotal > card->dailyLimit)
        return failure("daily card spending limit exceeded");
    auto* a = findById(c.accounts, card->accountId, accountIds_);
    if (!a || a->status != "Active")
        return failure("linked account inactive");
    Money available = 0;
    bool valid = false;
    if (a->type == "Savings") {
        valid = a->balance >= a->minimumBalance;
        if (valid)
            available = a->balance - a->minimumBalance;
    } else
        valid = plusSafe(a->balance, a->overdraftLimit, available);
    if (!valid || amount > available)
        return failure("insufficient available funds");
    a->balance -= amount;
    card->spentToday = dailyTotal;
    Transaction tx;
    tx.id = id(c, "TX");
    tx.type = "CardPurchase";
    tx.from = a->id;
    tx.amount = amount;
    tx.status = "Success";
    tx.description = "Card ****" + card->lastFour + " at " + cleanMerchant;
    tx.timestamp = nowSeconds();
    c.transactions.push_back(tx);
    scanFraud(c, tx);
    return commit(c);
}

// Adds a customer service ticket. A priority ticket is served before normal tickets.
Result BankSystem::createTicket(const std::string& customerId, const std::string& category,
                                bool priority) {
    if (!validIdentifier(customerId))
        return failure("customer ID must use 1-40 letters/digits with internal hyphens or underscores (example: CUS-1001)");
    const auto* customer = findById(state_.customers, customerId, customerIds_);
    if (!customer || !customer->active)
        return failure("active customer not found");
    const std::string cleanCategory = trimText(category);
    if (!validation::printableText(cleanCategory, 120))
        return failure("ticket category/description must contain 1-120 printable characters (example: Account statement request)");
    State s = state_;
    Ticket t;
    t.id = id(s, "TICKET");
    t.customerId = customerId;
    t.category = cleanCategory;
    t.priority = priority;
    t.createdAt = nowSeconds();
    s.tickets.push_back(t);
    auto r = commit(s);
    return r ? success(t.id) : r;
}
// Calls the next waiting ticket for a counter.
// Two circular queues are filled (priority and regular) and the priority queue is
// emptied first. The counter must not already be busy.
Result BankSystem::serveNext(int counter) {
    if (counter <= 0)
        return failure("invalid counter");
    for (const auto& t : state_.tickets)
        if (t.status == "Serving" && t.counter == counter)
            return failure("counter busy");
    CircularQueue<std::string> priority, regular;
    for (const auto& t : state_.tickets)
        if (t.status == "Waiting") {
            if (t.priority)
                priority.push(t.id);
            else
                regular.push(t.id);
        }
    if (priority.empty() && regular.empty())
        return failure("no waiting tickets");
    std::string next = !priority.empty() ? priority.pop() : regular.pop();
    State s = state_;
    auto* t = findById(s.tickets, next, ticketIds_);
    t->status = "Serving";
    t->counter = counter;
    auto r = commit(s);
    return r ? success(next) : r;
}
// Completes the ticket being served at a counter so the counter becomes free.
Result BankSystem::finishTicket(int counter) {
    if (counter <= 0)
        return failure("counter number must be a positive whole number (example: 1)");
    State s = state_;
    for (auto& t : s.tickets)
        if (t.status == "Serving" && t.counter == counter) {
            t.status = "Completed";
            return commit(s);
        }
    return failure("no active ticket at counter");
}
// Marks a fraud alert as resolved after the operator reviewed it.
Result BankSystem::resolveAlert(const std::string& eventId) {
    if (!validIdentifier(eventId))
        return failure("alert ID must use 1-40 letters/digits with internal hyphens or underscores (example: SEC-1001)");
    State s = state_;
    auto* e = findById(s.events, eventId, eventIds_);
    if (!e)
        return failure("event not found");
    e->status = "Resolved";
    return commit(s);
}
// Used after a crash. It writes the recovered data back into the main file
// (the damaged file is kept as .corrupt) and then turns recovery mode off.
Result BankSystem::repairPrimaryFromRecoveredState() {
    if (!recoveryMode_)
        return failure(
            "not in recovery mode"); // Recovery requires explicit manual preservation of damaged primary.
    auto restored = storage_.restore(state_);
    if (restored)
        recoveryMode_ = false;
    return restored;
}
// Counts accounts, transactions and totals for a period. The Analytics screen and the CSV export use it.
Report BankSystem::report(std::int64_t from, std::int64_t to) const {
    Report r;
    for (const auto& a : state_.accounts) {
        ++r.accounts;
        if (a.status == "Active")
            ++r.activeAccounts;
        Money next = 0;
        if (plusSafe(r.totalBalances, a.balance, next))
            r.totalBalances = next;
    }
    auto apply = [&](const std::string& type, Money amount) {
        Money* bucket = nullptr;
        if (type == "Deposit")
            bucket = &r.deposits;
        else if (type == "Withdrawal" || type == "BillPayment" || type == "MobileTopUp" ||
                 type == "CardPurchase")
            bucket = &r.withdrawals;
        else if (type == "Transfer" || type == "StandingOrder")
            bucket = &r.transfers;
        if (bucket) {
            Money next = 0;
            if (plusSafe(*bucket, amount, next))
                *bucket = next;
        }
    };
    for (const auto& t : state_.transactions) {
        if (t.timestamp < from || t.timestamp > to)
            continue;
        ++r.transactions;
        if (t.status != "Success") {
            ++r.failed;
            continue;
        }
        ++r.successful;
        if (t.type == "Reversal") {
            const std::string prefix = "Original ";
            const auto separator = t.description.find(" |");
            if (t.description.rfind(prefix, 0) == 0 && separator != std::string::npos &&
                separator > prefix.size()) {
                const auto originalId =
                    t.description.substr(prefix.size(), separator - prefix.size());
                const auto* original = findById(state_.transactions, originalId, transactionIds_);
                if (original && original->status == "Success" && t.amount > 0)
                    apply(original->type, -t.amount);
            }
        } else
            apply(t.type, t.amount);
    }
    for (const auto& l : state_.loans)
        if (l.status == "Active" || l.status == "Defaulted") {
            ++r.activeLoans;
            Money next = 0;
            if (plusSafe(r.loanExposure, l.outstanding, next))
                r.loanExposure = next;
        }
    for (const auto& e : state_.events)
        if (e.status == "Open")
            ++r.openAlerts;
    return r;
}
} // namespace banking
