#include "User.h"
#include <sstream> //string stream lib
#include <iomanip>
#include <cstdint> // used for password/ pin hashing for consistent output

namespace {// it ensures this fn is only accessible to this cpp file
    std::string hashPasswordFNV(const std::string& input) {
        uint64_t hash = 14695981039346656037ULL;
        for (unsigned char c : input) {
            hash ^= c;
            hash *= 1099511628211ULL;
        }
        std::ostringstream oss;
        // Zero-pad to 16 hex chars so a stored hash is always recognised
        // as a hash (not re-hashed as plaintext) when loaded back
        oss << std::hex << std::setw(16) << std::setfill('0') << hash;
        return oss.str();
    }
}

// --- User Base Class ---
User::User(const std::string& id, const std::string& n, const std::string& passHash, const std::string& r)
    : userId(id), name(n), role(r) {
    if (passHash.length() == 16 && passHash.find_first_not_of("0123456789abcdef") == std::string::npos) {
        passwordHash = passHash;
    } else {
        passwordHash = hashPasswordFNV(passHash);
    }
}

User::~User() {}

std::string User::getId() const { return userId; }
std::string User::getName() const { return name; }
std::string User::getPasswordHash() const { return passwordHash; }
std::string User::getRole() const { return role; }

bool User::checkPassword(const std::string& pass) const {
    return passwordHash == hashPasswordFNV(pass);
}

// --- Customer Derived Class ---
Customer::Customer(const std::string& id, const std::string& n, const std::string& passHash,
                   const std::string& ph, bool kyc)
    : User(id, n, passHash, "CUSTOMER"), kycVerified(kyc), phone(ph) {} //kyc and ph are private attr and diff for every cust

Customer::~Customer() {
    // Composition: Customer strictly owns Card* lifecycles and MUST free them
    for (Card* c : cards) {
        delete c; //deletes obj, loop isliye use kiya kynki cpp me garbage auto collection nhi hota
    }
    cards.clear(); //inbuilt fn to remove cards ptr
}

void Customer::verifyKYC() { kycVerified = true; }
bool Customer::isKYC() const { return kycVerified; }
std::string Customer::getPhone() const { return phone; }

Card* Customer::issueNewCard(const std::string& num, const std::string& pin, const std::string& type,
                             double limit, double debt, bool blocked) {
    Card* newCard = new Card(num, pin, type, limit, debt, blocked);
    cards.push_back(newCard); //pushes card to the end of card list
    return newCard;
}

const std::vector<Card*>& Customer::getCards() const { return cards; }

std::string Customer::getRoleDetails() const {
    return "Customer | Phone: " + phone + " | KYC: " + (kycVerified ? "Verified" : "Pending");
}

std::string Customer::toCSV() const {
    return userId + "," + role + "," + name + "," + passwordHash + "," + phone + "," + (kycVerified ? "1" : "0");
}

// --- BankEmployee Derived Class ---
BankEmployee::BankEmployee(const std::string& id, const std::string& n, const std::string& passHash,
                           const std::string& empId, const std::string& dept)
    : User(id, n, passHash, "EMPLOYEE"), employeeId(empId), department(dept) {}

BankEmployee::~BankEmployee() {}

std::string BankEmployee::getEmployeeId() const { return employeeId; }
std::string BankEmployee::getDepartment() const { return department; }

std::string BankEmployee::getRoleDetails() const {
    return "Employee ID: " + employeeId + " | Dept: " + department;
}

std::string BankEmployee::toCSV() const {
    return userId + "," + role + "," + name + "," + passwordHash + "," + employeeId + "," + department;
}