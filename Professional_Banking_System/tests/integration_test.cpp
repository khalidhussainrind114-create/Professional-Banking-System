#include "banking/BankSystem.h"

#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>

using namespace banking;

static void check(bool condition, const std::string& label) {
    if (!condition)
        throw std::runtime_error("FAIL: " + label);
    std::cout << "PASS: " << label << '\n';
}

int main() {
    try {
        const std::string folder = "integration_output";
        std::filesystem::remove_all(folder);
        std::filesystem::create_directories(folder);
        const std::string file = folder + "/banking.dat";

        BankSystem bank(file);
        check(bank.startup().ok, "bank starts with an empty data file");
        check(bank.createCustomer("CUS-001", "Ali Khan").ok, "customer is created");
        check(bank.createCustomer("CUS-002", "Sara Noor").ok, "second customer is created");
        check(bank.createAccount("SAV-001", "CUS-001", "Savings", 1000000, 100000).ok,
              "savings account is created");
        check(bank.createAccount("CUR-002", "CUS-002", "Current", 500000).ok,
              "current account is created");

        check(bank.deposit("SAV-001", 250000).ok, "deposit succeeds");
        check(bank.withdraw("SAV-001", 100000).ok, "withdrawal succeeds");
        check(bank.transfer("SAV-001", "CUR-002", 300000).ok, "account-to-account transfer succeeds");
        check(bank.state().accounts[0].balance == 850000, "source account balance is correct");
        check(bank.state().accounts[1].balance == 800000, "destination account balance is correct");
        check(bank.state().transactions.size() == 3, "all successful operations create history entries");
        check(!bank.transfer("SAV-001", "SAV-001", 100).ok, "self-transfer is rejected");
        check(!bank.withdraw("SAV-001", 99999999).ok, "withdrawal beyond available funds is rejected");

        const std::size_t savedTransactionCount = bank.state().transactions.size();
        BankSystem reopened(file);
        check(reopened.startup().ok, "saved state is loaded by a new application instance");
        check(reopened.state().customers.size() == 2 && reopened.state().accounts.size() == 2,
              "saved customer and account records are preserved");
        check(reopened.state().transactions.size() == savedTransactionCount,
              "saved transaction history is preserved");
        std::filesystem::remove_all(folder);
        std::cout << "ALL INTEGRATION TESTS PASSED\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
