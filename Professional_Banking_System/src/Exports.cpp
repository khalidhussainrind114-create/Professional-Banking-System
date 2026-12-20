// Exports.cpp
// Creates CSV files (for Excel) and a printable HTML statement from the bank data.
#include "banking/Exports.h"
#include <algorithm>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <vector>

namespace banking {
namespace {
// Puts a value in quotes for a CSV file and doubles any quote inside it.
std::string csv(const std::string& value) {
    std::string out = "\"";
    for (char c : value) {
        if (c == '\"')
            out += "\"\"";
        else
            out += c;
    }
    out += "\"";
    return out;
}
// Converts seconds to readable local time like 2026-12-17 10:30:00.
std::string timestamp(std::int64_t value) {
    std::time_t raw = static_cast<std::time_t>(value);
    std::tm tm{};
#ifdef _WIN32
    localtime_s(&tm, &raw);
#else
    localtime_r(&raw, &tm);
#endif
    std::ostringstream out;
    out << std::put_time(&tm, "%Y-%m-%d %H:%M:%S");
    return out.str();
}
// Replaces special characters (&, <, >, quotes) so text is safe inside an HTML page.
std::string html(const std::string& value) {
    std::string out;
    for (char c : value) {
        switch (c) {
        case '&':
            out += "&amp;";
            break;
        case '<':
            out += "&lt;";
            break;
        case '>':
            out += "&gt;";
            break;
        case '\"':
            out += "&quot;";
            break;
        case '\'':
            out += "&#39;";
            break;
        default:
            out += c;
        }
    }
    return out;
}
// Finds an account by id for the statement export.
const Account* account(const State& s, const std::string& id) {
    auto it = std::find_if(s.accounts.begin(), s.accounts.end(), [&](const Account& a) {
        return a.id == id;
    });
    return it == s.accounts.end() ? nullptr : &*it;
}
// Collects the transactions of one account inside a date range, oldest first.
std::vector<const Transaction*> history(const State& s, const std::string& id, std::int64_t from,
                                        std::int64_t to) {
    std::vector<const Transaction*> rows;
    for (const auto& t : s.transactions)
        if (t.timestamp >= from && t.timestamp <= to && (t.from == id || t.to == id))
            rows.push_back(&t);
    std::stable_sort(rows.begin(), rows.end(), [](auto a, auto b) {
        return a->timestamp < b->timestamp;
    });
    return rows;
}
// Writes the finished text to a file and says if it worked.
bool writeText(const std::string& path, const std::string& content) {
    std::ofstream f(path, std::ios::binary | std::ios::trunc);
    if (!f)
        return false;
    f << content;
    f.flush();
    return static_cast<bool>(f);
}
} // namespace

// Exports the summary numbers (accounts, deposits, loan exposure and so on) as CSV.
Result exportFinancialReportCsv(const Report& r, const std::string& path) {
    std::ostringstream out;
    out << "Metric,Value,Description\r\n";
    out << csv("Total accounts") << ',' << r.accounts << ','
        << csv("Accounts registered in the current snapshot") << "\r\n";
    out << csv("Active accounts") << ',' << r.activeAccounts << ','
        << csv("Accounts with Active status") << "\r\n";
    out << csv("Transactions in selected period") << ',' << r.transactions << ','
        << csv("Successful and failed transaction records") << "\r\n";
    out << csv("Successful transactions") << ',' << r.successful << ','
        << csv("Transactions completed successfully") << "\r\n";
    out << csv("Failed transactions") << ',' << r.failed << ','
        << csv("Transactions rejected by validation") << "\r\n";
    out << csv("Total account balances") << ',' << csv(moneyText(r.totalBalances)) << ','
        << csv("Current sum of account balances") << "\r\n";
    out << csv("Deposits") << ',' << csv(moneyText(r.deposits)) << ','
        << csv("Successful deposits in selected period") << "\r\n";
    out << csv("Withdrawals") << ',' << csv(moneyText(r.withdrawals)) << ','
        << csv("Successful withdrawals in selected period") << "\r\n";
    out << csv("Transfers") << ',' << csv(moneyText(r.transfers)) << ','
        << csv("Successful transfers; not bank revenue") << "\r\n";
    out << csv("Loan exposure") << ',' << csv(moneyText(r.loanExposure)) << ','
        << csv("Outstanding active/defaulted loan amount") << "\r\n";
    out << csv("Open security alerts") << ',' << r.openAlerts << ','
        << csv("Alerts awaiting administrative resolution") << "\r\n";
    return writeText(path, out.str()) ? success("financial report CSV exported")
                                      : failure("cannot write financial report CSV");
}

// Exports all transactions in the selected period as CSV.
Result exportTransactionsCsv(const State& state, const std::string& path, std::int64_t from,
                             std::int64_t to) {
    if (from > to)
        return failure("invalid date range");
    std::ostringstream out;
    out << "Transaction ID,Type,From Account,To Account,Status,Amount (PKR),Timestamp,Description\r\n";
    std::vector<const Transaction*> rows;
    for (const auto& t : state.transactions)
        if (t.timestamp >= from && t.timestamp <= to)
            rows.push_back(&t);
    std::stable_sort(rows.begin(), rows.end(), [](auto a, auto b) {
        return a->timestamp < b->timestamp;
    });
    for (const auto* t : rows)
        out << csv(t->id) << ',' << csv(t->type) << ',' << csv(t->from) << ',' << csv(t->to) << ','
            << csv(t->status) << ',' << csv(moneyText(t->amount)) << ','
            << csv(timestamp(t->timestamp)) << ',' << csv(t->description) << "\r\n";
    return writeText(path, out.str()) ? success("transaction CSV exported")
                                      : failure("cannot write transaction CSV");
}

// Exports the statement of one account (debit or credit for each row) as CSV.
Result exportAccountStatementCsv(const State& state, const std::string& accountId,
                                 const std::string& path, std::int64_t from, std::int64_t to) {
    if (from > to)
        return failure("invalid date range");
    const auto* a = account(state, accountId);
    if (!a)
        return failure("account not found");
    std::ostringstream out;
    out << "Account ID,Customer ID,Type,Status,Current Balance\r\n"
        << csv(a->id) << ',' << csv(a->customerId) << ',' << csv(a->type) << ',' << csv(a->status)
        << ',' << csv(moneyText(a->balance)) << "\r\n\r\n";
    out << "Transaction ID,Type,Debit/Credit,Amount (PKR),Status,Timestamp,Description\r\n";
    for (const auto* t : history(state, accountId, from, to)) {
        const bool debit = t->from == accountId;
        const std::string direction = debit ? "Debit" : "Credit";
        out << csv(t->id) << ',' << csv(t->type) << ',' << csv(direction) << ','
            << csv(moneyText(t->amount)) << ',' << csv(t->status) << ','
            << csv(timestamp(t->timestamp)) << ',' << csv(t->description) << "\r\n";
    }
    return writeText(path, out.str()) ? success("account statement CSV exported")
                                      : failure("cannot write account statement CSV");
}

// Creates a printable HTML statement. It has a Print button that opens the browser print dialog.
Result exportAccountStatementHtml(const State& state, const std::string& accountId,
                                  const std::string& path, std::int64_t from, std::int64_t to) {
    if (from > to)
        return failure("invalid date range");
    const auto* a = account(state, accountId);
    if (!a)
        return failure("account not found");
    std::ostringstream out;
    out << "<!doctype html><html><head><meta charset=\"utf-8\"><title>Account Statement</title><style>body{font:14px Arial,sans-serif;color:#182235;margin:36px}h1{margin-bottom:4px}.muted{color:#65738a}.summary{display:flex;gap:28px;margin:24px 0;padding:16px;background:#f2f6fb}table{width:100%;border-collapse:collapse;margin-top:18px}th,td{padding:10px;border-bottom:1px solid #dce3ec;text-align:left}th{background:#edf2f8}@media print{body{margin:12mm}.no-print{display:none}}</style></head><body>";
    out << "<button class=\"no-print\" onclick=\"window.print()\">Print statement</button><h1>Account Statement</h1><div class=\"muted\">Educational Banking Simulation</div>";
    out << "<div class=\"summary\"><div><b>Account</b><br>" << html(a->id)
        << "</div><div><b>Customer</b><br>" << html(a->customerId)
        << "</div><div><b>Type / Status</b><br>" << html(a->type) << " / " << html(a->status)
        << "</div><div><b>Current balance</b><br>" << html(moneyText(a->balance)) << "</div></div>";
    out << "<table><thead><tr><th>Date</th><th>Reference</th><th>Type</th><th>Debit / Credit</th><th>Amount</th><th>Status</th><th>Description</th></tr></thead><tbody>";
    for (const auto* t : history(state, accountId, from, to)) {
        bool debit = t->from == accountId;
        out << "<tr><td>" << html(timestamp(t->timestamp)) << "</td><td>" << html(t->id)
            << "</td><td>" << html(t->type) << "</td><td>" << (debit ? "Debit" : "Credit")
            << "</td><td>" << html(moneyText(t->amount)) << "</td><td>" << html(t->status)
            << "</td><td>" << html(t->description) << "</td></tr>";
    }
    out << "</tbody></table><p class=\"muted\">This statement reflects the current stored account balance and recorded transactions within the selected period. It is an educational simulation document.</p></body></html>";
    return writeText(path, out.str()) ? success("printable HTML statement exported")
                                      : failure("cannot write HTML statement");
}
} // namespace banking
