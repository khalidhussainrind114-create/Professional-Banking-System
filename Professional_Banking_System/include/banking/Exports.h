// Exports.h
// Functions that write CSV and HTML files (code is in Exports.cpp).
#pragma once
#include "BankSystem.h"
#include <string>

namespace banking {
Result exportFinancialReportCsv(const Report& report, const std::string& path);
Result exportTransactionsCsv(const State& state, const std::string& path, std::int64_t from = 0,
                             std::int64_t to = INT64_MAX);
Result exportAccountStatementCsv(const State& state, const std::string& accountId,
                                 const std::string& path, std::int64_t from = 0,
                                 std::int64_t to = INT64_MAX);
Result exportAccountStatementHtml(const State& state, const std::string& accountId,
                                  const std::string& path, std::int64_t from = 0,
                                  std::int64_t to = INT64_MAX);
} // namespace banking
