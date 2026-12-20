// reliability_test.cpp
// Automatic test for the safety of the system: wrong inputs, balance limits, overflow,
// exports and crash recovery. Each check() prints PASS, and the program stops on the first FAIL.
#include "banking/BankSystem.h"
#include "banking/Exports.h"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>

using namespace banking;
// Stops the test with an error if the condition is false, otherwise prints PASS.
static void check(bool ok, const std::string& label) {
    if (!ok)
        throw std::runtime_error("FAIL: " + label);
    std::cout << "PASS: " << label << '\n';
}
// Reads a whole file into a string (used to check the exported files).
static std::string readAll(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(f), {}};
}

// The test steps run in order. A temporary folder reliability_output is used for the data files.
int main() {
    try {
        const std::string dir = "reliability_output";
        std::filesystem::remove_all(dir);
        std::filesystem::create_directories(dir);
        const std::string data = dir + "/banking.dat";
        BankSystem bank(data);
        check(bank.startup().ok, "initial startup");
        check(bank.createCustomer("CUS-10", "Customer Ten").ok, "customer creation");
        check(!std::filesystem::exists(data + ".journal"),
              "completed commit clears matching journal");
        check(bank.createCustomer("CUS-20", "Customer Twenty").ok, "second customer creation");
        check(bank.createAccount("SAV-10", "CUS-10", "Savings", 2500000, 100000).ok,
              "savings account creation");
        check(bank.createAccount("CUR-20", "CUS-20", "Current", 5000000, 0, 500000).ok,
              "current account creation");
        check(bank.createAccount("CUR-MAX", "CUS-20", "Current", INT64_MAX).ok,
              "maximum-balance test account creation");
        check(!bank.createCustomer("CUS-LOCK", "   ").ok, "blank customer name rejected");
        check(!bank.createCustomer("CUS-NUM", "123456").ok, "numeric-only customer name rejected");
        check(!bank.createCustomer("bad id", "Customer Invalid").ok,
              "invalid customer identifier rejected");
        check(!bank.deposit("CUR-MAX", 1).ok, "balance overflow deposit rejected");
        check(!bank.deposit("SAV-10", 0).ok, "zero deposit rejected");
        check(!bank.deposit("SAV-10", -100).ok, "negative deposit rejected");
        check(!bank.transfer("SAV-10", "SAV-10", 100).ok, "self-transfer rejected");
        check(bank.transfer("SAV-10", "CUR-20", 500000).ok, "transfer posts as one state change");
        const auto transferId = bank.state().transactions.back().id;
        check(bank.withdraw("CUR-20", 5700000).ok,
              "destination balance reduced for reversal boundary test");
        const auto destinationBalance = bank.state().accounts[1].balance;
        check(!bank.reverseTransaction(transferId, "insufficient destination balance").ok,
              "transfer reversal rejected when destination funds are unavailable");
        check(bank.state().accounts[1].balance == destinationBalance,
              "failed reversal leaves destination balance unchanged");
        check(!bank.transfer("SAV-10", "CUR-20", 999999999).ok, "insufficient transfer rejected");
        check(!bank.applyLoan("LN-OVERFLOW", "CUR-20", 1000000, 1200, 12, INT64_MAX, INT64_MAX).ok,
              "loan DTI arithmetic overflow rejected");
        check(bank.applyLoan("LN-10", "CUR-20", 1000000, 1200, 12, 10000000, 1000000).ok,
              "loan application accepted");
        check(bank.approveLoan("LN-10").ok, "loan approval");
        const auto balanceBefore = bank.state().accounts[1].balance;
        check(bank.disburseLoan("LN-10").ok, "loan disbursement");
        check(bank.state().accounts[1].balance == balanceBefore + 1000000,
              "loan disbursement and loan status committed together");
        check(!bank.disburseLoan("LN-10").ok, "duplicate loan disbursement rejected");

        const auto from = std::int64_t(0), to = INT64_MAX;
        check(exportTransactionsCsv(bank.snapshot(), dir + "/transactions.csv", from, to).ok,
              "transaction CSV export");
        check(exportFinancialReportCsv(bank.report(from, to), dir + "/financial_report.csv").ok,
              "financial report CSV export");
        check(exportAccountStatementCsv(bank.snapshot(), "SAV-10", dir + "/statement.csv", from, to)
                  .ok,
              "account statement CSV export");
        check(
            exportAccountStatementHtml(bank.snapshot(), "SAV-10", dir + "/statement.html", from, to)
                .ok,
            "printable HTML statement export");
        check(readAll(dir + "/transactions.csv").find("Transaction ID") != std::string::npos,
              "CSV header written");
        check(readAll(dir + "/financial_report.csv").find("Loan exposure") != std::string::npos,
              "financial report metrics written");
        check(readAll(dir + "/statement.html").find("window.print()") != std::string::npos,
              "print action included in statement");
        check(!exportAccountStatementCsv(bank.snapshot(), "NO-SUCH-ACCOUNT", dir + "/bad.csv").ok,
              "unknown account export rejected");

        check(bank.deposit("CUR-20", 100).ok,
              "single operator can work with any registered account");

        // Simulate interruption after the write-ahead journal was committed but
        // before the primary snapshot was replaced.
        std::filesystem::copy_file(data, data + ".journal",
                                   std::filesystem::copy_options::overwrite_existing);
        {
            std::ofstream damaged(data, std::ios::binary | std::ios::trunc);
            damaged << "INTERRUPTED PRIMARY WRITE";
        }
        BankSystem recovered(data);
        check(recovered.startup().ok, "journal recovery startup");
        check(recovered.recoveryMode(), "journal recovery enters read-only mode");
        check(recovered.repairPrimaryFromRecoveredState().ok,
              "operator restores recovered snapshot");
        check(!recovered.recoveryMode(), "successful repair exits recovery mode");
        check(std::filesystem::exists(data + ".corrupt"),
              "damaged primary preserved for inspection");
        check(recovered.createAccount("SAV-30", "CUS-10", "Savings", 100000, 0).ok,
              "writes allowed after repair");

        check(!recovered.createCustomer("cus-10", "Case Copy").ok,
              "customer ID differing only by case rejected");
        check(!recovered.createAccount("sav-30", "CUS-10", "Savings", 0).ok,
              "account ID differing only by case rejected");
        check(recovered.createAccount("FD-ACC", "CUS-10", "Current", 1000000).ok,
              "deposit account");
        check(recovered.openFixedDeposit("FD-ACC", "FD-9", 1000000, 800, 30).ok, "deposit opened");
        check(!recovered.setAccountStatus("FD-ACC", "Closed").ok,
              "cannot close with active fixed deposit");
        check(recovered.createCustomer("CUS-30", "Loan Customer").ok, "loan customer");
        check(recovered.createAccount("LN-ACC", "CUS-30", "Current", 0).ok, "loan account");
        check(recovered.applyLoan("LN-A", "LN-ACC", 10000000, 1200, 12, 3000000, 0).ok,
              "first loan within limit");
        check(!recovered.applyLoan("LN-B", "LN-ACC", 10000000, 1200, 12, 3000000, 0).ok,
              "second loan counts existing installment");
        check(!recovered.setAccountStatus("LN-ACC", "Closed").ok, "cannot close with open loan");
        std::cout << "ALL RELIABILITY TESTS PASSED\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
