// MainWindow.h
// Declares the main window of the desktop application (code is in MainWindow.cpp).
#pragma once

#include "banking/BankSystem.h"

#include <QMainWindow>
#include <QStackedWidget>
#include <QTableWidget>
#include <QLineEdit>
#include <QComboBox>
#include <QLabel>
#include <QPushButton>
#include <QWidget>
#include <QVBoxLayout>
#include <QList>
#include <QStringList>
#include <functional>

// The window has a BankSystem (bank_), a stack of pages and the sidebar buttons.
class MainWindow final : public QMainWindow {
  public:
    explicit MainWindow(const QString& dataPath, QWidget* parent = nullptr);

  private:
    banking::BankSystem bank_;
    QStackedWidget* pageStack_ = nullptr;
    QVBoxLayout* sidebarLayout_ = nullptr;
    QLabel* pageTitle_ = nullptr;
    QLabel* recoveryBanner_ = nullptr;
    QList<QPushButton*> navButtons_;
    int currentPage_ = 0;

    void showApplication();
    void notifyResult(const banking::Result& result);
    void setPage(int index);
    QWidget* makePage(const QString& title, const QString& subtitle);
    QWidget* makeCard(const QString& title, const QString& value, const QString& note = {});
    QTableWidget* makeTable(const QStringList& headers);
    void styleTable(QTableWidget* table);
    void addNav(const QString& text, const QString& icon, int pageIndex);
    // Each page has a build function (creates it) and a refresh function (loads data into it).
    void refreshCurrentPage();
    void refreshOverview();
    void refreshCustomers();
    void refreshAccounts();
    void refreshTransactions();
    void refreshLoans();
    void refreshServiceDesk();
    void refreshFraud();
    void refreshAnalytics();
    void refreshMoreBanking();
    // Build functions: they create the widgets and connect the buttons.
    QWidget* buildOverviewPage();
    QWidget* buildCustomersPage();
    QWidget* buildAccountsPage();
    QWidget* buildTransactionsPage();
    QWidget* buildLoansPage();
    QWidget* buildServicePage();
    QWidget* buildFraudPage();
    QWidget* buildAnalyticsPage();
    QWidget* buildMoreBankingPage();
    bool parseMoney(const QString& text, banking::Money& value) const;
};
