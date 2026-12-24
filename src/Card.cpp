#include "Card.h"
#include <sstream>
#include <iomanip>
#include <cstdint> //used for pass/pin hashing for consistent output

namespace { //ensures this fn is privately accessible to only this file
    // Deterministic FNV-1a string hash for PIN security
    std::string hashStringFNV(const std::string& input) {
        uint64_t hash = 14695981039346656037ULL;
        for (unsigned char c : input) {
            hash ^= c;
            hash *= 1099511628211ULL;
        }
        std::ostringstream oss;
        // Zero-pad to 16 hex chars so a stored PIN hash is always
        // recognised as a hash when loaded back
        oss << std::hex << std::setw(16) << std::setfill('0') << hash;
        return oss.str();
    }
}

Card::Card(const std::string& num, const std::string& pin, const std::string& type,
           double limit, double debt, bool blocked)
    : cardNumber(num), cardType(type), creditLimit(limit), currentDebt(debt), blockStatus(blocked) {
    // If pin looks like a 16-char hex hash already (loaded from CSV), keep it; otherwise hash it
    if (pin.length() == 16 && pin.find_first_not_of("0123456789abcdef") == std::string::npos) {
        pinHash = pin;
    } else {
        pinHash = hashStringFNV(pin);
    }
}

Card::~Card() {} // kyunki card ek final clas hai, use koi class inherit nhi krti, so no virtual dest

bool Card::validatePIN(const std::string& pin) const {
    return pinHash == hashStringFNV(pin);
}

void Card::blockCard() { blockStatus = true; }
void Card::unblockCard() { blockStatus = false; }
bool Card::isBlocked() const { return blockStatus; }

bool Card::processCharge(double amount) {
    if (blockStatus || amount <= 0.0) return false;
    if (cardType == "CREDIT") {
        if ((currentDebt + amount) > creditLimit) return false;
        currentDebt += amount;
        return true;
    }
    return true;
}

bool Card::repayCardDebt(double amount) {
    if (amount <= 0.0 || currentDebt <= 0.0) return false;
    if (amount > currentDebt) {
        currentDebt = 0.0;
    } else {
        currentDebt -= amount;
    }
    return true;
}

std::string Card::getCardNumber() const { return cardNumber; }
std::string Card::getPinHash() const { return pinHash; }
std::string Card::getCardType() const { return cardType; }
double Card::getCreditLimit() const { return creditLimit; }
double Card::getCurrentDebt() const { return currentDebt; }

std::string Card::toCSV(const std::string& customerId) const {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2);
    oss << customerId << "," << cardNumber << "," << pinHash << "," << cardType << ","
        << creditLimit << "," << currentDebt << "," << (blockStatus ? "1" : "0");
    return oss.str();
}