#include "banking/BankSystem.h"
#include "banking/Validation.h"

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
    const std::string folder = "validation_output";
    try {
        std::filesystem::remove_all(folder);
        std::filesystem::create_directories(folder);
        BankSystem bank(folder + "/banking.dat");
        check(bank.startup().ok, "validation test bank starts");

        check(validation::identifier("CUS-1001"), "identifier accepts a standard ID");
        check(validation::identifier("A_1"), "identifier accepts an internal underscore");
        check(!validation::identifier("_CUS-1001"), "identifier rejects a leading special character");
        check(!validation::identifier("CUS-1001-"), "identifier rejects a trailing special character");
        check(!validation::identifier("CUS 1001"), "identifier rejects embedded spaces");
        check(validation::customerName("Ayesha O'Neil"), "name accepts apostrophes and spaces");
        check(!validation::customerName("123456"), "name rejects digits-only input");
        check(!validation::customerName("Ali@Name"), "name rejects unrelated special symbols");
        check(validation::printableText("ABC Services & Co.", 80), "free text accepts common special characters");
        check(!validation::printableText("Bad\nText", 80), "free text rejects line breaks");
        check(validation::reference("INV-2026/001"), "reference accepts common separators");
        check(!validation::reference("INV 2026 001"), "reference rejects spaces");
        check(validation::mobileNumber("+923001234567"), "mobile accepts optional leading plus");
        check(!validation::mobileNumber("03A001234567"), "mobile rejects alphabetic characters");
        check(!validation::mobileNumber("12345"), "mobile rejects too few digits");

        check(bank.createCustomer("CUS-VAL-1", "Ayesha O'Neil").ok,
              "backend accepts a correctly formatted customer name");
        check(!bank.createCustomer("_CUS-VAL-2", "Ali Khan").ok,
              "backend rejects a malformed customer ID");
        check(!bank.createCustomer("CUS-VAL-3", "123456").ok,
              "backend rejects a digits-only customer name");
        check(bank.createAccount("ACC-VAL-1", "CUS-VAL-1", "Current", 10000000).ok,
              "valid account data is accepted");
        check(!bank.payBill("ACC-VAL-1", "Utility Co.", "INV 2026 001", 10000).ok,
              "bill reference rejects spaces");
        check(bank.payBill("ACC-VAL-1", "Utility & Services", "INV-2026/001", 10000).ok,
              "bill payment accepts valid reference punctuation");
        check(!bank.mobileTopUp("ACC-VAL-1", "03A001234567", 10000).ok,
              "backend rejects a mobile number containing letters");
        check(bank.mobileTopUp("ACC-VAL-1", "+923001234567", 10000).ok,
              "backend accepts a valid mobile number");
        check(!bank.createTicket("CUS-VAL-1", "Bad\nCategory", false).ok,
              "ticket category rejects control characters");
        check(bank.createTicket("CUS-VAL-1", "Account statement / balance inquiry", false).ok,
              "ticket description accepts punctuation and spaces");
        check(!bank.serveNext(0).ok, "service desk rejects a zero counter number");
        check(!bank.finishTicket(-1).ok, "service desk rejects a negative counter number");

        std::filesystem::remove_all(folder);
        std::cout << "ALL VALIDATION TESTS PASSED\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
