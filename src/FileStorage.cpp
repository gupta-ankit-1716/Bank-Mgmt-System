#include "FileStorage.h"
#include <mysql/mysql.h>
#include <iostream>
#include <sstream>
#include <iomanip>
#include <cstdlib>

namespace {
    std::string escapeSQL(MYSQL* conn, const std::string& input) {
        std::string escaped(input.size() * 2 + 1, '\0');
        unsigned long len = mysql_real_escape_string(conn, &escaped[0], input.c_str(), input.size());
        escaped.resize(len);
        return escaped;
    }

    bool execSQL(MYSQL* conn, const std::string& query) {
        if (mysql_query(conn, query.c_str()) != 0) {
            std::cerr << "[MySQL Error] " << mysql_error(conn) << "\n  Query: " << query << std::endl;
            return false;
        }
        return true;
    }

    std::string safeStr(const char* val) {
        return val ? std::string(val) : "";
    }

    bool ensureSchema(MYSQL* conn) {
        const char* tables[] = {
            "CREATE TABLE IF NOT EXISTS users ("
            "  userId VARCHAR(64) PRIMARY KEY,"
            "  role VARCHAR(32) NOT NULL,"
            "  name VARCHAR(128) NOT NULL,"
            "  passwordHash VARCHAR(64) NOT NULL,"
            "  phoneOrEmpId VARCHAR(64) NOT NULL,"
            "  kycOrDept VARCHAR(128) NOT NULL"
            ") ENGINE=InnoDB;",

            "CREATE TABLE IF NOT EXISTS accounts ("
            "  accountNumber VARCHAR(64) PRIMARY KEY,"
            "  customerId VARCHAR(64) NOT NULL,"
            "  accountType VARCHAR(32) NOT NULL,"
            "  balance DOUBLE NOT NULL,"
            "  isBlocked TINYINT(1) NOT NULL,"
            "  rateOrOverdraft DOUBLE NOT NULL,"
            "  minBalance DOUBLE NOT NULL"
            ") ENGINE=InnoDB;",

            "CREATE TABLE IF NOT EXISTS cards ("
            "  cardNumber VARCHAR(64) PRIMARY KEY,"
            "  customerId VARCHAR(64) NOT NULL,"
            "  pinHash VARCHAR(64) NOT NULL,"
            "  cardType VARCHAR(32) NOT NULL,"
            "  creditLimit DOUBLE NOT NULL,"
            "  currentDebt DOUBLE NOT NULL,"
            "  blockStatus TINYINT(1) NOT NULL"
            ") ENGINE=InnoDB;",

            "CREATE TABLE IF NOT EXISTS loans ("
            "  loanId VARCHAR(64) PRIMARY KEY,"
            "  customerId VARCHAR(64) NOT NULL,"
            "  principal DOUBLE NOT NULL,"
            "  interestRate DOUBLE NOT NULL,"
            "  tenureMonths INT NOT NULL,"
            "  outstandingBalance DOUBLE NOT NULL,"
            "  isApproved TINYINT(1) NOT NULL"
            ") ENGINE=InnoDB;",

            "CREATE TABLE IF NOT EXISTS transactions ("
            "  transactionId VARCHAR(64) PRIMARY KEY,"
            "  accountNumber VARCHAR(64) NOT NULL,"
            "  timestamp VARCHAR(64) NOT NULL,"
            "  type VARCHAR(32) NOT NULL,"
            "  amount DOUBLE NOT NULL,"
            "  postBalance DOUBLE NOT NULL"
            ") ENGINE=InnoDB;"
        };

        for (const char* ddl : tables) {
            if (!execSQL(conn, ddl)) return false;
        }
        return true;
    }
}

FileStorage::FileStorage(const std::string&)
    : dbHost("127.0.0.1"), dbUser("root"), dbPass(""), dbName("royalmint_db"), dbPort(3306) {
    const char* envPass = std::getenv("ROYALMINT_DB_PASS");
    if (envPass) dbPass = envPass;
}

FileStorage::~FileStorage() {}

bool FileStorage::saveAll(const std::vector<User*>& users, const std::vector<Account*>& accounts,
                          const std::vector<Loan*>& loans) const {
    MYSQL* conn = mysql_init(nullptr);
    if (!conn) return false;

    if (!mysql_real_connect(conn, dbHost.c_str(), dbUser.c_str(), dbPass.c_str(),
                            dbName.c_str(), dbPort, nullptr, 0)) {
        std::cerr << "[MySQL Connect Error] " << mysql_error(conn) << std::endl;
        mysql_close(conn);
        return false;
    }

    if (!ensureSchema(conn)) {
        mysql_close(conn);
        return false;
    }

    execSQL(conn, "START TRANSACTION;");

    // 1. Insert newly registered users; on duplicate, update kycOrDept so KYC
    //    verification (or an employee's department) persists across restarts
    for (const User* u : users) {
        std::string f5, f6;
        if (u->getRole() == "CUSTOMER") {
            const Customer* cust = dynamic_cast<const Customer*>(u);
            f5 = cust ? cust->getPhone() : "";
            f6 = (cust && cust->isKYC()) ? "1" : "0";
        } else {
            const BankEmployee* emp = dynamic_cast<const BankEmployee*>(u);
            f5 = emp ? emp->getEmployeeId() : "";
            f6 = emp ? emp->getDepartment() : "";
        }

        std::ostringstream q;
        q << "INSERT INTO users (userId, role, name, passwordHash, phoneOrEmpId, kycOrDept) VALUES ('"
          << escapeSQL(conn, u->getId()) << "','"
          << escapeSQL(conn, u->getRole()) << "','"
          << escapeSQL(conn, u->getName()) << "','"
          << escapeSQL(conn, u->getPasswordHash()) << "','"
          << escapeSQL(conn, f5) << "','"
          << escapeSQL(conn, f6) << "') "
          << "ON DUPLICATE KEY UPDATE kycOrDept = VALUES(kycOrDept);";
        execSQL(conn, q.str());

        // 2. Insert new cards & update existing card debt/blockStatus in-place
        if (u->getRole() == "CUSTOMER") {
            const Customer* cust = dynamic_cast<const Customer*>(u);
            if (cust) {
                for (const Card* c : cust->getCards()) {
                    std::ostringstream cq;
                    cq << std::fixed << std::setprecision(2);
                    cq << "INSERT INTO cards (cardNumber, customerId, pinHash, cardType, creditLimit, currentDebt, blockStatus) VALUES ('"
                       << escapeSQL(conn, c->getCardNumber()) << "','"
                       << escapeSQL(conn, cust->getId()) << "','"
                       << escapeSQL(conn, c->getPinHash()) << "','"
                       << escapeSQL(conn, c->getCardType()) << "',"
                       << c->getCreditLimit() << ","
                       << c->getCurrentDebt() << ","
                       << (c->isBlocked() ? 1 : 0) << ") "
                       << "ON DUPLICATE KEY UPDATE currentDebt = VALUES(currentDebt), blockStatus = VALUES(blockStatus);";
                    execSQL(conn, cq.str());
                }
            }
        }
    }

    // 3. Insert new accounts & update existing balance/isBlocked in-place
    for (const Account* a : accounts) {
        double rateOrOd = 0.0, minBal = 0.0;
        if (a->getAccountType() == "SAVINGS") {
            const SavingsAccount* sav = dynamic_cast<const SavingsAccount*>(a);
            if (sav) {
                rateOrOd = sav->getInterestRate();
                minBal = sav->getMinBalance();
            }
        } else {
            const CurrentAccount* cur = dynamic_cast<const CurrentAccount*>(a);
            if (cur) rateOrOd = cur->getOverdraftLimit();
        }

        std::ostringstream aq;
        aq << std::fixed << std::setprecision(2);
        aq << "INSERT INTO accounts (accountNumber, customerId, accountType, balance, isBlocked, rateOrOverdraft, minBalance) VALUES ('"
           << escapeSQL(conn, a->getAccountNumber()) << "','"
           << escapeSQL(conn, a->getCustomerId()) << "','"
           << escapeSQL(conn, a->getAccountType()) << "',"
           << a->getBalance() << ","
           << (a->getBlockedStatus() ? 1 : 0) << ","
           << rateOrOd << ","
           << minBal << ") "
           << "ON DUPLICATE KEY UPDATE balance = VALUES(balance), isBlocked = VALUES(isBlocked);";
        execSQL(conn, aq.str());

        // 4. Append only new transactions (skips already-persisted transactionIds)
        for (const Transaction* t : a->getHistory()) {
            std::ostringstream tq;
            tq << std::fixed << std::setprecision(2);
            tq << "INSERT IGNORE INTO transactions (transactionId, accountNumber, timestamp, type, amount, postBalance) VALUES ('"
               << escapeSQL(conn, t->getTransactionId()) << "','"
               << escapeSQL(conn, a->getAccountNumber()) << "','"
               << escapeSQL(conn, t->getTimestamp()) << "','"
               << escapeSQL(conn, t->getType()) << "',"
               << t->getAmount() << ","
               << t->getPostBalance() << ");";
            execSQL(conn, tq.str());
        }
    }

    // 5. Insert new loans & update existing approval status / outstandingBalance in-place
    for (const Loan* l : loans) {
        std::ostringstream lq;
        lq << std::fixed << std::setprecision(2);
        lq << "INSERT INTO loans (loanId, customerId, principal, interestRate, tenureMonths, outstandingBalance, isApproved) VALUES ('"
           << escapeSQL(conn, l->getLoanId()) << "','"
           << escapeSQL(conn, l->getCustomerId()) << "',"
           << l->getPrincipal() << ","
           << l->getInterestRate() << ","
           << l->getTenureMonths() << ","
           << l->getOutstandingBalance() << ","
           << (l->getApprovalStatus() ? 1 : 0) << ") "
           << "ON DUPLICATE KEY UPDATE outstandingBalance = VALUES(outstandingBalance), isApproved = VALUES(isApproved);";
        execSQL(conn, lq.str());
    }

    execSQL(conn, "COMMIT;");
    mysql_close(conn);
    return true;
}

bool FileStorage::loadAll(std::vector<User*>& externalUserPool, std::vector<User*>& serviceUsers,
                          std::vector<Account*>& accounts, std::vector<Loan*>& loans) const {
    MYSQL* conn = mysql_init(nullptr);
    if (!conn) return false;

    if (!mysql_real_connect(conn, dbHost.c_str(), dbUser.c_str(), dbPass.c_str(),
                            dbName.c_str(), dbPort, nullptr, 0)) {
        std::cerr << "[MySQL Connect Error] " << mysql_error(conn) << std::endl;
        mysql_close(conn);
        return false;
    }

    if (!ensureSchema(conn)) {
        mysql_close(conn);
        return false;
    }

    if (execSQL(conn, "SELECT userId, role, name, passwordHash, phoneOrEmpId, kycOrDept FROM users;")) {
        MYSQL_RES* res = mysql_store_result(conn);
        if (res) {
            MYSQL_ROW row;
            while ((row = mysql_fetch_row(res))) {
                std::string id = safeStr(row[0]), role = safeStr(row[1]), name = safeStr(row[2]);
                std::string passHash = safeStr(row[3]), f5 = safeStr(row[4]), f6 = safeStr(row[5]);
                User* createdUser = nullptr;
                if (role == "CUSTOMER") {
                    createdUser = new Customer(id, name, passHash, f5, f6 == "1");
                } else if (role == "EMPLOYEE") {
                    createdUser = new BankEmployee(id, name, passHash, f5, f6);
                }
                if (createdUser) {
                    externalUserPool.push_back(createdUser);
                    serviceUsers.push_back(createdUser);
                }
            }
            mysql_free_result(res);
        }
    }

    if (execSQL(conn, "SELECT customerId, cardNumber, pinHash, cardType, creditLimit, currentDebt, blockStatus FROM cards;")) {
        MYSQL_RES* res = mysql_store_result(conn);
        if (res) {
            MYSQL_ROW row;
            while ((row = mysql_fetch_row(res))) {
                std::string custId = safeStr(row[0]);
                for (User* u : serviceUsers) {
                    if (u->getId() == custId && u->getRole() == "CUSTOMER") {
                        Customer* cust = dynamic_cast<Customer*>(u);
                        if (cust) {
                            cust->issueNewCard(safeStr(row[1]), safeStr(row[2]), safeStr(row[3]),
                                               std::stod(safeStr(row[4])), std::stod(safeStr(row[5])),
                                               std::stoi(safeStr(row[6])) == 1);
                        }
                        break;
                    }
                }
            }
            mysql_free_result(res);
        }
    }

    if (execSQL(conn, "SELECT accountNumber, customerId, accountType, balance, isBlocked, rateOrOverdraft, minBalance FROM accounts;")) {
        MYSQL_RES* res = mysql_store_result(conn);
        if (res) {
            MYSQL_ROW row;
            while ((row = mysql_fetch_row(res))) {
                std::string type = safeStr(row[2]);
                Account* acc = nullptr;
                if (type == "SAVINGS" || type == "Savings") {
                    acc = new SavingsAccount(safeStr(row[0]), safeStr(row[1]), std::stod(safeStr(row[3])),
                                             std::stod(safeStr(row[5])), std::stod(safeStr(row[6])),
                                             std::stoi(safeStr(row[4])) == 1);
                } else if (type == "CURRENT" || type == "Current") {
                    acc = new CurrentAccount(safeStr(row[0]), safeStr(row[1]), std::stod(safeStr(row[3])),
                                             std::stod(safeStr(row[5])), std::stoi(safeStr(row[4])) == 1);
                }
                if (acc) accounts.push_back(acc);
            }
            mysql_free_result(res);
        }
    }

    if (execSQL(conn, "SELECT accountNumber, transactionId, timestamp, type, amount, postBalance FROM transactions ORDER BY timestamp ASC, transactionId ASC;")) {
        MYSQL_RES* res = mysql_store_result(conn);
        if (res) {
            MYSQL_ROW row;
            while ((row = mysql_fetch_row(res))) {
                std::string accNum = safeStr(row[0]);
                for (Account* acc : accounts) {
                    if (acc->getAccountNumber() == accNum) {
                        acc->recordTransaction(safeStr(row[1]), safeStr(row[2]), safeStr(row[3]),
                                               std::stod(safeStr(row[4])), std::stod(safeStr(row[5])));
                        break;
                    }
                }
            }
            mysql_free_result(res);
        }
    }

    if (execSQL(conn, "SELECT loanId, customerId, principal, interestRate, tenureMonths, outstandingBalance, isApproved FROM loans;")) {
        MYSQL_RES* res = mysql_store_result(conn);
        if (res) {
            MYSQL_ROW row;
            while ((row = mysql_fetch_row(res))) {
                loans.push_back(new Loan(safeStr(row[0]), safeStr(row[1]), std::stod(safeStr(row[2])),
                                         std::stod(safeStr(row[3])), std::stoi(safeStr(row[4])),
                                         std::stod(safeStr(row[5])), std::stoi(safeStr(row[6])) == 1));
            }
            mysql_free_result(res);
        }
    }

    mysql_close(conn);
    return true;
}