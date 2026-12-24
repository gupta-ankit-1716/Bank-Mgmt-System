#pragma once
#include <string>

class Loan {
private:
    const std::string loanId;
    const std::string customerId;
    const double principal;
    double interestRate;
    int tenureMonths;
    double outstandingBalance;
    bool isApproved;

public:
    Loan(const std::string& id, const std::string& custId, double prin, double rate,
         int tenure, double outBal, bool approved = false);
    ~Loan();

    double calculateEMI() const;
    bool applyMonthlyRepayment(double amount);
    void approveLoan();
    std::string getLoanId() const;
    std::string getCustomerId() const;
    double getPrincipal() const;
    double getInterestRate() const;
    int getTenureMonths() const;
    double getOutstandingBalance() const;
    bool getApprovalStatus() const;
    std::string toCSV() const;
};