#include "Transaction.h"
#include <sstream>
#include <iomanip>

Transaction::Transaction(const std::string& id, const std::string& time, const std::string& t,
                         double amt, double postBal)
    : transactionId(id), timestamp(time), type(t), amount(amt), postBalance(postBal) {}

Transaction::~Transaction() {}

std::string Transaction::getTransactionId() const { return transactionId; }
std::string Transaction::getTimestamp() const { return timestamp; }
std::string Transaction::getType() const { return type; }
double Transaction::getAmount() const { return amount; }
double Transaction::getPostBalance() const { return postBalance; }

std::string Transaction::toCSV(const std::string& accountNumber) const {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2);
    oss << accountNumber << "," << transactionId << "," << timestamp << ","
        << type << "," << amount << "," << postBalance;
    return oss.str();
}