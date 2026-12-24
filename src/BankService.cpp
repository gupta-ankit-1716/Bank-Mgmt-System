#include "BankService.h"
#include <ctime> //llib for time
#include <sstream>
#include <iomanip>

BankService::BankService() : nextTxnCounter(1001) {} //default ctor for bankService, doesnt accepts any param from outsie,init TXN internally

BankService::~BankService() {
    // Composition: BankService owns Account* lifecycles and MUST delete them
    for (Account* acc : accounts) {
        delete acc; //deletes obj
    }
    accounts.clear(); //deletes ptr

    // Composition: BankService owns Loan* lifecycles and MUST delete them
    for (Loan* loan : loans) {
        delete loan;
    }
    loans.clear();

    // Aggregation: BankService does NOT own User* lifecycles; do NOT delete users
    users.clear(); //shownn with hollow diamond, users manages its own lifecycle
}

std::string BankService::generateTransactionId() {
    return "TXN" + std::to_string(nextTxnCounter++);
}

std::string BankService::getCurrentTimestamp() const {
    std::time_t now = std::time(nullptr);
    std::tm* localTm = std::localtime(&now);
    std::ostringstream oss;
    oss << std::put_time(localTm, "%Y-%m-%d %H:%M:%S");
    return oss.str();
}

void BankService::addUser(User* user) {
    if (user && !findUser(user->getId())) {
        users.push_back(user);
    }
}

User* BankService::authenticate(const std::string& id, const std::string& pass) const {
    User* u = findUser(id);
    if (u && u->checkPassword(pass)) {
        return u;
    }
    return nullptr;
}

User* BankService::findUser(const std::string& id) const {
    for (User* u : users) {
        if (u->getId() == id) {
            return u;
        }
    }
    return nullptr;
}

bool BankService::createAccount(const std::string& accNum, const std::string& custId,
                                const std::string& type, double initialBal) {
    if (getAccount(accNum) != nullptr) return false;

    User* u = findUser(custId);
    Customer* cust = dynamic_cast<Customer*>(u);
    if (!cust || !cust->isKYC()) return false;

    Account* newAcc = nullptr;
    if (type == "SAVINGS") {
        if (initialBal < 500.0) return false;
        newAcc = new SavingsAccount(accNum, custId, initialBal);
    } else if (type == "CURRENT") {
        if (initialBal < 0.0) return false;
        newAcc = new CurrentAccount(accNum, custId, initialBal);
    } else {
        return false;
    }

    newAcc->recordTransaction(generateTransactionId(), getCurrentTimestamp(), "OPENING_DEPOSIT", initialBal, initialBal);
    accounts.push_back(newAcc);
    return true;
}

Account* BankService::getAccount(const std::string& accNum) const {
    for (Account* acc : accounts) {
        if (acc->getAccountNumber() == accNum) {
            return acc;
        }
    }
    return nullptr;
}

std::vector<Account*> BankService::getCustomerAccounts(const std::string& custId) const {
    std::vector<Account*> result;
    for (Account* acc : accounts) {
        if (acc->getCustomerId() == custId) {
            result.push_back(acc);
        }
    }
    return result;
}

TransactionStatus BankService::deposit(const std::string& accNum, double amount) {
    if (amount <= 0.0) return TransactionStatus::INVALID_AMOUNT;
    Account* acc = getAccount(accNum);
    if (!acc) return TransactionStatus::ACCOUNT_NOT_FOUND;
    if (acc->getBlockedStatus()) return TransactionStatus::ACCOUNT_BLOCKED;

    if (!acc->deposit(amount)) return TransactionStatus::INVALID_AMOUNT;
    acc->recordTransaction(generateTransactionId(), getCurrentTimestamp(), "DEPOSIT", amount, acc->getBalance());
    return TransactionStatus::SUCCESS;
}

TransactionStatus BankService::withdraw(const std::string& accNum, double amount) {
    if (amount <= 0.0) return TransactionStatus::INVALID_AMOUNT;
    Account* acc = getAccount(accNum);
    if (!acc) return TransactionStatus::ACCOUNT_NOT_FOUND;
    if (acc->getBlockedStatus()) return TransactionStatus::ACCOUNT_BLOCKED;

    if (!acc->withdraw(amount)) return TransactionStatus::INSUFFICIENT_FUNDS;
    acc->recordTransaction(generateTransactionId(), getCurrentTimestamp(), "WITHDRAWAL", amount, acc->getBalance());
    return TransactionStatus::SUCCESS;
}

TransactionStatus BankService::transfer(const std::string& fromAcc, const std::string& toAcc, double amount) {
    if (amount <= 0.0 || fromAcc == toAcc) return TransactionStatus::INVALID_AMOUNT;

    Account* src = getAccount(fromAcc);
    Account* dst = getAccount(toAcc);
    if (!src || !dst) return TransactionStatus::ACCOUNT_NOT_FOUND;
    if (src->getBlockedStatus() || dst->getBlockedStatus()) return TransactionStatus::ACCOUNT_BLOCKED;

    if (!src->withdraw(amount)) return TransactionStatus::INSUFFICIENT_FUNDS;

    if (!dst->deposit(amount)) {
        // Rollback atomic failure
        src->deposit(amount);
        return TransactionStatus::INVALID_AMOUNT;
    }

    std::string ts = getCurrentTimestamp();
    src->recordTransaction(generateTransactionId(), ts, "TRANSFER_OUT", amount, src->getBalance());
    dst->recordTransaction(generateTransactionId(), ts, "TRANSFER_IN", amount, dst->getBalance());
    return TransactionStatus::SUCCESS;
}

Loan* BankService::applyForLoan(const std::string& loanId, const std::string& custId,
                                double principal, double rate, int tenure) {
    if (principal <= 0.0 || rate < 0.0 || tenure <= 0) return nullptr;
    for (const Loan* l : loans) {
        if (l->getLoanId() == loanId) return nullptr;
    }

    User* u = findUser(custId);
    Customer* cust = dynamic_cast<Customer*>(u);
    if (!cust || !cust->isKYC()) return nullptr;

    Loan* newLoan = new Loan(loanId, custId, principal, rate, tenure, principal, false);
    loans.push_back(newLoan);
    return newLoan;
}

bool BankService::approveLoan(const std::string& loanId) {
    for (Loan* l : loans) {
        if (l->getLoanId() == loanId && !l->getApprovalStatus()) {
            l->approveLoan();
            // Credit principal to the customer's first active account if available
            std::vector<Account*> custAccs = getCustomerAccounts(l->getCustomerId());
            if (!custAccs.empty()) {
                deposit(custAccs[0]->getAccountNumber(), l->getPrincipal());
            }
            return true;
        }
    }
    return false;
}

bool BankService::repayLoanEMI(const std::string& loanId, const std::string& fromAccNum) {
    Loan* targetLoan = nullptr;
    for (Loan* l : loans) {
        if (l->getLoanId() == loanId) {
            targetLoan = l;
            break;
        }
    }
    if (!targetLoan || !targetLoan->getApprovalStatus() || targetLoan->getOutstandingBalance() <= 0.0) {
        return false;
    }

    double emi = targetLoan->calculateEMI();
    if (emi > targetLoan->getOutstandingBalance()) {
        emi = targetLoan->getOutstandingBalance();
    }

    if (withdraw(fromAccNum, emi) == TransactionStatus::SUCCESS) {
        return targetLoan->applyMonthlyRepayment(emi);
    }
    return false;
}

std::vector<Loan*> BankService::getCustomerLoans(const std::string& custId) const {
    std::vector<Loan*> result;
    for (Loan* l : loans) {
        if (l->getCustomerId() == custId) {
            result.push_back(l);
        }
    }
    return result;
}

const std::vector<Loan*>& BankService::getAllLoans() const { return loans; } //& : ref operator, doesnt creates a copy,returns the original loans vector
const std::vector<Account*>& BankService::getAllAccounts() const { return accounts; }
const std::vector<User*>& BankService::getAllUsers() const { return users; }

bool BankService::verifyCustomerKYC(const std::string& custId) {
    User* u = findUser(custId);
    Customer* cust = dynamic_cast<Customer*>(u);
    if (cust) {
        cust->verifyKYC();
        return true;
    }
    return false;
}

bool BankService::setAccountBlockStatus(const std::string& accNum, bool status) {
    Account* acc = getAccount(accNum);
    if (acc) {
        acc->setBlocked(status);
        return true;
    }
    return false;
}

double BankService::auditSystemBalances() const {
    double totalLiquidity = 0.0;
    for (const Account* acc : accounts) {
        totalLiquidity += acc->getBalance();
    }
    return totalLiquidity;
}

bool BankService::saveState(const FileStorage& storage) const {
    return storage.saveAll(users, accounts, loans);
}

bool BankService::loadState(const FileStorage& storage, std::vector<User*>& externalUserPool) {
    bool ok = storage.loadAll(externalUserPool, users, accounts, loans);
    // Advance nextTxnCounter past any loaded transactions
    for (const Account* acc : accounts) {
        nextTxnCounter += static_cast<int>(acc->getHistory().size());
    }
    return ok;
}