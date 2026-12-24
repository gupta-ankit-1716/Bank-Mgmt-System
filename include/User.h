#pragma once //tells cpp compiler to include just once and never delte it
#include <string>
#include <vector>
#include "Card.h"

class User {
protected:
    const std::string userId;
    std::string name;
    std::string passwordHash;
    std::string role;

public:
    User(const std::string& id, const std::string& n, const std::string& passHash, const std::string& r);
    virtual ~User(); // jab bhi polymorphism ke liye base class pointer (User* ya Account*) use hota hai, base destructor ko virtual banana zaroori hota hai taaki derived class ki memory properly clean ho sake

    std::string getId() const; //const : only read and return the value, doesnt modifies
    std::string getName() const;
    std::string getPasswordHash() const;
    std::string getRole() const;
    bool checkPassword(const std::string& pass) const;
    virtual std::string getRoleDetails() const = 0;
    virtual std::string toCSV() const = 0;
};

class Customer : public User {
private:
    bool kycVerified;
    std::string phone;
    std::vector<Card*> cards; // Composition: Customer strictly owns Card* lifecycles, dynamic list to store memory address of all cards

public:
    Customer(const std::string& id, const std::string& n, const std::string& passHash,
             const std::string& ph, bool kyc = false);
    ~Customer() override; // MUST loop and delete all Card* in cards, har card ke pointer ko loop chala kar delete krta hai taaki memory leak na h

    void verifyKYC();
    bool isKYC() const;
    std::string getPhone() const;
    Card* issueNewCard(const std::string& num, const std::string& pin, const std::string& type,
                       double limit, double debt = 0.0, bool blocked = false); //creates a new card obj and return its pointer
    const std::vector<Card*>& getCards() const;
    std::string getRoleDetails() const override; //override : enusre krta hai ki customer ne user ko same exact signature ke saath inherit kiya hai
    std::string toCSV() const override; 
};

class BankEmployee : public User {
private:
    const std::string employeeId;
    std::string department;

public:
    BankEmployee(const std::string& id, const std::string& n, const std::string& passHash,
                 const std::string& empId, const std::string& dept);
    ~BankEmployee() override; //to match sign of user virtual dest

    std::string getEmployeeId() const;
    std::string getDepartment() const;
    std::string getRoleDetails() const override;
    std::string toCSV() const override;
};