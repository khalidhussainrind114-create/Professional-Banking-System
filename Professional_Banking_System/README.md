# Professional Banking System

A C++17 banking simulation project with a Qt 6 desktop interface. The project is organized around a banking service layer, file-based persistence, data-structure implementations, and automated tests.

> **Educational project:** This software is a simulation for learning and demonstration. It is not intended for real banking, handling real customer information, or processing actual financial transactions.

## Features

- Customer and bank-account management
- Deposits, withdrawals, transfers, and transaction reversals
- Bill payments and mobile top-ups
- Beneficiaries and scheduled standing orders
- Fixed deposits and simulated debit cards
- Loan applications, approval, disbursement, and repayment
- Customer-service queue and security/fraud alerts
- Reports and data export functionality
- File-based storage with backup and recovery support
- Input validation and automated tests
- Data-structure implementations including a hash table, record indexes, algorithms, and a circular queue

## Technology

- **Language:** C++17
- **Desktop GUI:** Qt 6 Widgets (Qt 6.2 or later)
- **Build system:** CMake 3.16 or later
- **Tests:** CTest

## Project structure

```text
Professional_Banking_System/
├── CMakeLists.txt
├── CMakePresets.json
├── include/
│   └── banking/
│       ├── dsa/
│       └── gui/
├── resources/
│   ├── resources.qrc
│   └── theme.qss
├── scripts/
│   └── build_windows.ps1
├── src/
│   ├── BankSystem.cpp
│   ├── Exports.cpp
│   ├── MainWindow.cpp
│   ├── Storage.cpp
│   ├── gui_main.cpp
│   └── main.cpp
└── tests/
```

## Build on Windows

### Requirements

1. A C++17 compiler compatible with your Qt kit (for example, MinGW 64-bit).
2. Qt 6 with the **Widgets** component installed.
3. CMake 3.16 or later.
4. Ninja (recommended) or another CMake-supported generator.

### Using Qt Creator

1. Extract or clone this repository.
2. Open the folder containing `CMakeLists.txt` in Qt Creator.
3. Select a Qt 6 kit that matches your compiler (for example, a MinGW 64-bit kit).
4. Configure the project and build the `banking_desktop` target.
5. Run the desktop application from Qt Creator.

### Using PowerShell

Set `Qt6_DIR` to the Qt 6 CMake package directory for the kit you are using, then run the supplied build script from the project root:

```powershell
$env:Qt6_DIR = "C:\Qt\<version>\mingw_64\lib\cmake\Qt6"
.\scripts\build_windows.ps1
```

Replace `<version>` with the installed Qt version and adjust the path if your Qt kit is installed elsewhere. The script configures and builds the desktop application and test targets, runs the tests, and attempts to deploy the Qt runtime files.

## Build and run tests without the desktop GUI

The core library and automated tests can be built without Qt by disabling the desktop target:

```bash
cmake -S . -B build-tests -DBUILD_DESKTOP=OFF
cmake --build build-tests
ctest --test-dir build-tests --output-on-failure
```

## Data files

The desktop application stores its simulation data in a `data` directory beside the executable. Do not commit real personal, customer, or financial information. The repository's `.gitignore` excludes generated build output and local data files.

## Repository notes

- No license has been added. Unless a license is added, normal copyright applies; public visibility alone does not grant permission to reuse, modify, or redistribute the code.
- Contributions and issue reports should describe reproducible behavior and include relevant build/compiler details.
