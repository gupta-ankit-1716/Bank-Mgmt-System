#pragma once
#include <string>

class Transaction {
private:
    const std::string transactionId;
    const std::string timestamp;
    const std::string type;
    const double amount;
    const double postBalance;

public:
    Transaction(const std::string& id, const std::string& time, const std::string& t, double amt, double postBal);
    ~Transaction();

    std::string getTransactionId() const;
    std::string getTimestamp() const;
    std::string getType() const;
    double getAmount() const;
    double getPostBalance() const;
    std::string toCSV(const std::string& accountNumber) const;
};