#pragma once
#include <string>
#include <vector>
#include "Transaction.h"

class Account {
protected:
    const std::string accountNumber;
    const std::string customerId;
    double balance;
    bool isBlocked;
    std::vector<Transaction*> transactions; // Composition: Account strictly owns Transaction* lifecycles
    // new Transaction(...) se heap memory mein ek naya transaction record banta hai aur uska memory address (Transaction*) is transactions vector mein push_back ho jaata hai.

private:
    static int totalAccounts;

public:
    Account(const std::string& accNum, const std::string& custId, double initialBal, bool blocked = false);
    virtual ~Account(); // MUST loop and delete all Transaction* in transactions; decrements totalAccounts

    virtual bool deposit(double amount);
    virtual bool withdraw(double amount) = 0;
    virtual std::string getAccountType() const = 0;
    virtual std::string toCSV() const = 0;
    //these enable runtime polymor , so decides during runtime for savings/current

    void recordTransaction(const std::string& id, const std::string& time, const std::string& type,
                           double amount, double postBal);
    std::string getAccountNumber() const;
    std::string getCustomerId() const;
    double getBalance() const;
    const std::vector<Transaction*>& getHistory() const;
    void setBlocked(bool status);
    bool getBlockedStatus() const;
    static int getAccountCount();
    // static ka matlab hai ki yeh function kisi ek individual Account object ka nahi, balki poori Account class ka hissa hai.
};

class SavingsAccount : public Account {
private:
    double interestRate;
    double minBalance;

public:
    SavingsAccount(const std::string& accNum, const std::string& custId, double initialBal,
                   double rate = 4.0, double minBal = 500.0, bool blocked = false);
    ~SavingsAccount() override; // kyunki base class account ka destructor virtual hai, so to ensure safe polymorphic deletion

    bool withdraw(double amount) override; //for OD fun in currAcc
    void applyInterest();
    double getInterestRate() const;
    double getMinBalance() const;
    std::string getAccountType() const override;
    std::string toCSV() const override;
};

class CurrentAccount : public Account {
private:
    double overdraftLimit;

public:
    CurrentAccount(const std::string& accNum, const std::string& custId, double initialBal,
                   double odLimit = 2000.0, bool blocked = false);
    ~CurrentAccount() override; //to match the sign

    bool withdraw(double amount) override;
    double getOverdraftLimit() const;
    std::string getAccountType() const override;
    std::string toCSV() const override;
};