// main.cpp
// A small console (text) program that only LISTS the saved records.
// The real banking work is done in the Qt desktop application (banking_desktop).
#include "banking/BankSystem.h"
#include <iostream>
#include <string>

using namespace banking;

// Prints OK or ERROR followed by the message of a Result.
void show(const Result& result) {
    std::cout << (result.ok ? "OK: " : "ERROR: ") << result.message << '\n';
}

// Prints the summary report numbers.
void printReport(const Report& report) {
    std::cout << "Customer records are available with the customers command\n"
              << "Accounts: " << report.accounts << " (active " << report.activeAccounts << ")\n"
              << "Balances: " << moneyText(report.totalBalances) << "\n"
              << "Transactions: " << report.transactions << " (success " << report.successful
              << ", failed " << report.failed << ")\n"
              << "Deposits: " << moneyText(report.deposits) << "\n"
              << "Withdrawals: " << moneyText(report.withdrawals) << "\n"
              << "Transfers: " << moneyText(report.transfers) << "\n"
              << "Active loans: " << report.activeLoans << "\n"
              << "Loan exposure: " << moneyText(report.loanExposure) << "\n"
              << "Open security alerts: " << report.openAlerts << '\n';
}

// Starts the system and then reads commands (report, customers, accounts ...) until exit.
int main(int argc, char** argv) {
    const std::string path = argc > 1 ? argv[1] : "data/banking.dat";
    BankSystem bank(path);
    const Result started = bank.startup();
    show(started);
    if (!started)
        return 1;

    std::cout
        << "Professional Banking Simulation (single-operator CLI)\n"
        << "Commands: report, customers, accounts, transactions, loans, alerts, tickets, help, exit\n";

    std::string command;
    while (std::cout << "> " && std::getline(std::cin, command)) {
        if (command == "exit" || command == "quit")
            break;
        if (command == "report") {
            printReport(bank.report());
        } else if (command == "customers") {
            for (const auto& customer : bank.state().customers)
                std::cout << customer.id << "  " << customer.name << '\n';
        } else if (command == "accounts") {
            for (const auto& account : bank.state().accounts)
                std::cout << account.id << "  " << account.customerId << "  " << account.type
                          << "  " << account.status << "  " << moneyText(account.balance) << '\n';
        } else if (command == "transactions") {
            for (const auto& transaction : bank.state().transactions)
                std::cout << transaction.id << "  " << transaction.type << "  "
                          << transaction.status << "  " << moneyText(transaction.amount) << '\n';
        } else if (command == "loans") {
            for (const auto& loan : bank.state().loans)
                std::cout << loan.id << "  " << loan.status << "  " << moneyText(loan.outstanding)
                          << '\n';
        } else if (command == "alerts") {
            for (const auto& event : bank.state().events)
                std::cout << event.id << "  " << event.rule << "  " << event.status << '\n';
        } else if (command == "tickets") {
            for (const auto& ticket : bank.state().tickets)
                std::cout << ticket.id << "  " << ticket.customerId << "  " << ticket.category
                          << "  " << ticket.status << '\n';
        } else if (command == "help") {
            std::cout
                << "This read-only CLI lists saved records. Use the Qt desktop application for banking workflows.\n";
        } else {
            std::cout << "Unknown command; type help\n";
        }
    }
    return 0;
}
