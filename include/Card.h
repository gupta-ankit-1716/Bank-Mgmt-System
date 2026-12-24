#pragma once
#include <string>

class Card {
private:
    const std::string cardNumber;
    std::string pinHash;
    const std::string cardType;
    double creditLimit;
    double currentDebt;
    bool blockStatus;

public:
    Card(const std::string& num, const std::string& pin, const std::string& type,
         double limit, double debt = 0.0, bool blocked = false);
    ~Card();

    bool validatePIN(const std::string& pin) const;
    void blockCard();
    void unblockCard();
    bool isBlocked() const;
    bool processCharge(double amount);
    bool repayCardDebt(double amount);
    std::string getCardNumber() const;
    std::string getPinHash() const;
    std::string getCardType() const;
    double getCreditLimit() const;
    double getCurrentDebt() const;
    std::string toCSV(const std::string& customerId) const;
};