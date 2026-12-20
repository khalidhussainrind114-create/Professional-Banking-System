#include "banking/gui/MainWindow.h"
#include "banking/Exports.h"
#include "banking/dsa/RecordIndex.h"

#include <QAbstractItemView>
#include <QCheckBox>
#include <QDateTimeEdit>
#include <QDateTime>
#include <QFormLayout>
#include <QFrame>
#include <QGridLayout>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QMessageBox>
#include <QScrollArea>
#include <QSpacerItem>
#include <QVBoxLayout>
#include <QInputDialog>
#include <QFileDialog>
#include <QDesktopServices>
#include <QUrl>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QShortcut>
#include <QKeySequence>
#include <limits>
#include <optional>
#include <algorithm>
#include <cmath>
#include <vector>

using namespace banking;

// MainWindow.cpp
// All the screens of the Qt desktop application. Each page has a build function (draws the page
// and connects the buttons) and a refresh function (fills the table with data).
// Every button calls a BankSystem function and shows its Result message.
// The functions in this anonymous namespace are small helpers for the whole file.
namespace {
// Common validation feedback: every invalid field tells the operator the required
// format and shows a concrete example instead of only saying "invalid input".
bool validatePattern(QWidget* parent, QLineEdit* input, const QString& fieldName,
                     const QString& pattern, const QString& expected,
                     const QString& example, bool required = true) {
    const QString value = input->text().trimmed();
    if (value.isEmpty() && !required)
        return true;
    if (value.isEmpty() || !QRegularExpression(pattern).match(value).hasMatch()) {
        const QString message = value.isEmpty()
            ? QString("%1 is required.\n\nExpected: %2\nExample: %3")
                  .arg(fieldName, expected, example)
            : QString("Your input for %1 is not in the correct format.\n\nExpected: %2\nExample: %3")
                  .arg(fieldName, expected, example);
        QMessageBox::warning(parent, "Check your input", message);
        input->setFocus();
        input->selectAll();
        return false;
    }
    return true;
}

bool validateIdentifier(QWidget* parent, QLineEdit* input, const QString& fieldName) {
    return validatePattern(parent, input, fieldName,
                           QStringLiteral("^[A-Za-z0-9](?:[A-Za-z0-9_-]{0,38}[A-Za-z0-9])?$"),
                           "1-40 letters or digits; hyphens and underscores are allowed inside",
                           "CUS-1001");
}
bool validatePersonName(QWidget* parent, QLineEdit* input, const QString& fieldName,
                        int maximum = 80) {
    return validatePattern(parent, input, fieldName,
                           QStringLiteral("^[\\p{L}\\p{M}][\\p{L}\\p{M} .'-]{0,%1}$")
                               .arg(maximum - 1),
                           QString("1-%1 letters; spaces, dots, apostrophes and hyphens are allowed")
                               .arg(maximum),
                           "Muhammad Ali / O'Neil / Abdul-Salam");
}
bool validateFreeText(QWidget* parent, QLineEdit* input, const QString& fieldName,
                      int maximum = 80) {
    return validatePattern(parent, input, fieldName,
                           QStringLiteral("^[^\\x00-\\x1F\\x7F]{1,%1}$").arg(maximum),
                           QString("1-%1 printable characters; punctuation and spaces are allowed")
                               .arg(maximum),
                           "ABC Services & Co.");
}
bool validateReference(QWidget* parent, QLineEdit* input, const QString& fieldName) {
    return validatePattern(parent, input, fieldName,
                           QStringLiteral("^[A-Za-z0-9][A-Za-z0-9._/#-]{0,78}[A-Za-z0-9]$|^[A-Za-z0-9]$"),
                           "1-80 letters/digits; . _ / # and - are allowed inside",
                           "INV-2026/001");
}
bool validateMobile(QWidget* parent, QLineEdit* input, const QString& fieldName) {
    return validatePattern(parent, input, fieldName, QStringLiteral("^\\+?[0-9]{7,16}$"),
                           "7-16 digits with an optional + at the beginning",
                           "+923001234567");
}
bool validateMoneyFormat(QWidget* parent, QLineEdit* input, const QString& fieldName,
                          bool required = true) {
    return validatePattern(parent, input, fieldName,
                           QStringLiteral("^(?:[0-9]{1,12}|[0-9]{1,3}(?:,[0-9]{3}){1,3})(?:\\.[0-9]{1,2})?$"),
                           "digits with optional correct thousands commas and up to 2 decimal places",
                           "1250.50 or 1,250.50", required);
}
bool validateIntegerRange(QWidget* parent, QLineEdit* input, const QString& fieldName,
                          int minimum, int maximum) {
    bool ok = false;
    const int value = input->text().trimmed().toInt(&ok);
    if (!ok || value < minimum || value > maximum) {
        QMessageBox::warning(parent, "Check your input",
                             QString("%1 must be a whole number from %2 to %3.\n\nExample: %4")
                                 .arg(fieldName).arg(minimum).arg(maximum).arg(minimum));
        input->setFocus();
        input->selectAll();
        return false;
    }
    return true;
}
bool validateRateRange(QWidget* parent, QLineEdit* input, const QString& fieldName,
                        double minimum, double maximum) {
    const QString raw = input->text().trimmed();
    static const QRegularExpression ratePattern(
        QStringLiteral("^(?:100(?:\\.0{1,2})?|(?:[0-9]|[1-9][0-9]?)(?:\\.[0-9]{1,2})?)$"));
    bool ok = false;
    const double value = raw.toDouble(&ok);
    if (!ratePattern.match(raw).hasMatch() || !ok || !std::isfinite(value) ||
        value < minimum || value > maximum) {
        QMessageBox::warning(parent, "Check your input",
                             QString("%1 must be a number from %2 to %3, with up to 2 decimal places.\n\nExample: 12 or 12.50")
                                 .arg(fieldName).arg(minimum).arg(maximum));
        input->setFocus();
        input->selectAll();
        return false;
    }
    return true;
}

// Creates a label. The css class decides how it looks in theme.qss.
QLabel* makeText(const QString& text, const QString& cssClass = {}) {
    auto* label = new QLabel(text);
    if (!cssClass.isEmpty())
        label->setProperty("class", cssClass);
    label->setWordWrap(true);
    label->setTextInteractionFlags(Qt::TextSelectableByMouse);
    return label;
}
// Creates a button with a style class (normal, danger and so on).
QPushButton* makeButton(const QString& text, const QString& cssClass = "primaryButton") {
    auto* button = new QPushButton(text);
    button->setProperty("class", cssClass);
    button->setCursor(Qt::PointingHandCursor);
    button->setAccessibleName(text);
    button->setAccessibleDescription(text + " action");
    button->setMinimumHeight(40);
    return button;
}
// Creates a text box with a placeholder and a clear (x) button.
QLineEdit* makeInput(const QString& placeholder) {
    auto* input = new QLineEdit;
    input->setPlaceholderText(placeholder);
    input->setAccessibleName(placeholder);
    input->setClearButtonEnabled(true);
    input->setMinimumHeight(42);
    input->setMaxLength(120);
    // Generic text fields may contain normal Unicode text and punctuation, but
    // cannot contain control characters or grow without a practical limit.
    input->setValidator(new QRegularExpressionValidator(
        QRegularExpression(QStringLiteral("^[^\\x00-\\x1F\\x7F]{0,120}$")), input));
    return input;
}
// Input rule for IDs: only letters, digits, hyphen and underscore, maximum 40 characters.
void setIdentifierInput(QLineEdit* input) {
    input->setMaxLength(40);
    input->setValidator(new QRegularExpressionValidator(
        QRegularExpression(QStringLiteral("^[A-Za-z0-9](?:[A-Za-z0-9_-]{0,38}[A-Za-z0-9])?$")), input));
    input->setToolTip("Format: 1-40 letters/digits; use hyphens or underscores only inside. Example: CUS-1001");
}
// Input rule for names: letters, spaces, apostrophe, dot and hyphen, up to 80 characters.
void setNameInput(QLineEdit* input, int maxLength = 80) {
    // Names accept Unicode letters, combining marks, spaces and common name
    // punctuation; digits and control characters are not accepted.
    input->setMaxLength(maxLength);
    input->setValidator(new QRegularExpressionValidator(
        QRegularExpression(
            QStringLiteral("^[\\p{L}\\p{M}][\\p{L}\\p{M} .'-]{0,%1}$").arg(maxLength - 1)),
        input));
    input->setToolTip(QString("Format: letters with spaces, dots, apostrophes or hyphens; maximum %1 characters. Example: Muhammad Ali").arg(maxLength));
}
// Input rule for money: plain digits or correct commas, and at most 2 decimal places.
void setMoneyInput(QLineEdit* input) {
    input->setMaxLength(18);
    input->setValidator(new QRegularExpressionValidator(
        QRegularExpression(
            QStringLiteral("^(?:[0-9]{0,12}|[0-9]{1,3}(?:,[0-9]{3}){1,3})(?:\\.[0-9]{0,2})?$")),
        input));
    input->setToolTip("Format: digits, optional correctly grouped commas, maximum 2 decimal places. Example: 1,250.50");
}
// Input rule for whole numbers: digits only (default maximum 12 digits).
void setIntegerInput(QLineEdit* input, int maxDigits = 12) {
    input->setMaxLength(maxDigits);
    input->setValidator(new QRegularExpressionValidator(
        QRegularExpression(QStringLiteral("^[0-9]{0,%1}$").arg(maxDigits)), input));
    input->setToolTip(QString("Whole numbers only; maximum %1 digits. Example: 30").arg(maxDigits));
}
// Input rule for percent: from 0 to 100 with up to 2 decimals.
void setRateInput(QLineEdit* input) {
    input->setMaxLength(6);
    input->setValidator(new QRegularExpressionValidator(
        QRegularExpression(QStringLiteral("^(?:|100(?:\\.0{0,2})?|[0-9]{0,2}(?:\\.[0-9]{0,2})?)$")),
        input));
    input->setToolTip("Percentage from 0 to 100; up to 2 decimal places. Example: 12.50");
}
// Input rule for mobile numbers: optional + and up to 16 digits.
void setMobileInput(QLineEdit* input) {
    // The optional plus sign is a prefix, not part of the 7-16 digit count.
    input->setMaxLength(17);
    input->setValidator(new QRegularExpressionValidator(
        QRegularExpression(QStringLiteral("^\\+?[0-9]{0,16}$")), input));
    input->setToolTip("7-16 digits, with an optional leading +. Example: +923001234567");
}
// Input rule for the card last four digits: only 4 digits.
void setFreeTextInput(QLineEdit* input, int maxLength = 80) {
    input->setMaxLength(maxLength);
    input->setValidator(new QRegularExpressionValidator(
        QRegularExpression(QStringLiteral("^[^\\x00-\\x1F\\x7F]{0,%1}$").arg(maxLength)), input));
    input->setToolTip(QString("Enter 1-%1 printable characters. Spaces and punctuation are allowed. Example: ABC Services & Co.").arg(maxLength));
}
void setReferenceInput(QLineEdit* input) {
    input->setMaxLength(80);
    input->setValidator(new QRegularExpressionValidator(
        QRegularExpression(QStringLiteral("^[A-Za-z0-9][A-Za-z0-9._/#-]{0,78}[A-Za-z0-9]$|^[A-Za-z0-9]$")), input));
    input->setToolTip("Reference: letters/digits with . _ / # - allowed inside. Example: INV-2026/001");
}
void setLastFourInput(QLineEdit* input) {
    input->setMaxLength(4);
    input->setValidator(
        new QRegularExpressionValidator(QRegularExpression(QStringLiteral("^[0-9]{0,4}$")), input));
    input->setToolTip("Enter exactly four digits. Example: 4821");
}
// Builds the search box, the sort dropdown and the Find record button used above the tables.
QHBoxLayout* makeRecordToolbar(QWidget* parent, const QString& searchName,
                               const QString& placeholder, const QString& sortName,
                               const QStringList& sortOptions, QLineEdit*& search,
                               QComboBox*& sort) {
    auto* toolbar = new QHBoxLayout;
    search = makeInput(placeholder);
    search->setObjectName(searchName);
    search->setToolTip("Enter an exact record key, then press Enter or choose Find.");
    sort = new QComboBox(parent);
    sort->setObjectName(sortName);
    sort->setAccessibleName("Sort records by");
    sort->addItems(sortOptions);
    auto* find = makeButton("Find record", "secondaryButton");
    QObject::connect(find, &QPushButton::clicked, search, &QLineEdit::returnPressed);
    toolbar->addWidget(search, 1);
    toolbar->addWidget(sort);
    toolbar->addWidget(find);
    return toolbar;
}
// Pads digit runs so that TX-2 sorts before TX-10.
// Makes a sort key where numbers inside text are padded with zeros.
// So TX-2 comes before TX-10 (normal text sorting would put TX-10 first).
std::string naturalKey(const std::string& value) {
    std::string key, digits;
    auto flush = [&]() {
        if (digits.empty())
            return;
        if (digits.size() < 20)
            key.append(20 - digits.size(), '0');
        key += digits;
        digits.clear();
    };
    for (char c : value) {
        if (c >= '0' && c <= '9')
            digits += c;
        else {
            flush();
            key += c;
        }
    }
    flush();
    return key;
}
// Formats a timestamp as dd MMM yyyy, hh:mm AM/PM for the tables.
QString timeText(std::int64_t timestamp) {
    return QDateTime::fromSecsSinceEpoch(timestamp).toString("dd MMM yyyy, hh:mm AP");
}
// Match the backend's available-funds rule when showing the account table.
// A missing value signals an invalid or overflowing account configuration.
std::optional<Money> availableBalanceForDisplay(const Account& account) {
    if (account.type == "Savings") {
        if (account.balance < account.minimumBalance)
            return std::nullopt;
        return account.balance - account.minimumBalance;
    }
    if (account.overdraftLimit < 0 ||
        account.balance > std::numeric_limits<Money>::max() - account.overdraftLimit) {
        return std::nullopt;
    }
    return account.balance + account.overdraftLimit;
}
// Creates one read-only table cell.
QTableWidgetItem* cell(const QString& value) {
    auto* item = new QTableWidgetItem(value);
    item->setFlags(item->flags() & ~Qt::ItemIsEditable);
    return item;
}
// Removes all rows from a table before it is filled again.
void clearRows(QTableWidget* table) {
    table->setRowCount(0);
}
// Adds one row of text values to the end of a table.
void appendRow(QTableWidget* table, const QStringList& values) {
    const int row = table->rowCount();
    table->insertRow(row);
    for (int col = 0; col < values.size(); ++col)
        table->setItem(row, col, cell(values[col]));
}
// Creates a thin horizontal line used between sections.
QFrame* separator() {
    auto* line = new QFrame;
    line->setFrameShape(QFrame::HLine);
    line->setProperty("class", "separator");
    return line;
}
} // namespace

// Constructor. Sets the window title and size, opens the bank data (startup) and builds the screen.
// If the data file cannot be loaded, an error message box is shown.
MainWindow::MainWindow(const QString& dataPath, QWidget* parent)
    : QMainWindow(parent), bank_(dataPath.toStdString()) {
    setWindowTitle("Aurelia | Professional Banking System");
    setAccessibleName("Aurelia Professional Banking System");
    setAccessibleDescription(
        "Single-operator desktop banking simulation with customer, account and transaction management.");
    resize(1440, 900);
    setMinimumSize(1120, 720);
    const Result started = bank_.startup();
    if (!started) {
        QMessageBox::critical(this, "Storage initialization failed",
                              QString::fromStdString(started.message));
    }
    showApplication();
}

// Converts what the user typed in rupees (like 1,250.50) into paisa for the backend.
// Only digits or correct comma grouping are allowed, and the amount must not overflow.
bool MainWindow::parseMoney(const QString& text, Money& value) const {
    // Currency inputs are parsed to integer paisa, never floating-point money.
    // Validating comma grouping before removal prevents malformed entries from
    // being silently interpreted as a different amount.
    const QString raw = text.trimmed();
    // Accept either plain digits or correctly grouped thousands separators.
    // Reject malformed grouping such as "1,2,3" instead of silently stripping commas.
    static const QRegularExpression pattern(
        R"(^(?:\d{1,12}|\d{1,3}(?:,\d{3}){1,3})(?:\.\d{1,2})?$)");
    if (!pattern.match(raw).hasMatch())
        return false;
    const QString cleaned = raw;
    const QStringList parts = cleaned.split('.');
    bool ok = false;
    QString wholeText = parts[0];
    wholeText.remove(',');
    const qlonglong whole = wholeText.toLongLong(&ok);
    if (!ok || whole > (std::numeric_limits<Money>::max() / 100))
        return false;
    int fractional = 0;
    if (parts.size() == 2) {
        QString decimals = parts[1];
        if (decimals.size() == 1)
            decimals += '0';
        fractional = decimals.toInt(&ok);
        if (!ok)
            return false;
    }
    value = static_cast<Money>(whole) * 100 + fractional;
    return true;
}

// Shows the Result of an action in a message box. If it succeeded, the page is refreshed.
void MainWindow::notifyResult(const Result& result) {
    if (result.ok)
        QMessageBox::information(this, "Completed", QString::fromStdString(result.message));
    else
        QMessageBox::warning(this, "Action could not be completed",
                             QString::fromStdString(result.message));
    if (result.ok)
        refreshCurrentPage();
}

// Builds the main layout: the left menu (sidebar) and the stack of all pages.
void MainWindow::showApplication() {
    auto* root = new QWidget;
    root->setObjectName("appRoot");
    auto* layout = new QHBoxLayout(root);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    auto* sidebar = new QFrame;
    sidebar->setObjectName("sidebar");
    sidebar->setFixedWidth(238);
    auto* side = new QVBoxLayout(sidebar);
    sidebarLayout_ = side;
    side->setContentsMargins(18, 24, 18, 20);
    side->setSpacing(8);
    side->addWidget(makeText("AURELIA", "sidebarBrand"));
    side->addWidget(makeText("FINANCIAL WORKSPACE", "sidebarCaption"));
    side->addSpacing(24);
    side->addWidget(makeText("BANKING OPERATIONS", "navSection"));

    pageStack_ = new QStackedWidget;
    navButtons_.clear();
    addNav("Overview", "◈", 0);
    addNav("Customers", "◎", 1);
    addNav("Accounts", "▤", 2);
    addNav("Transactions", "⇄", 3);
    addNav("Loans", "▱", 4);
    addNav("Service desk", "◷", 5);
    addNav("Fraud monitor", "⌁", 6);
    addNav("Analytics", "▥", 7);
    addNav("More banking", "✦", 8);

    auto addScrollable = [this](QWidget* page) {
        auto* scroll = new QScrollArea;
        scroll->setWidgetResizable(true);
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->setWidget(page);
        scroll->viewport()->setAutoFillBackground(false);
        page->setAutoFillBackground(false);
        pageStack_->addWidget(scroll);
    };
    addScrollable(buildOverviewPage());
    addScrollable(buildCustomersPage());
    addScrollable(buildAccountsPage());
    addScrollable(buildTransactionsPage());
    addScrollable(buildLoansPage());
    addScrollable(buildServicePage());
    addScrollable(buildFraudPage());
    addScrollable(buildAnalyticsPage());
    addScrollable(buildMoreBankingPage());

    // Alt+1 through Alt+9 provide keyboard access to each workspace page.
    for (int i = 0; i < navButtons_.size(); ++i) {
        auto* shortcut = new QShortcut(QKeySequence(QString("Alt+%1").arg(i + 1)), this);
        shortcut->setContext(Qt::WindowShortcut);
        QObject::connect(shortcut, &QShortcut::activated, this, [this, i]() {
            setPage(i);
        });
    }

    side->addStretch();
    side->addWidget(separator());
    side->addWidget(makeText("SINGLE-OPERATOR MODE", "sidebarCaption"));
    side->addWidget(
        makeText("Customer records are managed separately from application access.", "mutedText"));

    auto* content = new QWidget;
    auto* contentLayout = new QVBoxLayout(content);
    contentLayout->setContentsMargins(30, 24, 30, 28);
    contentLayout->setSpacing(16);
    auto* topbar = new QHBoxLayout;
    auto* titleBox = new QVBoxLayout;
    pageTitle_ = makeText("Overview", "pageTitle");
    titleBox->addWidget(pageTitle_);
    titleBox->addWidget(makeText("Banking records, validated transactions and operational insights",
                                 "pageSubtitle"));
    topbar->addLayout(titleBox);
    topbar->addStretch();
    topbar->addWidget(makeText("DESKTOP BANKING SIMULATION", "topUser"));
    contentLayout->addLayout(topbar);
    recoveryBanner_ =
        makeText("RECOVERY MODE  •  READ-ONLY UNTIL DATA IS REPAIRED", "warningBanner");
    recoveryBanner_->setVisible(bank_.recoveryMode());
    contentLayout->addWidget(recoveryBanner_);
    auto* repair = makeButton("Repair data from recovery copy", "dangerButton");
    repair->setVisible(bank_.recoveryMode());
    contentLayout->addWidget(repair, 0, Qt::AlignLeft);
    QObject::connect(repair, &QPushButton::clicked, this, [this, repair]() {
        if (QMessageBox::question(this, "Repair data",
                                  "Restore the recovered records to the main data file?") !=
            QMessageBox::Yes)
            return;
        const Result result = bank_.repairPrimaryFromRecoveredState();
        notifyResult(result);
        if (result) {
            repair->hide();
            recoveryBanner_->hide();
        }
    });
    contentLayout->addWidget(pageStack_, 1);

    layout->addWidget(sidebar);
    layout->addWidget(content, 1);
    setCentralWidget(root);
    setPage(0);
}

// Adds one button to the sidebar. Clicking it opens that page.
void MainWindow::addNav(const QString& text, const QString& icon, int pageIndex) {
    auto* button = new QPushButton(icon + "    " + text);
    button->setProperty("class", "navButton");
    button->setCheckable(true);
    button->setCursor(Qt::PointingHandCursor);
    button->setAccessibleName(text);
    button->setAccessibleDescription("Open the " + text + " workspace page.");
    button->setMinimumHeight(42);
    if (sidebarLayout_)
        sidebarLayout_->addWidget(button);
    navButtons_.append(button);
    QObject::connect(button, &QPushButton::clicked, this, [this, pageIndex]() {
        setPage(pageIndex);
    });
}

// Opens page number index, highlights its menu button, sets the page title and refreshes the table data.
void MainWindow::setPage(int index) {
    if (!pageStack_ || index < 0 || index >= pageStack_->count())
        return;
    currentPage_ = index;
    pageStack_->setCurrentIndex(index);
    for (int i = 0; i < navButtons_.size(); ++i) {
        navButtons_[i]->setChecked(i == index);
        navButtons_[i]->setAccessibleDescription((i == index ? "Current page. " : "Open page. ") +
                                                 navButtons_[i]->text().section("    ", 1));
    }
    static const QStringList titles = {"Overview",      "Customers", "Accounts",
                                       "Transactions",  "Loans",     "Service desk",
                                       "Fraud monitor", "Analytics", "More banking"};
    if (pageTitle_)
        pageTitle_->setText(titles.value(index));
    refreshCurrentPage();
}

// Creates the empty page frame with a title and subtitle.
QWidget* MainWindow::makePage(const QString& title, const QString& subtitle) {
    auto* page = new QWidget;
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 4, 0, 0);
    layout->setSpacing(16);
    layout->addWidget(makeText(title, "sectionTitle"));
    layout->addWidget(makeText(subtitle, "sectionSubtitle"));
    return page;
}

// Creates a small summary card (title, big value and a note).
QWidget* MainWindow::makeCard(const QString& title, const QString& value, const QString& note) {
    auto* card = new QFrame;
    card->setProperty("class", "metricCard");
    auto* layout = new QVBoxLayout(card);
    layout->setContentsMargins(18, 16, 18, 16);
    layout->setSpacing(8);
    layout->addWidget(makeText(title.toUpper(), "metricLabel"));
    layout->addWidget(makeText(value, "metricValue"));
    if (!note.isEmpty())
        layout->addWidget(makeText(note, "metricNote"));
    return card;
}

// Creates a read-only table with the given column headers.
QTableWidget* MainWindow::makeTable(const QStringList& headers) {
    auto* table = new QTableWidget(0, headers.size());
    table->setHorizontalHeaderLabels(headers);
    table->setAccessibleName("Data table: " + headers.join(", "));
    table->setAccessibleDescription("Read-only table. Use arrow keys to move between cells.");
    table->setTabKeyNavigation(true);
    styleTable(table);
    return table;
}
// Common look of all tables (stretch columns, no editing, select whole rows).
void MainWindow::styleTable(QTableWidget* table) {
    table->setProperty("class", "dataTable");
    table->setAlternatingRowColors(true);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->verticalHeader()->setVisible(false);
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table->setMinimumHeight(260);
    table->setFocusPolicy(Qt::StrongFocus);
    table->horizontalHeader()->setSectionsClickable(true);
}

// Overview page: summary cards and a table of recent activity.
QWidget* MainWindow::buildOverviewPage() {
    auto* page = makePage(
        "Institution overview",
        "A consolidated view of customer records, accounts, transactions and lending activity.");
    auto* layout = qobject_cast<QVBoxLayout*>(page->layout());
    auto* cards = new QGridLayout;
    cards->setSpacing(14);
    for (int i = 0; i < 4; ++i)
        cards->addWidget(makeCard("Loading", "—", "Live system data"), 0, i);
    layout->addLayout(cards);
    layout->addWidget(makeText("Recent activity", "sectionTitle"));
    auto* table = makeTable({"REFERENCE", "TYPE", "ACCOUNT", "AMOUNT", "STATUS", "DATE"});
    table->setObjectName("overviewRecentTable");
    layout->addWidget(table, 1);
    return page;
}

// Customers page: add customer form, search and sort bar, and the customer table.
QWidget* MainWindow::buildCustomersPage() {
    auto* page = makePage(
        "Customer directory",
        "Register customer information and review linked accounts. Customer records are separate from operator access.");
    auto* layout = qobject_cast<QVBoxLayout*>(page->layout());
    auto* formFrame = new QFrame;
    formFrame->setProperty("class", "formPanel");
    auto* form = new QGridLayout(formFrame);
    auto* id = makeInput("Customer ID e.g. CUS-1001");
    setIdentifierInput(id);
    auto* name = makeInput("Customer full name");
    setNameInput(name, 80);
    auto* create = makeButton("Add customer");
    form->addWidget(makeText("CUSTOMER ID", "fieldLabel"), 0, 0);
    form->addWidget(id, 1, 0);
    form->addWidget(makeText("CUSTOMER NAME", "fieldLabel"), 0, 1);
    form->addWidget(name, 1, 1);
    form->addWidget(create, 1, 2);
    QObject::connect(create, &QPushButton::clicked, this, [this, id, name]() {
        if (!validateIdentifier(this, id, "Customer ID") ||
            !validatePersonName(this, name, "Customer name", 80))
            return;
        notifyResult(bank_.createCustomer(id->text().trimmed().toStdString(),
                                          name->text().trimmed().toStdString()));
    });
    layout->addWidget(formFrame);

    QLineEdit* search = nullptr;
    QComboBox* sort = nullptr;
    auto* toolbar = makeRecordToolbar(
        page, "customersSearch", "Find by exact customer ID or name", "customersSort",
        {"Sort by customer ID", "Sort by customer name"}, search, sort);
    layout->addLayout(toolbar);
    QObject::connect(search, &QLineEdit::returnPressed, this, [this]() {
        refreshCurrentPage();
    });
    QObject::connect(search, &QLineEdit::textChanged, this, [this](const QString& text) {
        if (text.isEmpty())
            refreshCurrentPage();
    });
    QObject::connect(sort, qOverload<int>(&QComboBox::currentIndexChanged), this, [this](int) {
        refreshCurrentPage();
    });
    auto* table = makeTable({"CUSTOMER ID", "CUSTOMER NAME", "STATUS", "ACCOUNTS"});
    table->setObjectName("customersTable");
    layout->addWidget(table, 1);
    return page;
}

// Accounts page: open account form, search and sort, and a status update button.
QWidget* MainWindow::buildAccountsPage() {
    auto* page =
        makePage("Account management",
                 "Open and monitor savings and current accounts linked to registered customers.");
    auto* layout = qobject_cast<QVBoxLayout*>(page->layout());
    auto* panel = new QFrame;
    panel->setProperty("class", "formPanel");
    auto* form = new QGridLayout(panel);
    auto* id = makeInput("Account ID");
    setIdentifierInput(id);
    auto* customer = makeInput("Customer ID");
    setIdentifierInput(customer);
    auto* type = new QComboBox;
    type->setAccessibleName("Account type");
    type->addItems({"Savings", "Current"});
    auto* initial = makeInput("Opening balance (Rs.)");
    setMoneyInput(initial);
    auto* minimum = makeInput("Minimum balance (Rs.)");
    setMoneyInput(minimum);
    auto* overdraft = makeInput("Overdraft limit (Rs.)");
    setMoneyInput(overdraft);
    auto* create = makeButton("Open account");
    form->addWidget(makeText("ACCOUNT ID", "fieldLabel"), 0, 0);
    form->addWidget(id, 1, 0);
    form->addWidget(makeText("CUSTOMER ID", "fieldLabel"), 0, 1);
    form->addWidget(customer, 1, 1);
    form->addWidget(makeText("ACCOUNT TYPE", "fieldLabel"), 0, 2);
    form->addWidget(type, 1, 2);
    form->addWidget(makeText("OPENING BALANCE", "fieldLabel"), 2, 0);
    form->addWidget(initial, 3, 0);
    form->addWidget(makeText("MINIMUM BALANCE", "fieldLabel"), 2, 1);
    form->addWidget(minimum, 3, 1);
    form->addWidget(makeText("OVERDRAFT LIMIT", "fieldLabel"), 2, 2);
    form->addWidget(overdraft, 3, 2);
    form->addWidget(create, 3, 3);
    QObject::connect(
        create, &QPushButton::clicked, this,
        [this, id, customer, type, initial, minimum, overdraft]() {
            Money opening = 0, minimumValue = 0, overdraftValue = 0;
            if (!validateIdentifier(this, id, "Account ID") ||
                !validateIdentifier(this, customer, "Customer ID"))
                return;
            if (!validateMoneyFormat(this, initial, "Opening balance", false) ||
                !validateMoneyFormat(this, minimum, "Minimum balance", false) ||
                !validateMoneyFormat(this, overdraft, "Overdraft limit", false))
                return;
            if (!parseMoney(initial->text().isEmpty() ? "0" : initial->text(), opening) ||
                !parseMoney(minimum->text().isEmpty() ? "0" : minimum->text(), minimumValue) ||
                !parseMoney(overdraft->text().isEmpty() ? "0" : overdraft->text(),
                            overdraftValue)) {
                QMessageBox::warning(this, "Invalid amount",
                                     "One of the amounts is too large. Use a non-negative amount such as 1,250.50 (maximum 12 whole-number digits). ");
                return;
            }
            notifyResult(bank_.createAccount(
                id->text().trimmed().toStdString(), customer->text().trimmed().toStdString(),
                type->currentText().toStdString(), opening, minimumValue, overdraftValue));
        });
    layout->addWidget(panel);

    QLineEdit* search = nullptr;
    QComboBox* sort = nullptr;
    auto* toolbar = makeRecordToolbar(
        page, "accountsSearch", "Find by exact account ID", "accountsSort",
        {"Sort by account ID", "Sort by customer ID", "Sort by available balance"}, search, sort);
    layout->addLayout(toolbar);
    QObject::connect(search, &QLineEdit::returnPressed, this, [this]() {
        refreshCurrentPage();
    });
    QObject::connect(search, &QLineEdit::textChanged, this, [this](const QString& text) {
        if (text.isEmpty())
            refreshCurrentPage();
    });
    QObject::connect(sort, qOverload<int>(&QComboBox::currentIndexChanged), this, [this](int) {
        refreshCurrentPage();
    });
    auto* table = makeTable({"ACCOUNT ID", "CUSTOMER", "TYPE", "STATUS", "AVAILABLE BALANCE"});
    table->setObjectName("accountsTable");
    layout->addWidget(table, 1);
    auto* actions = new QHBoxLayout;
    auto* status = new QComboBox;
    status->setAccessibleName("Account status");
    status->addItems({"Active", "Frozen", "Closed"});
    auto* apply = makeButton("Update selected account", "secondaryButton");
    actions->addWidget(status);
    actions->addWidget(apply);
    actions->addStretch();
    layout->addLayout(actions);
    QObject::connect(apply, &QPushButton::clicked, this, [this, table, status]() {
        auto* item = table->item(table->currentRow(), 0);
        if (!item) {
            QMessageBox::warning(this, "Select account", "Choose an account first.");
            return;
        }
        notifyResult(bank_.setAccountStatus(item->text().toStdString(),
                                            status->currentText().toStdString()));
    });
    return page;
}

// Transactions page: deposit, withdrawal, transfer, bill and top-up form,
// history table, search and sort, reverse button and the export buttons.
QWidget* MainWindow::buildTransactionsPage() {
    auto* page = makePage(
        "Transaction centre",
        "Post deposits, withdrawals and inter-account transfers with immediate validation.");
    auto* layout = qobject_cast<QVBoxLayout*>(page->layout());
    auto* panel = new QFrame;
    panel->setProperty("class", "formPanel");
    auto* form = new QGridLayout(panel);
    auto* type = new QComboBox;
    type->setAccessibleName("Transaction type");
    type->addItems({"Deposit", "Withdrawal", "Transfer", "Bill Payment", "Mobile Top-up"});
    auto* from = makeInput("Source account ID");
    setIdentifierInput(from);
    auto* to = makeInput("Destination account ID");
    setIdentifierInput(to);
    auto* amount = makeInput("Amount in Rs.");
    setMoneyInput(amount);
    auto* details = makeInput("Biller name or mobile number");
    auto* reference = makeInput("Bill reference e.g. INV-2026/001");
    setFreeTextInput(details, 80);
    setReferenceInput(reference);
    from->setEnabled(false);
    auto* detailsLabel = makeText("BILLER / MOBILE", "fieldLabel");
    auto* referenceLabel = makeText("BILL REFERENCE", "fieldLabel");
    auto* submit = makeButton("Submit transaction");
    form->addWidget(makeText("TRANSACTION TYPE", "fieldLabel"), 0, 0);
    form->addWidget(type, 1, 0);
    form->addWidget(makeText("FROM ACCOUNT", "fieldLabel"), 0, 1);
    form->addWidget(from, 1, 1);
    form->addWidget(makeText("TO ACCOUNT", "fieldLabel"), 0, 2);
    form->addWidget(to, 1, 2);
    form->addWidget(makeText("AMOUNT", "fieldLabel"), 0, 3);
    form->addWidget(amount, 1, 3);
    form->addWidget(detailsLabel, 0, 4);
    form->addWidget(details, 1, 4);
    form->addWidget(referenceLabel, 0, 5);
    form->addWidget(reference, 1, 5);
    form->addWidget(submit, 1, 6);
    details->hide();
    detailsLabel->hide();
    reference->hide();
    referenceLabel->hide();
    QObject::connect(
        type, qOverload<int>(&QComboBox::currentIndexChanged), this,
        [from, to, details, detailsLabel, reference, referenceLabel](int index) {
            from->setEnabled(index != 0);
            to->setEnabled(index == 0 || index == 2);
            const bool external = index == 3 || index == 4;
            details->setVisible(external);
            detailsLabel->setVisible(external);
            if (index == 4)
                setMobileInput(details);
            else {
                setFreeTextInput(details, 80);
            }
            const bool bill = index == 3;
            reference->setVisible(bill);
            referenceLabel->setVisible(bill);
            to->setVisible(index == 0 || index == 2);
        });
    QObject::connect(
        submit, &QPushButton::clicked, this, [this, type, from, to, amount, details, reference]() {
            Money value = 0;
            const auto kind = type->currentText();
            if (!validateMoneyFormat(this, amount, "Transaction amount") ||
                (kind == "Deposit" && !validateIdentifier(this, to, "Destination account ID")) ||
                ((kind == "Withdrawal" || kind == "Transfer" || kind == "Bill Payment" ||
                  kind == "Mobile Top-up") && !validateIdentifier(this, from, "Source account ID")) ||
                (kind == "Transfer" && !validateIdentifier(this, to, "Destination account ID")))
                return;
            if (!parseMoney(amount->text(), value) || value <= 0) {
                QMessageBox::warning(this, "Transaction amount",
                                     "Enter an amount greater than zero. Example: 1,250.50");
                amount->setFocus();
                return;
            }
            if (kind == "Bill Payment" &&
                (!validateFreeText(this, details, "Biller name", 80) ||
                 !validateReference(this, reference, "Bill reference")))
                return;
            if (kind == "Mobile Top-up" && !validateMobile(this, details, "Mobile number"))
                return;
            Result result;
            if (kind == "Deposit")
                result = bank_.deposit(to->text().trimmed().toStdString(), value);
            else if (kind == "Withdrawal")
                result = bank_.withdraw(from->text().trimmed().toStdString(), value);
            else if (kind == "Transfer")
                result = bank_.transfer(from->text().trimmed().toStdString(),
                                        to->text().trimmed().toStdString(), value);
            else if (kind == "Bill Payment")
                result = bank_.payBill(from->text().trimmed().toStdString(),
                                       details->text().trimmed().toStdString(),
                                       reference->text().trimmed().toStdString(), value);
            else
                result = bank_.mobileTopUp(from->text().trimmed().toStdString(),
                                           details->text().trimmed().toStdString(), value);
            notifyResult(result);
        });
    layout->addWidget(panel);
    QLineEdit* search = nullptr;
    QComboBox* sort = nullptr;
    auto* toolbar = makeRecordToolbar(
        page, "transactionsSearch", "Find by exact transaction reference", "transactionsSort",
        {"Sort by newest date", "Sort by amount", "Sort by type", "Sort by reference"}, search,
        sort);
    layout->addLayout(toolbar);
    QObject::connect(search, &QLineEdit::returnPressed, this, [this]() {
        refreshCurrentPage();
    });
    QObject::connect(search, &QLineEdit::textChanged, this, [this](const QString& text) {
        if (text.isEmpty())
            refreshCurrentPage();
    });
    QObject::connect(sort, qOverload<int>(&QComboBox::currentIndexChanged), this, [this](int) {
        refreshCurrentPage();
    });
    auto* table = makeTable({"REFERENCE", "TYPE", "FROM", "TO", "AMOUNT", "STATUS", "TIMESTAMP"});
    table->setObjectName("transactionsTable");
    layout->addWidget(table, 1);
    auto* exports = new QHBoxLayout;
    auto* exportCsv = makeButton("Export visible transactions CSV", "secondaryButton");
    auto* statement = makeButton("Create printable account statement", "secondaryButton");
    exports->addWidget(exportCsv);
    exports->addWidget(statement);
    {
        auto* reverse = makeButton("Reverse selected transaction", "dangerButton");
        exports->addWidget(reverse);
        QObject::connect(reverse, &QPushButton::clicked, this, [this, table]() {
            const int row = table->currentRow();
            if (row < 0 || !table->item(row, 0)) {
                QMessageBox::information(this, "Select a transaction",
                                         "Select a successful transaction in the table first.");
                return;
            }
            const QString txId = table->item(row, 0)->text();
            const auto found =
                std::find_if(bank_.state().transactions.begin(), bank_.state().transactions.end(),
                             [&txId](const Transaction& tx) {
                                 return QString::fromStdString(tx.id) == txId;
                             });
            if (found == bank_.state().transactions.end() || found->status != "Success") {
                QMessageBox::warning(
                    this, "Not reversible",
                    "Only successful transactions can be considered for reversal.");
                return;
            }
            if (QMessageBox::question(
                    this, "Confirm reversal",
                    "This creates a new compensating transaction; it does not erase the original record. Continue?",
                    QMessageBox::Yes | QMessageBox::No) != QMessageBox::Yes)
                return;
            bool ok = false;
            const QString reason = QInputDialog::getText(
                this, "Reversal reason", "Enter an audit reason:", QLineEdit::Normal, {}, &ok);
            if (!ok)
                return;
            if (!QRegularExpression(QStringLiteral("^[^\\x00-\\x1F\\x7F]{1,160}$"))
                     .match(reason.trimmed()).hasMatch()) {
                QMessageBox::warning(this, "Invalid audit reason",
                                     "Enter 1-160 printable characters. Spaces and punctuation are allowed. Example: Customer requested correction.");
                return;
            }
            notifyResult(
                bank_.reverseTransaction(txId.toStdString(), reason.trimmed().toStdString()));
        });
    }
    exports->addStretch();
    layout->addLayout(exports);
    QObject::connect(exportCsv, &QPushButton::clicked, this, [this, table]() {
        const QString path = QFileDialog::getSaveFileName(this, "Export transactions",
                                                          "transactions.csv", "CSV files (*.csv)");
        if (path.isEmpty())
            return;
        State visible = bank_.snapshot();
        std::vector<Transaction> shown;
        for (int row = 0; row < table->rowCount(); ++row)
            for (const auto& tx : visible.transactions)
                if (table->item(row, 0)->text() == QString::fromStdString(tx.id))
                    shown.push_back(tx);
        visible.transactions = shown;
        notifyResult(exportTransactionsCsv(visible, path.toStdString()));
    });
    QObject::connect(statement, &QPushButton::clicked, this, [this]() {
        QStringList choices;
        for (const auto& account : bank_.state().accounts)
            choices << QString::fromStdString(account.id);
        if (choices.isEmpty()) {
            QMessageBox::information(this, "No accounts",
                                     "There are no accounts available for a statement.");
            return;
        }
        bool ok = false;
        const QString selected = QInputDialog::getItem(this, "Account statement",
                                                       "Select account:", choices, 0, false, &ok);
        if (!ok || selected.isEmpty())
            return;
        const QString path = QFileDialog::getSaveFileName(
            this, "Save printable statement", selected + "_statement.html", "HTML files (*.html)");
        if (path.isEmpty())
            return;
        Result result = exportAccountStatementHtml(bank_.snapshot(), selected.toStdString(),
                                                   path.toStdString());
        notifyResult(result);
        if (result)
            QDesktopServices::openUrl(QUrl::fromLocalFile(path));
    });
    return page;
}

// Loans page: application form, approve, reject, disburse and repayment buttons.
QWidget* MainWindow::buildLoansPage() {
    auto* page =
        makePage("Loan portfolio",
                 "Review applications, approve lending, post repayments and monitor exposure.");
    auto* layout = qobject_cast<QVBoxLayout*>(page->layout());
    auto* panel = new QFrame;
    panel->setProperty("class", "formPanel");
    auto* form = new QGridLayout(panel);
    auto* loanId = makeInput("Loan reference");
    setIdentifierInput(loanId);
    auto* account = makeInput("Customer account ID");
    setIdentifierInput(account);
    auto* principal = makeInput("Principal (Rs.)");
    setMoneyInput(principal);
    auto* rate = makeInput("Annual rate (%) e.g. 12");
    setRateInput(rate);
    auto* months = makeInput("Term in months");
    setIntegerInput(months, 2);
    auto* income = makeInput("Monthly income (Rs.)");
    setMoneyInput(income);
    auto* obligations = makeInput("Existing monthly obligations (Rs.)");
    setMoneyInput(obligations);
    auto* apply = makeButton("Submit loan application");
    form->addWidget(makeText("LOAN ID", "fieldLabel"), 0, 0);
    form->addWidget(loanId, 1, 0);
    form->addWidget(makeText("ACCOUNT ID", "fieldLabel"), 0, 1);
    form->addWidget(account, 1, 1);
    form->addWidget(makeText("PRINCIPAL", "fieldLabel"), 0, 2);
    form->addWidget(principal, 1, 2);
    form->addWidget(makeText("ANNUAL RATE %", "fieldLabel"), 0, 3);
    form->addWidget(rate, 1, 3);
    form->addWidget(makeText("TERM MONTHS", "fieldLabel"), 2, 0);
    form->addWidget(months, 3, 0);
    form->addWidget(makeText("MONTHLY INCOME", "fieldLabel"), 2, 1);
    form->addWidget(income, 3, 1);
    form->addWidget(makeText("EXISTING OBLIGATIONS", "fieldLabel"), 2, 2);
    form->addWidget(obligations, 3, 2);
    form->addWidget(apply, 3, 3);
    QObject::connect(
        apply, &QPushButton::clicked, this,
        [this, loanId, account, principal, rate, months, income, obligations]() {
            Money principalValue = 0, incomeValue = 0, obligationsValue = 0;
            const double rateValue = rate->text().toDouble();
            const int term = months->text().toInt();
            if (!validateIdentifier(this, loanId, "Loan ID") ||
                !validateIdentifier(this, account, "Account ID") ||
                !validateMoneyFormat(this, principal, "Loan principal") ||
                !validateRateRange(this, rate, "Annual interest rate", 0, 100) ||
                !validateIntegerRange(this, months, "Loan term (months)", 1, 60) ||
                !validateMoneyFormat(this, income, "Monthly income") ||
                !validateMoneyFormat(this, obligations, "Existing monthly obligations"))
                return;
            if (!parseMoney(principal->text(), principalValue) || principalValue <= 0 ||
                !parseMoney(income->text(), incomeValue) || incomeValue < 3000000 ||
                !parseMoney(obligations->text(), obligationsValue)) {
                QMessageBox::warning(this, "Check your amounts",
                                     "Principal must be greater than zero; monthly income must be at least Rs. 30,000; existing obligations may be zero but not negative. Enter amounts like 45,000.00.");
                return;
            }
            notifyResult(bank_.applyLoan(loanId->text().trimmed().toStdString(),
                                         account->text().trimmed().toStdString(), principalValue,
                                         static_cast<int>(std::lround(rateValue * 100)), term,
                                         incomeValue, obligationsValue));
        });
    layout->addWidget(panel);

    auto* table = makeTable({"LOAN ID", "CUSTOMER", "ACCOUNT", "STATUS", "PRINCIPAL", "OUTSTANDING",
                             "MONTHLY PAYMENT"});
    table->setObjectName("loansTable");
    layout->addWidget(table, 1);
    auto* actions = new QHBoxLayout;
    auto* approve = makeButton("Approve selected");
    auto* reject = makeButton("Reject selected", "dangerButton");
    auto* disburse = makeButton("Disburse loan", "secondaryButton");
    auto* repaymentAmount = makeInput("Repayment amount (Rs.)");
    setMoneyInput(repaymentAmount);
    auto* repay = makeButton("Make repayment", "secondaryButton");
    actions->addWidget(approve);
    actions->addWidget(reject);
    actions->addWidget(disburse);
    actions->addWidget(repaymentAmount);
    actions->addWidget(repay);
    actions->addStretch();
    layout->addLayout(actions);
    auto selectedLoan = [table]() -> std::string {
        auto* item = table->item(table->currentRow(), 0);
        return item ? item->text().toStdString() : std::string{};
    };
    QObject::connect(approve, &QPushButton::clicked, this, [this, selectedLoan]() {
        const auto id = selectedLoan();
        if (id.empty()) {
            QMessageBox::warning(this, "Select loan", "Select a loan first.");
            return;
        }
        notifyResult(bank_.approveLoan(id));
    });
    QObject::connect(reject, &QPushButton::clicked, this, [this, selectedLoan]() {
        const auto id = selectedLoan();
        if (id.empty()) {
            QMessageBox::warning(this, "Select loan", "Select a loan first.");
            return;
        }
        notifyResult(bank_.rejectLoan(id));
    });
    QObject::connect(disburse, &QPushButton::clicked, this, [this, selectedLoan]() {
        const auto id = selectedLoan();
        if (id.empty()) {
            QMessageBox::warning(this, "Select loan", "Select a loan first.");
            return;
        }
        notifyResult(bank_.disburseLoan(id));
    });
    QObject::connect(repay, &QPushButton::clicked, this, [this, selectedLoan, repaymentAmount]() {
        const auto id = selectedLoan();
        Money amount = 0;
        if (id.empty()) {
            QMessageBox::warning(this, "Select loan", "Select a loan from the table first.");
            return;
        }
        if (!validateMoneyFormat(this, repaymentAmount, "Repayment amount"))
            return;
        if (!parseMoney(repaymentAmount->text(), amount) || amount <= 0) {
            QMessageBox::warning(this, "Repayment amount",
                                 "Enter a positive amount. Example: 5,000.00");
            repaymentAmount->setFocus();
            return;
        }
        notifyResult(bank_.repayLoan(id, amount));
    });
    return page;
}

// Service desk page: create tickets, serve the next ticket and finish a counter.
QWidget* MainWindow::buildServicePage() {
    auto* page = makePage("Customer service desk",
                          "Register support requests and manage the priority-based service queue.");
    auto* layout = qobject_cast<QVBoxLayout*>(page->layout());
    auto* panel = new QFrame;
    panel->setProperty("class", "formPanel");
    auto* form = new QHBoxLayout(panel);
    auto* customerId = makeInput("Customer ID");
    setIdentifierInput(customerId);
    auto* category = makeInput("Request category / description");
    setFreeTextInput(category, 120);
    auto* priority = new QCheckBox("Priority request");
    auto* create = makeButton("Create ticket");
    form->addWidget(customerId);
    form->addWidget(category, 1);
    form->addWidget(priority);
    form->addWidget(create);
    QObject::connect(create, &QPushButton::clicked, this, [this, customerId, category, priority]() {
        if (!validateIdentifier(this, customerId, "Customer ID") ||
            !validateFreeText(this, category, "Request category / description", 120))
            return;
        notifyResult(bank_.createTicket(customerId->text().trimmed().toStdString(),
                                        category->text().trimmed().toStdString(),
                                        priority->isChecked()));
    });
    layout->addWidget(panel);
    auto* table =
        makeTable({"TICKET", "CUSTOMER", "CATEGORY", "PRIORITY", "STATUS", "COUNTER", "CREATED"});
    table->setObjectName("ticketsTable");
    layout->addWidget(table, 1);
    auto* actions = new QHBoxLayout;
    auto* counter = makeInput("Counter number");
    setIntegerInput(counter, 6);
    auto* serve = makeButton("Serve next ticket");
    auto* finish = makeButton("Finish counter");
    actions->addWidget(counter);
    actions->addWidget(serve);
    actions->addWidget(finish);
    actions->addStretch();
    layout->addLayout(actions);
    QObject::connect(serve, &QPushButton::clicked, this, [this, counter]() {
        if (!validateIntegerRange(this, counter, "Counter number", 1, 999999))
            return;
        notifyResult(bank_.serveNext(counter->text().toInt()));
    });
    QObject::connect(finish, &QPushButton::clicked, this, [this, counter]() {
        if (!validateIntegerRange(this, counter, "Counter number", 1, 999999))
            return;
        notifyResult(bank_.finishTicket(counter->text().toInt()));
    });
    return page;
}

// Fraud monitor page: list of alerts and a button to resolve one.
QWidget* MainWindow::buildFraudPage() {
    auto* page = makePage("Fraud & security monitor",
                          "Rule-based monitoring events requiring administrative review.");
    auto* layout = qobject_cast<QVBoxLayout*>(page->layout());
    auto* table = makeTable(
        {"EVENT", "RULE", "ACCOUNT", "TRANSACTION", "SEVERITY", "STATUS", "DETAIL", "TIME"});
    table->setObjectName("fraudTable");
    layout->addWidget(table, 1);
    auto* resolve = makeButton("Resolve selected alert", "secondaryButton");
    layout->addWidget(resolve, 0, Qt::AlignLeft);
    QObject::connect(resolve, &QPushButton::clicked, this, [this, table]() {
        auto* item = table->item(table->currentRow(), 0);
        if (!item) {
            QMessageBox::warning(this, "Select alert", "Select an alert first.");
            return;
        }
        notifyResult(bank_.resolveAlert(item->text().toStdString()));
    });
    return page;
}

// More banking page: beneficiaries, standing orders, fixed deposits and debit cards.
QWidget* MainWindow::buildMoreBankingPage() {
    auto* page =
        makePage("More banking services",
                 "Beneficiaries, recurring payments, fixed deposits and debit-card controls.");
    auto* layout = qobject_cast<QVBoxLayout*>(page->layout());
    auto addSection = [this, layout](const QString& title, const QString& subtitle) {
        auto* panel = new QFrame;
        panel->setProperty("class", "formPanel");
        auto* box = new QVBoxLayout(panel);
        box->addWidget(makeText(title, "sectionTitle"));
        box->addWidget(makeText(subtitle, "mutedText"));
        layout->addWidget(panel);
        return box;
    };
    auto* beneficiary =
        addSection("01  Beneficiary management",
                   "Register a recipient account and verify it before transfers are allowed.");
    auto* bForm = new QGridLayout;
    auto* bSource = makeInput("Source account ID");
    setIdentifierInput(bSource);
    auto* bDestination = makeInput("Recipient account ID");
    setIdentifierInput(bDestination);
    auto* bName = makeInput("Beneficiary nickname");
    setFreeTextInput(bName, 60);
    auto* bId = makeInput("Beneficiary ID (from add / for verification)");
    setIdentifierInput(bId);
    auto* bTransferAmount = makeInput("Transfer amount in Rs.");
    setMoneyInput(bTransferAmount);
    auto* bAdd = makeButton("Add beneficiary");
    auto* bTransfer = makeButton("Transfer to beneficiary", "secondaryButton");
    auto* bVerify = makeButton("Verify beneficiary", "secondaryButton");
    bForm->addWidget(bSource, 0, 0);
    bForm->addWidget(bDestination, 0, 1);
    bForm->addWidget(bName, 0, 2);
    bForm->addWidget(bAdd, 0, 3);
    bForm->addWidget(bId, 1, 0);
    bForm->addWidget(bTransferAmount, 1, 1);
    bForm->addWidget(bTransfer, 1, 2);
    bForm->addWidget(bVerify, 1, 3);
    auto* bReject = makeButton("Reject beneficiary", "dangerButton");
    bForm->addWidget(bReject, 1, 4);
    QObject::connect(bReject, &QPushButton::clicked, this, [this, bId]() {
        if (!validateIdentifier(this, bId, "Beneficiary ID")) return;
        notifyResult(bank_.setBeneficiaryStatus(bId->text().trimmed().toStdString(), "Rejected"));
    });
    beneficiary->addLayout(bForm);
    QObject::connect(bAdd, &QPushButton::clicked, this, [this, bSource, bDestination, bName]() {
        if (!validateIdentifier(this, bSource, "Source account ID") ||
            !validateIdentifier(this, bDestination, "Recipient account ID") ||
            !validateFreeText(this, bName, "Beneficiary nickname", 60))
            return;
        notifyResult(bank_.addBeneficiary(bSource->text().trimmed().toStdString(),
                                          bDestination->text().trimmed().toStdString(),
                                          bName->text().trimmed().toStdString()));
    });
    QObject::connect(
        bTransfer, &QPushButton::clicked, this, [this, bSource, bId, bTransferAmount]() {
            Money amount = 0;
            if (!validateIdentifier(this, bSource, "Source account ID") ||
                !validateIdentifier(this, bId, "Beneficiary ID") ||
                !validateMoneyFormat(this, bTransferAmount, "Transfer amount"))
                return;
            if (!parseMoney(bTransferAmount->text(), amount) || amount <= 0) {
                QMessageBox::warning(this, "Transfer amount", "Enter an amount greater than zero. Example: 2,500.00");
                bTransferAmount->setFocus();
                return;
            }
            notifyResult(bank_.transferToBeneficiary(bSource->text().trimmed().toStdString(),
                                                     bId->text().trimmed().toStdString(), amount));
        });
    QObject::connect(bVerify, &QPushButton::clicked, this, [this, bId]() {
        if (!validateIdentifier(this, bId, "Beneficiary ID")) return;
        notifyResult(bank_.setBeneficiaryStatus(bId->text().trimmed().toStdString(), "Verified"));
    });

    {
        auto* t = makeTable({"ID", "OWNER", "RECIPIENT", "NICKNAME", "STATUS"});
        t->setObjectName("beneficiaryTable");
        t->setMinimumHeight(170);
        beneficiary->addWidget(t);
    }

    auto* standing = addSection(
        "02  Standing orders",
        "Schedule recurring transfers to a verified beneficiary and process due orders.");
    auto* soForm = new QGridLayout;
    auto* soSource = makeInput("Source account ID");
    setIdentifierInput(soSource);
    auto* soBeneficiary = makeInput("Verified beneficiary ID");
    setIdentifierInput(soBeneficiary);
    auto* soAmount = makeInput("Amount in Rs.");
    setMoneyInput(soAmount);
    auto* soInterval = makeInput("Interval in days (e.g. 30)");
    setIntegerInput(soInterval, 3);
    auto* soFirst = new QDateTimeEdit(QDateTime::currentDateTime().addSecs(120));
    soFirst->setDisplayFormat("dd MMM yyyy, hh:mm AP");
    soFirst->setCalendarPopup(true);
    soFirst->setAccessibleName("First run date and time");
    soFirst->setMinimumHeight(42);
    auto* soId = makeInput("Standing order ID");
    setIdentifierInput(soId);
    auto* soCreate = makeButton("Create standing order");
    auto* soProcess = makeButton("Process due orders", "secondaryButton");
    auto* soCancel = makeButton("Pause order", "secondaryButton");
    auto* soResume = makeButton("Resume order", "secondaryButton");
    auto* soStop = makeButton("Cancel order", "dangerButton");
    soForm->addWidget(soSource, 0, 0);
    soForm->addWidget(soBeneficiary, 0, 1);
    soForm->addWidget(soAmount, 0, 2);
    soForm->addWidget(soInterval, 1, 0);
    soForm->addWidget(soFirst, 1, 1);
    soForm->addWidget(soCreate, 1, 2);
    soForm->addWidget(soId, 2, 0, 1, 2);
    soForm->addWidget(soCancel, 2, 2);
    soForm->addWidget(soProcess, 1, 3);
    soForm->addWidget(soResume, 2, 3);
    soForm->addWidget(soStop, 2, 4);
    standing->addLayout(soForm);
    QObject::connect(
        soCreate, &QPushButton::clicked, this,
        [this, soSource, soBeneficiary, soAmount, soInterval, soFirst]() {
            Money amount = 0;
            if (!validateIdentifier(this, soSource, "Source account ID") ||
                !validateIdentifier(this, soBeneficiary, "Beneficiary ID") ||
                !validateMoneyFormat(this, soAmount, "Standing-order amount") ||
                !validateIntegerRange(this, soInterval, "Interval in days", 1, 365))
                return;
            const int days = soInterval->text().toInt();
            const auto first = soFirst->dateTime().toSecsSinceEpoch();
            if (!parseMoney(soAmount->text(), amount) || amount <= 0 || first < nowSeconds()) {
                QMessageBox::warning(
                    this, "Invalid schedule",
                    "Enter a positive amount such as 2,500.00, an interval of 1-365 whole days, and choose a first run date/time in the future.");
                return;
            }
            notifyResult(bank_.createStandingOrder(soSource->text().trimmed().toStdString(),
                                                   soBeneficiary->text().trimmed().toStdString(),
                                                   amount, days, first));
        });
    QObject::connect(soCancel, &QPushButton::clicked, this, [this, soId]() {
        if (!validateIdentifier(this, soId, "Standing-order ID")) return;
        notifyResult(bank_.setStandingOrderStatus(soId->text().trimmed().toStdString(), "Paused"));
    });
    QObject::connect(soResume, &QPushButton::clicked, this, [this, soId]() {
        if (!validateIdentifier(this, soId, "Standing-order ID")) return;
        notifyResult(bank_.setStandingOrderStatus(soId->text().trimmed().toStdString(), "Active"));
    });
    QObject::connect(soStop, &QPushButton::clicked, this, [this, soId]() {
        if (!validateIdentifier(this, soId, "Standing-order ID")) return;
        notifyResult(
            bank_.setStandingOrderStatus(soId->text().trimmed().toStdString(), "Cancelled"));
    });
    QObject::connect(soProcess, &QPushButton::clicked, this, [this]() {
        notifyResult(bank_.processDueStandingOrders(banking::nowSeconds()));
    });

    {
        auto* t = makeTable(
            {"ID", "SOURCE", "BENEFICIARY", "AMOUNT", "EVERY (DAYS)", "NEXT RUN", "STATUS"});
        t->setObjectName("standingTable");
        t->setMinimumHeight(170);
        standing->addWidget(t);
    }

    auto* fixed = addSection(
        "03  Fixed deposits",
        "Open a term deposit, inspect its maturity value, or close early under the simulation penalty rule.");
    auto* fdForm = new QGridLayout;
    auto* fdAccount = makeInput("Funding account ID");
    setIdentifierInput(fdAccount);
    auto* fdId = makeInput("Fixed deposit ID");
    setIdentifierInput(fdId);
    auto* fdPrincipal = makeInput("Principal in Rs.");
    setMoneyInput(fdPrincipal);
    auto* fdRate = makeInput("Annual rate (basis points)");
    setIntegerInput(fdRate, 4);
    auto* fdDays = makeInput("Term in days");
    setIntegerInput(fdDays, 4);
    auto* fdCloseId = makeInput("Deposit ID to close");
    setIdentifierInput(fdCloseId);
    auto* fdOpen = makeButton("Open fixed deposit");
    auto* fdClose = makeButton("Close at maturity", "secondaryButton");
    auto* fdEarly = makeButton("Early close (penalty)", "secondaryButton");
    fdForm->addWidget(fdAccount, 0, 0);
    fdForm->addWidget(fdId, 0, 1);
    fdForm->addWidget(fdPrincipal, 0, 2);
    fdForm->addWidget(fdRate, 1, 0);
    fdForm->addWidget(fdDays, 1, 1);
    fdForm->addWidget(fdOpen, 1, 2);
    fdForm->addWidget(fdCloseId, 2, 0, 1, 2);
    fdForm->addWidget(fdClose, 2, 2);
    fdForm->addWidget(fdEarly, 2, 3);
    fixed->addLayout(fdForm);
    QObject::connect(
        fdOpen, &QPushButton::clicked, this,
        [this, fdAccount, fdId, fdPrincipal, fdRate, fdDays]() {
            Money principal = 0;
            if (!validateIdentifier(this, fdAccount, "Funding account ID") ||
                !validateIdentifier(this, fdId, "Fixed-deposit ID") ||
                !validateMoneyFormat(this, fdPrincipal, "Fixed-deposit principal") ||
                !validateIntegerRange(this, fdRate, "Annual rate in basis points", 0, 3000) ||
                !validateIntegerRange(this, fdDays, "Term in days", 30, 1825))
                return;
            const int rate = fdRate->text().toInt();
            const int days = fdDays->text().toInt();
            if (!parseMoney(fdPrincipal->text(), principal) || principal <= 0) {
                QMessageBox::warning(
                    this, "Invalid principal",
                    "Principal must be greater than zero. Example: 100,000.00. The annual rate and term must be in their displayed ranges.");
                return;
            }
            notifyResult(bank_.openFixedDeposit(fdAccount->text().trimmed().toStdString(),
                                                fdId->text().trimmed().toStdString(), principal,
                                                rate, days));
        });
    QObject::connect(fdClose, &QPushButton::clicked, this, [this, fdCloseId]() {
        if (!validateIdentifier(this, fdCloseId, "Fixed-deposit ID")) return;
        notifyResult(bank_.closeFixedDeposit(fdCloseId->text().trimmed().toStdString(), false));
    });
    QObject::connect(fdEarly, &QPushButton::clicked, this, [this, fdCloseId]() {
        if (!validateIdentifier(this, fdCloseId, "Fixed-deposit ID")) return;
        notifyResult(bank_.closeFixedDeposit(fdCloseId->text().trimmed().toStdString(), true));
    });

    {
        auto* t = makeTable({"ID", "ACCOUNT", "PRINCIPAL", "MATURITY AMOUNT", "MATURES", "STATUS"});
        t->setObjectName("depositTable");
        t->setMinimumHeight(170);
        fixed->addWidget(t);
    }

    auto* card = addSection(
        "04  Debit cards",
        "Issue a simulated card, control its status, and post purchases against the linked account.");
    auto* cardForm = new QGridLayout;
    auto* cAccount = makeInput("Linked account ID");
    setIdentifierInput(cAccount);
    auto* cId = makeInput("Card ID");
    setIdentifierInput(cId);
    auto* cLast = makeInput("Last four digits");
    setLastFourInput(cLast);
    auto* cLimit = makeInput("Daily limit in Rs.");
    setMoneyInput(cLimit);
    auto* cIssue = makeButton("Issue debit card");
    auto* cStatusId = makeInput("Card ID to block / unblock");
    setIdentifierInput(cStatusId);
    auto* cBlock = makeButton("Block card", "secondaryButton");
    auto* cUnblock = makeButton("Unblock card", "secondaryButton");
    auto* cPurchaseId = makeInput("Card ID for purchase");
    setIdentifierInput(cPurchaseId);
    auto* cAmount = makeInput("Purchase amount in Rs.");
    setMoneyInput(cAmount);
    auto* cMerchant = makeInput("Merchant name");
    setFreeTextInput(cMerchant, 80);
    auto* cPurchase = makeButton("Record card purchase");
    cardForm->addWidget(cAccount, 0, 0);
    cardForm->addWidget(cId, 0, 1);
    cardForm->addWidget(cLast, 0, 2);
    cardForm->addWidget(cLimit, 0, 3);
    cardForm->addWidget(cIssue, 0, 4);
    cardForm->addWidget(cStatusId, 1, 0, 1, 2);
    cardForm->addWidget(cBlock, 1, 2);
    cardForm->addWidget(cUnblock, 1, 3);
    cardForm->addWidget(cPurchaseId, 2, 0);
    cardForm->addWidget(cAmount, 2, 1);
    cardForm->addWidget(cMerchant, 2, 2);
    cardForm->addWidget(cPurchase, 2, 3);
    card->addLayout(cardForm);
    QObject::connect(cIssue, &QPushButton::clicked, this, [this, cAccount, cId, cLast, cLimit]() {
        Money limit = 0;
        if (!validateIdentifier(this, cAccount, "Linked account ID") ||
            !validateIdentifier(this, cId, "Card ID") ||
            !validatePattern(this, cLast, "Last four digits", QStringLiteral("^[0-9]{4}$"),
                             "exactly four digits", "4821") ||
            !validateMoneyFormat(this, cLimit, "Daily limit"))
            return;
        if (!parseMoney(cLimit->text(), limit) || limit <= 0) {
            QMessageBox::warning(this, "Daily limit", "Enter an amount greater than zero. Example: 25,000.00");
            cLimit->setFocus();
            return;
        }
        notifyResult(bank_.issueDebitCard(cAccount->text().trimmed().toStdString(),
                                          cId->text().trimmed().toStdString(),
                                          cLast->text().trimmed().toStdString(), limit));
    });
    QObject::connect(cBlock, &QPushButton::clicked, this, [this, cStatusId]() {
        if (!validateIdentifier(this, cStatusId, "Card ID")) return;
        notifyResult(
            bank_.setDebitCardStatus(cStatusId->text().trimmed().toStdString(), "Blocked"));
    });
    QObject::connect(cUnblock, &QPushButton::clicked, this, [this, cStatusId]() {
        if (!validateIdentifier(this, cStatusId, "Card ID")) return;
        notifyResult(bank_.setDebitCardStatus(cStatusId->text().trimmed().toStdString(), "Active"));
    });
    QObject::connect(
        cPurchase, &QPushButton::clicked, this, [this, cPurchaseId, cAmount, cMerchant]() {
            Money amount = 0;
            if (!validateIdentifier(this, cPurchaseId, "Card ID") ||
                !validateMoneyFormat(this, cAmount, "Purchase amount") ||
                !validateFreeText(this, cMerchant, "Merchant name", 80))
                return;
            if (!parseMoney(cAmount->text(), amount) || amount <= 0) {
                QMessageBox::warning(this, "Purchase amount", "Enter an amount greater than zero. Example: 1,250.00");
                cAmount->setFocus();
                return;
            }
            notifyResult(bank_.debitCardPurchase(cPurchaseId->text().trimmed().toStdString(),
                                                 amount,
                                                 cMerchant->text().trimmed().toStdString()));
        });
    {
        auto* t = makeTable({"ID", "ACCOUNT", "LAST FOUR", "DAILY LIMIT", "SPENT TODAY", "STATUS"});
        t->setObjectName("cardTable");
        t->setMinimumHeight(170);
        card->addWidget(t);
    }

    layout->addStretch();
    return page;
}

// Analytics page: report cards and a CSV export button.
QWidget* MainWindow::buildAnalyticsPage() {
    auto* page = makePage(
        "Financial intelligence",
        "Current account position and transaction activity across the selected system snapshot.");
    auto* layout = qobject_cast<QVBoxLayout*>(page->layout());
    auto* cards = new QGridLayout;
    cards->setSpacing(14);
    for (int i = 0; i < 4; ++i)
        cards->addWidget(makeCard("Loading", "—"), 0, i);
    layout->addLayout(cards);
    auto* table = makeTable({"METRIC", "VALUE", "INTERPRETATION"});
    table->setObjectName("analyticsTable");
    layout->addWidget(table, 1);
    auto* exportReport = makeButton("Export financial report CSV", "secondaryButton");
    layout->addWidget(exportReport, 0, Qt::AlignLeft);
    QObject::connect(exportReport, &QPushButton::clicked, this, [this]() {
        const QString path = QFileDialog::getSaveFileName(
            this, "Export financial report", "financial_report.csv", "CSV files (*.csv)");
        if (path.isEmpty())
            return;
        notifyResult(exportFinancialReportCsv(bank_.report(), path.toStdString()));
    });
    return page;
}

// Refreshes only the page that is open now (the numbers match the menu order).
void MainWindow::refreshCurrentPage() {
    if (!pageStack_)
        return;
    switch (currentPage_) {
    case 0:
        refreshOverview();
        break;
    case 1:
        refreshCustomers();
        break;
    case 2:
        refreshAccounts();
        break;
    case 3:
        refreshTransactions();
        break;
    case 4:
        refreshLoans();
        break;
    case 5:
        refreshServiceDesk();
        break;
    case 6:
        refreshFraud();
        break;
    case 7:
        refreshAnalytics();
        break;
    case 8:
        refreshMoreBanking();
        break;
    }
}

// Fills the four tables of the More banking page from the saved state.
void MainWindow::refreshMoreBanking() {
    QWidget* page = pageStack_->currentWidget();
    auto* beneficiaries = page->findChild<QTableWidget*>("beneficiaryTable");
    auto* orders = page->findChild<QTableWidget*>("standingTable");
    auto* deposits = page->findChild<QTableWidget*>("depositTable");
    auto* cards = page->findChild<QTableWidget*>("cardTable");
    if (!beneficiaries || !orders || !deposits || !cards)
        return;
    auto q = [](const std::string& value) {
        return QString::fromStdString(value);
    };
    auto money = [](Money value) {
        return QString::fromStdString(moneyText(value));
    };
    clearRows(beneficiaries);
    clearRows(orders);
    clearRows(deposits);
    clearRows(cards);
    for (const auto& b : bank_.state().beneficiaries)
        appendRow(beneficiaries, {q(b.id), q(b.ownerCustomerId), q(b.destinationAccountId),
                                  q(b.nickname), q(b.status)});
    for (const auto& o : bank_.state().standingOrders)
        appendRow(orders, {q(o.id), q(o.sourceAccountId), q(o.beneficiaryId), money(o.amount),
                           QString::number(o.intervalDays), timeText(o.nextRunAt), q(o.status)});
    for (const auto& d : bank_.state().fixedDeposits)
        appendRow(deposits, {q(d.id), q(d.sourceAccountId), money(d.principal),
                             money(d.maturityAmount), timeText(d.maturityAt), q(d.status)});
    for (const auto& c : bank_.state().debitCards)
        appendRow(cards,
                  {q(c.id), q(c.accountId), q(c.lastFour), money(c.dailyLimit),
                   money(c.spendDay == nowSeconds() / 86400 ? c.spentToday : 0), q(c.status)});
}

// Updates the overview cards and the recent activity table.
void MainWindow::refreshOverview() {
    QWidget* page = pageStack_->currentWidget();
    auto* grid = page->findChild<QGridLayout*>();
    if (!grid)
        return;
    const Report report = bank_.report();
    const QStringList titles = {"Total account balances", "Registered customers",
                                "Transactions processed", "Outstanding loan exposure"};
    const QStringList values = {QString::fromStdString(moneyText(report.totalBalances)),
                                QString::number(bank_.state().customers.size()),
                                QString::number(report.transactions),
                                QString::fromStdString(moneyText(report.loanExposure))};
    const QStringList notes = {"Current ledger snapshot",
                               QString::number(report.accounts) + " linked accounts",
                               QString::number(report.successful) + " successful · " +
                                   QString::number(report.failed) + " failed",
                               QString::number(report.activeLoans) + " active loans"};
    for (int i = 0; i < 4; ++i) {
        auto* old = grid->itemAt(i)->widget();
        grid->replaceWidget(old, makeCard(titles[i], values[i], notes[i]));
        old->deleteLater();
    }
    auto* table = page->findChild<QTableWidget*>("overviewRecentTable");
    if (!table)
        return;
    clearRows(table);
    int added = 0;
    for (auto it = bank_.state().transactions.rbegin();
         it != bank_.state().transactions.rend() && added < 8; ++it) {
        appendRow(table, {QString::fromStdString(it->id), QString::fromStdString(it->type),
                          QString::fromStdString(it->from.empty() ? it->to : it->from),
                          QString::fromStdString(moneyText(it->amount)),
                          QString::fromStdString(it->status), timeText(it->timestamp)});
        ++added;
    }
}

// Fills the customer table.
// SORT: the dropdown picks the key and merge sort (dsa) gives the row order.
// SEARCH: an index of (id or name, row) is merge sorted and then binary searched for an exact match.
void MainWindow::refreshCustomers() {
    QWidget* page = pageStack_->currentWidget();
    auto* table = page->findChild<QTableWidget*>("customersTable");
    auto* search = page->findChild<QLineEdit*>("customersSearch");
    auto* sort = page->findChild<QComboBox*>("customersSort");
    if (!table || !search || !sort)
        return;
    clearRows(table);

    const std::vector<Customer>& customers = bank_.state().customers;
    const auto order = sort->currentIndex() == 1
                           ? dsa::sortedIndicesByText(customers,
                                                      [](const Customer& customer) {
                                                          return customer.name;
                                                      })
                           : dsa::sortedIndicesByText(customers, [](const Customer& customer) {
                                 return naturalKey(customer.id);
                             });

    // Read the exact search text typed by the user. If it is empty we show all rows in the sorted order.
    const QString query = search->text().trimmed();
    if (!query.isEmpty()) {
        std::vector<dsa::RecordSearchEntry> index;
        index.reserve(customers.size() * 2);
        for (std::size_t i = 0; i < customers.size(); ++i) {
            index.push_back({customers[i].id, i});
            index.push_back({customers[i].name, i});
        }
        dsa::mergeSort(index.begin(), index.end());
        const std::string key = query.toStdString();
        auto first = dsa::binarySearch(index.begin(), index.end(), dsa::RecordSearchEntry{key, 0});
        if (first == index.end()) {
            appendRow(table, {"No exact customer match", "", "", ""});
            return;
        }
        while (first != index.begin() && std::prev(first)->key == key)
            --first;
        std::vector<std::size_t> shown;
        for (auto it = first; it != index.end() && it->key == key; ++it) {
            if (std::find(shown.begin(), shown.end(), it->recordIndex) != shown.end())
                continue;
            shown.push_back(it->recordIndex);
            const Customer& customer = customers[it->recordIndex];
            std::size_t accountCount = 0;
            for (const auto& account : bank_.state().accounts)
                if (account.customerId == customer.id)
                    ++accountCount;
            appendRow(table,
                      {QString::fromStdString(customer.id), QString::fromStdString(customer.name),
                       customer.active ? "Active" : "Inactive", QString::number(accountCount)});
        }
        return;
    }

    for (const std::size_t index : order) {
        const Customer& customer = customers[index];
        std::size_t accountCount = 0;
        for (const auto& account : bank_.state().accounts)
            if (account.customerId == customer.id)
                ++accountCount;
        appendRow(table,
                  {QString::fromStdString(customer.id), QString::fromStdString(customer.name),
                   customer.active ? "Active" : "Inactive", QString::number(accountCount)});
    }
}

// Fills the account table. Sorting and exact search use the same dsa functions as customers.
void MainWindow::refreshAccounts() {
    QWidget* page = pageStack_->currentWidget();
    auto* table = page->findChild<QTableWidget*>("accountsTable");
    auto* search = page->findChild<QLineEdit*>("accountsSearch");
    auto* sort = page->findChild<QComboBox*>("accountsSort");
    if (!table || !search || !sort)
        return;
    clearRows(table);

    std::vector<Account> accounts;
    for (const auto& account : bank_.state().accounts)
        accounts.push_back(account);

    // The selected sort key determines which custom merge-sort overload is used.
    std::vector<std::size_t> order;
    if (sort->currentIndex() == 1)
        order = dsa::sortedIndicesByText(accounts, [](const Account& account) {
            return naturalKey(account.customerId);
        });
    else if (sort->currentIndex() == 2)
        order = dsa::sortedIndicesByNumber(accounts, [](const Account& account) {
            return availableBalanceForDisplay(account).value_or(std::numeric_limits<Money>::min());
        });
    else
        order = dsa::sortedIndicesByText(accounts, [](const Account& account) {
            return naturalKey(account.id);
        });

    // Search text typed by the user (exact match only).
    const QString query = search->text().trimmed();
    if (!query.isEmpty()) {
        // Account IDs are unique, so the custom hash index gives expected O(1) lookup.
        const auto index = dsa::makeHashSearchIndex(accounts, [](const Account& account) {
            return account.id;
        });
        const auto* match = index.find(query.toStdString());
        if (match && *match < accounts.size()) {
            const Account& account = accounts[*match];
            const auto available = availableBalanceForDisplay(account);
            appendRow(table,
                      {QString::fromStdString(account.id),
                       QString::fromStdString(account.customerId),
                       QString::fromStdString(account.type), QString::fromStdString(account.status),
                       available ? QString::fromStdString(moneyText(*available))
                                 : QStringLiteral("Unavailable")});
        } else {
            appendRow(table, {"No exact account match", "", "", "", ""});
        }
        return;
    }

    for (const std::size_t index : order) {
        const Account& account = accounts[index];
        const auto available = availableBalanceForDisplay(account);
        appendRow(table,
                  {QString::fromStdString(account.id), QString::fromStdString(account.customerId),
                   QString::fromStdString(account.type), QString::fromStdString(account.status),
                   available ? QString::fromStdString(moneyText(*available))
                             : QStringLiteral("Unavailable")});
    }
}

// Fills the transaction table (sort by date, amount, type or reference, and exact search by reference).
void MainWindow::refreshTransactions() {
    QWidget* page = pageStack_->currentWidget();
    auto* table = page->findChild<QTableWidget*>("transactionsTable");
    auto* search = page->findChild<QLineEdit*>("transactionsSearch");
    auto* sort = page->findChild<QComboBox*>("transactionsSort");
    if (!table || !search || !sort)
        return;
    clearRows(table);

    std::vector<Transaction> transactions;
    for (const auto& transaction : bank_.state().transactions)
        transactions.push_back(transaction);

    // Use merge sort for the user's selected field. Transaction history remains
    // immutable; only the presentation order changes.
    std::vector<std::size_t> order;
    switch (sort->currentIndex()) {
    case 1:
        order = dsa::sortedIndicesByNumber(transactions, [](const Transaction& tx) {
            return tx.amount;
        });
        break;
    case 2:
        order = dsa::sortedIndicesByText(transactions, [](const Transaction& tx) {
            return tx.type;
        });
        break;
    case 3:
        order = dsa::sortedIndicesByText(transactions, [](const Transaction& tx) {
            return naturalKey(tx.id);
        });
        break;
    default:
        order = dsa::sortedIndicesByNumber(transactions, [](const Transaction& tx) {
            return tx.timestamp;
        });
        std::reverse(order.begin(), order.end()); // Newest transaction first.
        break;
    }

    // Search text typed by the user (exact transaction reference).
    const QString query = search->text().trimmed();
    if (!query.isEmpty()) {
        // Transaction references are unique; use the custom hash table for expected O(1) lookup.
        const auto index = dsa::makeHashSearchIndex(transactions, [](const Transaction& tx) {
            return tx.id;
        });
        const auto* match = index.find(query.toStdString());
        if (match && *match < transactions.size()) {
            const Transaction& tx = transactions[*match];
            appendRow(table, {QString::fromStdString(tx.id), QString::fromStdString(tx.type),
                              QString::fromStdString(tx.from), QString::fromStdString(tx.to),
                              QString::fromStdString(moneyText(tx.amount)),
                              QString::fromStdString(tx.status), timeText(tx.timestamp)});
        } else {
            appendRow(table, {"No exact transaction match", "", "", "", "", "", ""});
        }
        return;
    }

    for (const std::size_t index : order) {
        const Transaction& tx = transactions[index];
        appendRow(table, {QString::fromStdString(tx.id), QString::fromStdString(tx.type),
                          QString::fromStdString(tx.from), QString::fromStdString(tx.to),
                          QString::fromStdString(moneyText(tx.amount)),
                          QString::fromStdString(tx.status), timeText(tx.timestamp)});
    }
}

// Fills the loans table.
void MainWindow::refreshLoans() {
    auto* table = pageStack_->currentWidget()->findChild<QTableWidget*>("loansTable");
    if (!table)
        return;
    clearRows(table);
    for (const auto& loan : bank_.state().loans)
        appendRow(table,
                  {QString::fromStdString(loan.id), QString::fromStdString(loan.customerId),
                   QString::fromStdString(loan.accountId), QString::fromStdString(loan.status),
                   QString::fromStdString(moneyText(loan.principal)),
                   QString::fromStdString(moneyText(loan.outstanding)),
                   QString::fromStdString(moneyText(loan.monthlyPayment))});
}
// Fills the service tickets table.
void MainWindow::refreshServiceDesk() {
    auto* table = pageStack_->currentWidget()->findChild<QTableWidget*>("ticketsTable");
    if (!table)
        return;
    clearRows(table);
    for (const auto& ticket : bank_.state().tickets)
        appendRow(table,
                  {QString::fromStdString(ticket.id), QString::fromStdString(ticket.customerId),
                   QString::fromStdString(ticket.category),
                   ticket.priority ? "Priority" : "Standard", QString::fromStdString(ticket.status),
                   ticket.counter ? QString::number(ticket.counter) : "—",
                   timeText(ticket.createdAt)});
}
// Fills the fraud alerts table.
void MainWindow::refreshFraud() {
    auto* t = pageStack_->currentWidget()->findChild<QTableWidget*>("fraudTable");
    if (!t)
        return;
    clearRows(t);
    for (const auto& e : bank_.state().events)
        appendRow(t, {QString::fromStdString(e.id), QString::fromStdString(e.rule),
                      QString::fromStdString(e.accountId), QString::fromStdString(e.transactionId),
                      QString::fromStdString(e.severity), QString::fromStdString(e.status),
                      QString::fromStdString(e.detail), timeText(e.timestamp)});
}
// Fills the analytics cards and metrics table from bank_.report().
void MainWindow::refreshAnalytics() {
    QWidget* page = pageStack_->currentWidget();
    auto* grid = page->findChild<QGridLayout*>();
    auto* t = page->findChild<QTableWidget*>("analyticsTable");
    if (!grid || !t)
        return;
    Report r = bank_.report();
    const QStringList titles = {"Deposits", "Withdrawals", "Transfers", "Open alerts"};
    const QStringList values = {QString::fromStdString(moneyText(r.deposits)),
                                QString::fromStdString(moneyText(r.withdrawals)),
                                QString::fromStdString(moneyText(r.transfers)),
                                QString::number(r.openAlerts)};
    for (int i = 0; i < 4; ++i) {
        auto* old = grid->itemAt(i)->widget();
        grid->replaceWidget(old, makeCard(titles[i], values[i]));
        old->deleteLater();
    }
    clearRows(t);
    appendRow(t, {"Account balances", QString::fromStdString(moneyText(r.totalBalances)),
                  "Current total across all accounts"});
    appendRow(t,
              {"Active accounts", QString::number(r.activeAccounts), "Accounts currently enabled"});
    appendRow(t, {"Successful transactions", QString::number(r.successful),
                  "Successful records in the snapshot"});
    appendRow(
        t, {"Failed transactions", QString::number(r.failed), "Rejected or unsuccessful attempts"});
    appendRow(t, {"Loan exposure", QString::fromStdString(moneyText(r.loanExposure)),
                  "Outstanding active/defaulted loan amount"});
    appendRow(t, {"Active loans", QString::number(r.activeLoans), "Loans with outstanding status"});
}
