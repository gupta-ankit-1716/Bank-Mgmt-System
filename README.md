# RoyalMint Bank — Bank Management System

A full-stack **Bank Management System** engineered in **C++17** using core **Object-Oriented Programming (OOP)** principles, backed by a **MySQL** relational database (`royalmint_db`), and served via an embedded **REST API** (`cpp-httplib`) to a modern web dashboard.

---

## Key Features

* **Role-Based Access Control (RBAC):** Separate portals and workflows for **Customers** and **Bank Employees / Administrators** powered by runtime polymorphism.
* **Account Management:** Supports **Savings Accounts** (with interest rates and minimum balance enforcement) and **Current Accounts** (with configurable overdraft limits).
* **Fund Transfers & Ledger History:** Atomic balance updates across accounts with automatic timestamped `Transaction` receipts.
* **Card Services:** Virtual/physical card issuance, PIN validation, credit limit & debt tracking, and instant card blocking/unblocking.
* **Loan Lifecycle Management:** Customers can apply for loans with tenure and interest calculations; Bank Employees can review and approve pending loan requests.
* **Durable MySQL Persistence:** Real-time synchronization between in-memory C++ domain objects (`BankService`) and MySQL tables (`FileStorage::saveAll` / `loadAll`).
* **Concurrent Web Architecture:** Thread-safe REST endpoints (`std::mutex` + `cpp-httplib`) enabling simultaneous multi-browser sessions (e.g., Customer portal in Safari and Admin terminal in Chrome).

---

## Object-Oriented Architecture

The C++ backend is structured around strict OOP design patterns and separation of concerns:

| OOP Concept | Implementation in RoyalMint Bank |
| :--- | :--- |
| **Abstraction** | `User` and `Account` are abstract base classes defining pure virtual interfaces (`displayDashboard()`, `withdraw()`) and virtual destructors (`~User()`, `~Account()`). |
| **Inheritance** | `Customer` and `BankEmployee` inherit from `User`; `SavingsAccount` and `CurrentAccount` inherit from `Account`. |
| **Runtime Polymorphism** | `BankService` operates on base `User*` and `Account*` pointers, dynamically resolving role-specific dashboards and account-specific withdrawal rules at runtime. |
| **Encapsulation** | Sensitive fields (`passwordHash`, `pinHash`, `balance`, `minBalance`, `overdraftLimit`) are protected/private and mutated only through validated methods. |
| **Composition & Aggregation** | `Customer` owns `Card` (`1` to `0..*`), `Account` owns `Transaction` records (`1` to `0..*`), and `BankService` coordinates `User*`, `Account*`, `Loan*`, and `FileStorage`. |
| **Data Mapper Pattern** | `BankService::saveState()` delegates persistence to `FileStorage`, keeping SQL serialization decoupled from core banking entities. |

---

## Tech Stack

* **Backend Language:** C++17 (`g++`)
* **Web Server & REST Routing:** `cpp-httplib` (`include/httplib.h`)
* **JSON Serialization:** `nlohmann/json` (`include/json.hpp`)
* **Database:** MySQL 8+ (`libmysqlclient` C API)
* **Frontend:** HTML5, CSS3, Vanilla JavaScript (`web/`)

---

## Project Structure

```text
Bank Management System/
├── include/                  # C++ Header Files & Single-Header Libraries
│   ├── Account.h             # Abstract Account, SavingsAccount, CurrentAccount
│   ├── BankService.h         # Central controller & business logic coordinator
│   ├── Card.h                # Debit/Credit card entity & PIN validation
│   ├── FileStorage.h         # MySQL database connector & Data Mapper
│   ├── Loan.h                # Loan entity, EMI/balance & approval state
│   ├── Transaction.h         # Immutable transaction ledger record
│   ├── User.h                # Abstract User, Customer, BankEmployee
│   ├── httplib.h             # Embedded HTTP/REST server library
│   └── json.hpp              # JSON parsing and serialization library
├── src/                      # C++ Implementation Files
│   ├── Account.cpp
│   ├── BankService.cpp
│   ├── Card.cpp
│   ├── FileStorage.cpp
│   ├── Loan.cpp
│   ├── Transaction.cpp
│   ├── User.cpp
│   └── main.cpp              # Server bootstrap, mutex guard & REST API routes
├── web/                      # Frontend Web Application
│   ├── index.html            # Customer & Admin single-page dashboard
│   ├── style.css             # Responsive UI styling
│   ├── app.js                # REST API client & dynamic DOM rendering
│   └── logo.webp             # Brand assets
├── build/                    # Compiled object files (*.o)
├── Makefile                  # Automated build configuration
└── README.md                 # Project documentation
```

---

## Database Setup (`royalmint_db`)

Ensure MySQL Server is running locally on port `3306`, then initialize the database schema:

```sql
CREATE DATABASE IF NOT EXISTS royalmint_db;
USE royalmint_db;

CREATE TABLE IF NOT EXISTS users (
    userId VARCHAR(64) PRIMARY KEY,
    role VARCHAR(32) NOT NULL,
    name VARCHAR(128) NOT NULL,
    passwordHash VARCHAR(64) NOT NULL,
    phoneOrEmpId VARCHAR(64),
    kycOrDept VARCHAR(128)
);

CREATE TABLE IF NOT EXISTS accounts (
    accountNumber VARCHAR(64) PRIMARY KEY,
    customerId VARCHAR(64) NOT NULL,
    accountType VARCHAR(32) NOT NULL,
    balance DOUBLE NOT NULL,
    isBlocked TINYINT(1) DEFAULT 0,
    rateOrLimit DOUBLE DEFAULT 0.0,
    minBalance DOUBLE DEFAULT 0.0
);

CREATE TABLE IF NOT EXISTS cards (
    cardNumber VARCHAR(64) PRIMARY KEY,
    customerId VARCHAR(64) NOT NULL,
    pinHash VARCHAR(64) NOT NULL,
    cardType VARCHAR(32) NOT NULL,
    creditLimit DOUBLE DEFAULT 0.0,
    currentDebt DOUBLE DEFAULT 0.0,
    isBlocked TINYINT(1) DEFAULT 0
);

CREATE TABLE IF NOT EXISTS loans (
    loanId VARCHAR(64) PRIMARY KEY,
    customerId VARCHAR(64) NOT NULL,
    principal DOUBLE NOT NULL,
    interestRate DOUBLE NOT NULL,
    tenureMonths INT NOT NULL,
    outstandingBalance DOUBLE NOT NULL,
    isApproved TINYINT(1) DEFAULT 0
);

CREATE TABLE IF NOT EXISTS transactions (
    transactionId VARCHAR(64) PRIMARY KEY,
    accountNumber VARCHAR(64) NOT NULL,
    timestamp VARCHAR(64) NOT NULL,
    type VARCHAR(32) NOT NULL,
    amount DOUBLE NOT NULL,
    postBalance DOUBLE NOT NULL
);
```

*(Note: On first launch, if no administrator exists in `users`, `main.cpp` automatically seeds a default admin account: **`ADMIN01`** / password **`admin123`**.)*

---

## Build & Run Instructions

### Prerequisites
* `g++` with C++17 support
* MySQL Server & `libmysqlclient` development headers/libraries (e.g., `/usr/local/mysql/include` and `/usr/local/mysql/lib` on macOS)

### Compilation & Execution

1. **Clean and compile the project:**
   ```bash
   make clean && make
   ```

2. **Start the RoyalMint Bank server:**
   ```bash
   ./bank_app
   ```

3. **Access the Web Application:**
   * Open **`http://localhost:8080`** in your browser.
   * **Admin Login:** Use `ADMIN01` / `admin123` to manage customers, inspect accounts, and approve loans.
   * **Customer Login:** Register a new customer via the sign-up tab or log in with an existing customer ID from `royalmint_db`.

---

## REST API Overview

| Method | Endpoint | Description |
| :--- | :--- | :--- |
| `POST` | `/api/login` | Authenticates a Customer or Bank Employee and returns role dashboard state. |
| `POST` | `/api/register` | Registers a new `Customer` and persists to MySQL via `saveState()`. |
| `POST` | `/api/accounts/open` | Opens a new `SavingsAccount` or `CurrentAccount` for a customer. |
| `POST` | `/api/accounts/deposit` | Deposits funds and records a `Transaction`. |
| `POST` | `/api/accounts/withdraw` | Executes polymorphic withdrawal checks and updates balance. |
| `POST` | `/api/accounts/transfer` | Transfers funds between two accounts atomically. |
| `POST` | `/api/cards/issue` | Issues a new card linked to a customer. |
| `POST` | `/api/loans/apply` | Submits a customer loan application. |
| `POST` | `/api/loans/approve` | Approves a pending loan (Bank Employee role). |


License
This project is open source and available for educational and portfolio use.
