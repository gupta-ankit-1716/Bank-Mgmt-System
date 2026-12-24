#include "Loan.h"
#include <cmath>
#include <sstream>
#include <iomanip>

Loan::Loan(const std::string& id, const std::string& custId, double prin, double rate,
           int tenure, double outBal, bool approved)
    : loanId(id), customerId(custId), principal(prin), interestRate(rate),
      tenureMonths(tenure), outstandingBalance(outBal), isApproved(approved) {}

Loan::~Loan() {}

double Loan::calculateEMI() const { //read and return, doenst modifies
    if (tenureMonths <= 0) return 0.0;
    if (interestRate == 0.0) return principal / static_cast<double>(tenureMonths); //safeguard div by zero and also sets double precision

    double r = interestRate / (12.0 * 100.0);
    double factor = std::pow(1.0 + r, tenureMonths);
    return (principal * r * factor) / (factor - 1.0);
}

bool Loan::applyMonthlyRepayment(double amount) {
    if (!isApproved || amount <= 0.0 || outstandingBalance <= 0.0) return false;
    if (amount >= outstandingBalance) {
        outstandingBalance = 0.0;
    } else {
        outstandingBalance -= amount;
    }
    return true;
}

void Loan::approveLoan() { isApproved = true; }

std::string Loan::getLoanId() const { return loanId; }
std::string Loan::getCustomerId() const { return customerId; }
double Loan::getPrincipal() const { return principal; }
double Loan::getInterestRate() const { return interestRate; }
int Loan::getTenureMonths() const { return tenureMonths; }
double Loan::getOutstandingBalance() const { return outstandingBalance; }
bool Loan::getApprovalStatus() const { return isApproved; }

std::string Loan::toCSV() const {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2);
    oss << loanId << "," << customerId << "," << principal << "," << interestRate << ","
        << tenureMonths << "," << outstandingBalance << "," << (isApproved ? "1" : "0");
    return oss.str();
}