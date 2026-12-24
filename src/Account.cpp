#include "Account.h"
#include <sstream>
#include <iomanip>

int Account::totalAccounts = 0;

// --- Account Base Class ---
Account::Account(const std::string& accNum, const std::string& custId, double initialBal, bool blocked)
    : accountNumber(accNum), customerId(custId), balance(initialBal), isBlocked(blocked) {
    ++totalAccounts;
}

Account::~Account() {
    // Composition: Account strictly owns Transaction* lifecycles and MUST free them
    for (Transaction* t : transactions) {
        delete t; //removes ob
    }
    transactions.clear(); //inbuilt fn to remove ptr
    --totalAccounts;
}

bool Account::deposit(double amount) {
    if (isBlocked || amount <= 0.0) return false;
    balance += amount;
    return true;
}

void Account::recordTransaction(const std::string& id, const std::string& time, const std::string& type,
                                double amount, double postBal) {
    transactions.push_back(new Transaction(id, time, type, amount, postBal));
}

std::string Account::getAccountNumber() const { return accountNumber; }
std::string Account::getCustomerId() const { return customerId; }
double Account::getBalance() const { return balance; }
const std::vector<Transaction*>& Account::getHistory() const { return transactions; }
void Account::setBlocked(bool status) { isBlocked = status; } //setter fn to assign bool value to status
bool Account::getBlockedStatus() const { return isBlocked; }
int Account::getAccountCount() { return totalAccounts; }

// --- SavingsAccount Derived Class ---
SavingsAccount::SavingsAccount(const std::string& accNum, const std::string& custId, double initialBal,
                               double rate, double minBal, bool blocked)
    : Account(accNum, custId, initialBal, blocked), interestRate(rate), minBalance(minBal) {}

SavingsAccount::~SavingsAccount() {}

bool SavingsAccount::withdraw(double amount) {
    if (isBlocked || amount <= 0.0 || (balance - amount) < minBalance) {
        return false;
    }
    balance -= amount;
    return true;
}

void SavingsAccount::applyInterest() {
    if (isBlocked || balance <= 0.0) return;
    double interest = balance * (interestRate / 100.0);
    balance += interest;
    recordTransaction("INT-" + accountNumber, "SYSTEM_ACCRUAL", "INTEREST", interest, balance);
}

double SavingsAccount::getInterestRate() const { return interestRate; }
double SavingsAccount::getMinBalance() const { return minBalance; }
std::string SavingsAccount::getAccountType() const { return "SAVINGS"; }

std::string SavingsAccount::toCSV() const {
    std::ostringstream oss; //standrd string lib se
    oss << std::fixed << std::setprecision(2);
    oss << accountNumber << "," << customerId << ",SAVINGS," << balance << ","
        << (isBlocked ? "1" : "0") << "," << interestRate << "," << minBalance;
    return oss.str();
}

// --- CurrentAccount Derived Class ---
CurrentAccount::CurrentAccount(const std::string& accNum, const std::string& custId, double initialBal,
                               double odLimit, bool blocked)
    : Account(accNum, custId, initialBal, blocked), overdraftLimit(odLimit) {}

CurrentAccount::~CurrentAccount() {}

bool CurrentAccount::withdraw(double amount) {
    if (isBlocked || amount <= 0.0 || (balance - amount) < -overdraftLimit) { // 0 bal hone ke baad v ek limit 
        return false;
    }
    balance -= amount;
    return true;
}

double CurrentAccount::getOverdraftLimit() const { return overdraftLimit; }
std::string CurrentAccount::getAccountType() const { return "CURRENT"; }

std::string CurrentAccount::toCSV() const {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2);
    oss << accountNumber << "," << customerId << ",CURRENT," << balance << ","
        << (isBlocked ? "1" : "0") << "," << overdraftLimit << ",0.00";
    return oss.str();
}