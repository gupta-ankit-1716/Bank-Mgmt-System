#pragma once
#include <string>
#include <vector>
#include "User.h"
#include "Account.h"
#include "Loan.h"
#include "FileStorage.h"

enum class TransactionStatus {
    SUCCESS,
    ACCOUNT_NOT_FOUND,
    INSUFFICIENT_FUNDS,
    ACCOUNT_BLOCKED,
    INVALID_AMOUNT
};

class BankService {
private:
    std::vector<User*> users;       // Aggregation: Does NOT delete in ~BankService()
    std::vector<Account*> accounts; // Composition: MUST delete in ~BankService()
    std::vector<Loan*> loans;       // Composition: MUST delete in ~BankService()
    int nextTxnCounter;

    std::string generateTransactionId();
    std::string getCurrentTimestamp() const;

public:
    BankService();
    ~BankService();

    void addUser(User* user); //pass user ptr 
    User* authenticate(const std::string& id, const std::string& pass) const;
    User* findUser(const std::string& id) const;
    //to handle not found(nullptr)/failed case

    bool createAccount(const std::string& accNum, const std::string& custId, const std::string& type, double initialBal);
    Account* getAccount(const std::string& accNum) const;//same exp for account also
    std::vector<Account*> getCustomerAccounts(const std::string& custId) const;

    TransactionStatus deposit(const std::string& accNum, double amount);
    TransactionStatus withdraw(const std::string& accNum, double amount);
    TransactionStatus transfer(const std::string& fromAcc, const std::string& toAcc, double amount);

    Loan* applyForLoan(const std::string& loanId, const std::string& custId, double principal, double rate, int tenure);
    bool approveLoan(const std::string& loanId);
    bool repayLoanEMI(const std::string& loanId, const std::string& fromAccNum);
    std::vector<Loan*> getCustomerLoans(const std::string& custId) const;
    const std::vector<Loan*>& getAllLoans() const;
    const std::vector<Account*>& getAllAccounts() const;
    const std::vector<User*>& getAllUsers() const;

    bool verifyCustomerKYC(const std::string& custId);
    bool setAccountBlockStatus(const std::string& accNum, bool status);
    double auditSystemBalances() const;

    bool saveState(const FileStorage& storage) const;
    bool loadState(const FileStorage& storage, std::vector<User*>& externalUserPool);
};