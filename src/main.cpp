#include <vector>
#include <string>
#include <iostream>
#include <mutex>
#include "httplib.h"
#include "json.hpp"
#include "User.h"
#include "Account.h"
#include "Card.h"
#include "Loan.h"
#include "Transaction.h"
#include "FileStorage.h"
#include "BankService.h"

using json = nlohmann::json;

namespace {
    std::string statusToString(TransactionStatus st) {
        switch (st) {
            case TransactionStatus::SUCCESS:            return "SUCCESS";
            case TransactionStatus::ACCOUNT_NOT_FOUND:  return "ACCOUNT_NOT_FOUND";
            case TransactionStatus::INSUFFICIENT_FUNDS: return "INSUFFICIENT_FUNDS";
            case TransactionStatus::ACCOUNT_BLOCKED:    return "ACCOUNT_BLOCKED";
            case TransactionStatus::INVALID_AMOUNT:     return "INVALID_AMOUNT";
        }
        return "UNKNOWN_ERROR";
    }
}

int main() {
    std::vector<User*> externalUserPool;
    FileStorage storage("data/");
    BankService bank;

    bank.loadState(storage, externalUserPool);

    if (bank.findUser("ADMIN01") == nullptr) {
        BankEmployee* defaultAdmin = new BankEmployee(
            "ADMIN01", "System Administrator", "admin123", "EMP-001", "Central Operations"
        );
        externalUserPool.push_back(defaultAdmin);
        bank.addUser(defaultAdmin);
        bank.saveState(storage);
    }



    httplib::Server svr;
    std::mutex apiMutex;

    svr.set_default_headers({
        {"Access-Control-Allow-Origin", "*"},
        {"Access-Control-Allow-Methods", "GET, POST, OPTIONS"},
        {"Access-Control-Allow-Headers", "Content-Type"}
    });
    svr.Options(R"(.*)", [](const httplib::Request&, httplib::Response& res) {
        res.status = 200;
    });

    svr.set_mount_point("/", "./web");

    // 1. POST /api/register
    svr.Post("/api/register", [&](const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::mutex> lock(apiMutex);
        try {
            auto body = json::parse(req.body);
            std::string id    = body.at("userId").get<std::string>();
            std::string name  = body.at("name").get<std::string>();
            std::string phone = body.at("phone").get<std::string>();
            std::string pass  = body.at("password").get<std::string>();

            if (id.empty() || name.empty() || pass.empty() || bank.findUser(id) != nullptr) {
                res.status = 400;
                res.set_content(R"json({"error":"User ID already exists or invalid input"})json", "application/json");
                return;
            }

            Customer* newCust = new Customer(id, name, pass, phone, false);
            externalUserPool.push_back(newCust);
            bank.addUser(newCust);
            bank.saveState(storage);

            res.set_content(R"json({"message":"Registered successfully. Awaiting Employee KYC verification."})json", "application/json");
        } catch (...) {
            res.status = 400;
            res.set_content(R"json({"error":"Malformed JSON payload"})json", "application/json");
        }
    });

    // 2. POST /api/login
    svr.Post("/api/login", [&](const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::mutex> lock(apiMutex);
        try {
            auto body = json::parse(req.body);
            std::string id   = body.at("userId").get<std::string>();
            std::string pass = body.at("password").get<std::string>();

            User* u = bank.authenticate(id, pass);
            if (!u) {
                res.status = 401;
                res.set_content(R"json({"error":"Invalid User ID or Password"})json", "application/json");
                return;
            }

            json resp = {
                {"userId", u->getId()},
                {"name", u->getName()},
                {"role", u->getRole()},
                {"details", u->getRoleDetails()}
            };
            if (u->getRole() == "CUSTOMER") {
                Customer* cust = dynamic_cast<Customer*>(u);
                resp["kycVerified"] = cust ? cust->isKYC() : false;
                resp["phone"] = cust ? cust->getPhone() : "";
            }
            res.set_content(resp.dump(), "application/json");
        } catch (...) {
            res.status = 400;
            res.set_content(R"json({"error":"Malformed JSON payload"})json", "application/json");
        }
    });

    // 3. GET /api/customer/:id
    svr.Get(R"(/api/customer/([A-Za-z0-9_-]+))", [&](const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::mutex> lock(apiMutex);
        std::string custId = req.matches[1];
        Customer* cust = dynamic_cast<Customer*>(bank.findUser(custId));
        if (!cust) {
            res.status = 404;
            res.set_content(R"json({"error":"Customer not found"})json", "application/json");
            return;
        }

        json accList = json::array();
        json txnList = json::array();
        double totalBalance = 0.0;

        for (Account* a : bank.getCustomerAccounts(custId)) {
            totalBalance += a->getBalance();
            accList.push_back({
                {"accountNumber", a->getAccountNumber()},
                {"type", a->getAccountType()},
                {"balance", a->getBalance()},
                {"isBlocked", a->getBlockedStatus()}
            });
            for (const Transaction* t : a->getHistory()) {
                txnList.push_back({
                    {"accountNumber", a->getAccountNumber()},
                    {"transactionId", t->getTransactionId()},
                    {"timestamp", t->getTimestamp()},
                    {"type", t->getType()},
                    {"amount", t->getAmount()},
                    {"postBalance", t->getPostBalance()}
                });
            }
        }

        json cardList = json::array();
        for (const Card* c : cust->getCards()) {
            cardList.push_back({
                {"cardNumber", c->getCardNumber()},
                {"cardType", c->getCardType()},
                {"creditLimit", c->getCreditLimit()},
                {"currentDebt", c->getCurrentDebt()},
                {"isBlocked", c->isBlocked()}
            });
        }

        json loanList = json::array();
        for (const Loan* l : bank.getCustomerLoans(custId)) {
            loanList.push_back({
                {"loanId", l->getLoanId()},
                {"principal", l->getPrincipal()},
                {"interestRate", l->getInterestRate()},
                {"tenureMonths", l->getTenureMonths()},
                {"emi", l->calculateEMI()},
                {"outstandingBalance", l->getOutstandingBalance()},
                {"isApproved", l->getApprovalStatus()}
            });
        }

        json resp = {
            {"userId", cust->getId()},
            {"name", cust->getName()},
            {"phone", cust->getPhone()},
            {"kycVerified", cust->isKYC()},
            {"totalBalance", totalBalance},
            {"accounts", accList},
            {"transactions", txnList},
            {"cards", cardList},
            {"loans", loanList}
        };
        res.set_content(resp.dump(), "application/json");
    });

    // 4. POST /api/accounts
    svr.Post("/api/accounts", [&](const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::mutex> lock(apiMutex);
        try {
            auto body = json::parse(req.body);
            std::string accNum = body.at("accountNumber").get<std::string>();
            std::string custId = body.at("customerId").get<std::string>();
            std::string type   = body.at("type").get<std::string>();
            double initBal     = body.at("initialBalance").get<double>();

            if (!bank.createAccount(accNum, custId, type, initBal)) {
                res.status = 400;
                res.set_content(R"json({"error":"Account creation failed: verify KYC, unique account ID, or min ₹500 for Savings"})json", "application/json");
                return;
            }
            bank.saveState(storage);
            res.set_content(R"json({"message":"Account created successfully"})json", "application/json");
        } catch (...) {
            res.status = 400;
            res.set_content(R"json({"error":"Invalid request payload"})json", "application/json");
        }
    });

    // 5. POST /api/deposit
    svr.Post("/api/deposit", [&](const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::mutex> lock(apiMutex);
        try {
            auto body = json::parse(req.body);
            std::string accNum = body.at("accountNumber").get<std::string>();
            double amount      = body.at("amount").get<double>();

            TransactionStatus st = bank.deposit(accNum, amount);
            if (st != TransactionStatus::SUCCESS) {
                res.status = 400;
                res.set_content(json({{"error", statusToString(st)}}).dump(), "application/json");
                return;
            }
            bank.saveState(storage);
            res.set_content(R"json({"message":"Deposit completed"})json", "application/json");
        } catch (...) {
            res.status = 400;
            res.set_content(R"json({"error":"Invalid request payload"})json", "application/json");
        }
    });

    // 6. POST /api/withdraw
    svr.Post("/api/withdraw", [&](const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::mutex> lock(apiMutex);
        try {
            auto body = json::parse(req.body);
            std::string accNum = body.at("accountNumber").get<std::string>();
            double amount      = body.at("amount").get<double>();

            TransactionStatus st = bank.withdraw(accNum, amount);
            if (st != TransactionStatus::SUCCESS) {
                res.status = 400;
                res.set_content(json({{"error", statusToString(st)}}).dump(), "application/json");
                return;
            }
            bank.saveState(storage);
            res.set_content(R"json({"message":"Withdrawal completed"})json", "application/json");
        } catch (...) {
            res.status = 400;
            res.set_content(R"json({"error":"Invalid request payload"})json", "application/json");
        }
    });

    // 7. POST /api/transfer
    svr.Post("/api/transfer", [&](const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::mutex> lock(apiMutex);
        try {
            auto body = json::parse(req.body);
            std::string fromAcc = body.at("fromAccount").get<std::string>();
            std::string toAcc   = body.at("toAccount").get<std::string>();
            double amount       = body.at("amount").get<double>();

            TransactionStatus st = bank.transfer(fromAcc, toAcc, amount);
            if (st != TransactionStatus::SUCCESS) {
                res.status = 400;
                res.set_content(json({{"error", statusToString(st)}}).dump(), "application/json");
                return;
            }
            bank.saveState(storage);
            res.set_content(R"json({"message":"Atomic transfer completed"})json", "application/json");
        } catch (...) {
            res.status = 400;
            res.set_content(R"json({"error":"Invalid request payload"})json", "application/json");
        }
    });

    // 8. POST /api/cards/issue & POST /api/cards/block
    svr.Post("/api/cards/issue", [&](const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::mutex> lock(apiMutex);
        try {
            auto body = json::parse(req.body);
            std::string custId = body.at("customerId").get<std::string>();
            std::string num    = body.at("cardNumber").get<std::string>();
            std::string pin    = body.at("pin").get<std::string>();
            std::string type   = body.at("cardType").get<std::string>();
            double limit       = body.value("creditLimit", 0.0);

            Customer* cust = dynamic_cast<Customer*>(bank.findUser(custId));
            if (!cust || num.empty() || pin.empty()) {
                res.status = 400;
                res.set_content(R"json({"error":"Customer not found or invalid card details"})json", "application/json");
                return;
            }
            cust->issueNewCard(num, pin, type, limit);
            bank.saveState(storage);
            res.set_content(R"json({"message":"Card issued successfully"})json", "application/json");
        } catch (...) {
            res.status = 400;
            res.set_content(R"json({"error":"Invalid request payload"})json", "application/json");
        }
    });

    svr.Post("/api/cards/block", [&](const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::mutex> lock(apiMutex);
        try {
            auto body = json::parse(req.body);
            std::string custId = body.at("customerId").get<std::string>();
            std::string num    = body.at("cardNumber").get<std::string>();

            Customer* cust = dynamic_cast<Customer*>(bank.findUser(custId));
            if (!cust) {
                res.status = 404;
                res.set_content(R"json({"error":"Customer not found"})json", "application/json");
                return;
            }
            for (Card* c : cust->getCards()) {
                if (c->getCardNumber() == num) {
                    if (c->isBlocked()) c->unblockCard();
                    else c->blockCard();
                    bank.saveState(storage);
                    res.set_content(R"json({"message":"Card block status toggled"})json", "application/json");
                    return;
                }
            }
            res.status = 404;
            res.set_content(R"json({"error":"Card not found"})json", "application/json");
        } catch (...) {
            res.status = 400;
            res.set_content(R"json({"error":"Invalid request payload"})json", "application/json");
        }
    });

    // 9. POST /api/loans/apply & POST /api/loans/repay
    svr.Post("/api/loans/apply", [&](const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::mutex> lock(apiMutex);
        try {
            auto body = json::parse(req.body);
            std::string loanId = body.at("loanId").get<std::string>();
            std::string custId = body.at("customerId").get<std::string>();
            double principal   = body.at("principal").get<double>();
            double rate        = body.at("interestRate").get<double>();
            int tenure         = body.at("tenureMonths").get<int>();

            Loan* l = bank.applyForLoan(loanId, custId, principal, rate, tenure);
            if (!l) {
                res.status = 400;
                res.set_content(R"json({"error":"Loan application failed: verify KYC or unique Loan ID"})json", "application/json");
                return;
            }
            bank.saveState(storage);
            res.set_content(json({{"message", "Loan application submitted"}, {"emi", l->calculateEMI()}}).dump(), "application/json");
        } catch (...) {
            res.status = 400;
            res.set_content(R"json({"error":"Invalid request payload"})json", "application/json");
        }
    });

    svr.Post("/api/loans/repay", [&](const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::mutex> lock(apiMutex);
        try {
            auto body = json::parse(req.body);
            std::string loanId  = body.at("loanId").get<std::string>();
            std::string fromAcc = body.at("fromAccount").get<std::string>();

            if (!bank.repayLoanEMI(loanId, fromAcc)) {
                res.status = 400;
                res.set_content(R"json({"error":"EMI repayment failed: check approval status or account funds"})json", "application/json");
                return;
            }
            bank.saveState(storage);
            res.set_content(R"json({"message":"Monthly EMI paid successfully"})json", "application/json");
        } catch (...) {
            res.status = 400;
            res.set_content(R"json({"error":"Invalid request payload"})json", "application/json");
        }
    });

    // 10. ADMIN / EMPLOYEE ENDPOINTS
    svr.Get("/api/admin/overview", [&](const httplib::Request&, httplib::Response& res) {
        std::lock_guard<std::mutex> lock(apiMutex);
        json usersJson = json::array();
        for (const User* u : bank.getAllUsers()) {
            json item = {
                {"userId", u->getId()},
                {"name", u->getName()},
                {"role", u->getRole()},
                {"details", u->getRoleDetails()}
            };
            if (u->getRole() == "CUSTOMER") {
                const Customer* c = dynamic_cast<const Customer*>(u);
                item["kycVerified"] = c ? c->isKYC() : false;
            }
            usersJson.push_back(item);
        }

        json accsJson = json::array();
        for (const Account* a : bank.getAllAccounts()) {
            accsJson.push_back({
                {"accountNumber", a->getAccountNumber()},
                {"customerId", a->getCustomerId()},
                {"type", a->getAccountType()},
                {"balance", a->getBalance()},
                {"isBlocked", a->getBlockedStatus()}
            });
        }

        json loansJson = json::array();
        for (const Loan* l : bank.getAllLoans()) {
            loansJson.push_back({
                {"loanId", l->getLoanId()},
                {"customerId", l->getCustomerId()},
                {"principal", l->getPrincipal()},
                {"emi", l->calculateEMI()},
                {"outstandingBalance", l->getOutstandingBalance()},
                {"isApproved", l->getApprovalStatus()}
            });
        }

        json resp = {
            {"totalAccounts", Account::getAccountCount()},
            {"totalLiquidity", bank.auditSystemBalances()},
            {"users", usersJson},
            {"accounts", accsJson},
            {"loans", loansJson}
        };
        res.set_content(resp.dump(), "application/json");
    });

    svr.Post("/api/admin/kyc", [&](const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::mutex> lock(apiMutex);
        try {
            auto body = json::parse(req.body);
            std::string custId = body.at("customerId").get<std::string>();
            if (!bank.verifyCustomerKYC(custId)) {
                res.status = 404;
                res.set_content(R"json({"error":"Customer not found"})json", "application/json");
                return;
            }
            bank.saveState(storage);
            res.set_content(R"json({"message":"KYC Verified"})json", "application/json");
        } catch (...) {
            res.status = 400;
            res.set_content(R"json({"error":"Invalid request payload"})json", "application/json");
        }
    });

    svr.Post("/api/admin/account-block", [&](const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::mutex> lock(apiMutex);
        try {
            auto body = json::parse(req.body);
            std::string accNum = body.at("accountNumber").get<std::string>();
            bool status        = body.at("isBlocked").get<bool>();
            if (!bank.setAccountBlockStatus(accNum, status)) {
                res.status = 404;
                res.set_content(R"json({"error":"Account not found"})json", "application/json");
                return;
            }
            bank.saveState(storage);
            res.set_content(R"json({"message":"Account block status updated"})json", "application/json");
        } catch (...) {
            res.status = 400;
            res.set_content(R"json({"error":"Invalid request payload"})json", "application/json");
        }
    });

    svr.Post("/api/admin/loan-approve", [&](const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::mutex> lock(apiMutex);
        try {
            auto body = json::parse(req.body);
            std::string loanId = body.at("loanId").get<std::string>();
            if (!bank.approveLoan(loanId)) {
                res.status = 400;
                res.set_content(R"json({"error":"Loan not found or already approved"})json", "application/json");
                return;
            }
            bank.saveState(storage);
            res.set_content(R"json({"message":"Loan approved and principal disbursed"})json", "application/json");
        } catch (...) {
            res.status = 400;
            res.set_content(R"json({"error":"Invalid request payload"})json", "application/json");
        }
    });

    svr.Post("/api/admin/apply-interest", [&](const httplib::Request&, httplib::Response& res) {
        std::lock_guard<std::mutex> lock(apiMutex);
        int count = 0;
        for (Account* a : bank.getAllAccounts()) {
            SavingsAccount* sav = dynamic_cast<SavingsAccount*>(a);
            if (sav) {
                sav->applyInterest();
                ++count;
            }
        }
        bank.saveState(storage);
        res.set_content(json({{"message", "Annual interest applied"}, {"accountsUpdated", count}}).dump(), "application/json");
    });

    std::cout << "====================================================\n";
    std::cout << "  C++ Bank Management REST Server Running!\n";
    std::cout << "  Open in browser: http://localhost:8080\n";
    std::cout << "  (Press Ctrl+C to stop server)\n";
    std::cout << "====================================================\n";

    svr.listen("0.0.0.0", 8080);

    for (User* u : externalUserPool) {
        delete u;
    }
    externalUserPool.clear();
    return 0;
}