#pragma once
#include <string>
#include <vector>
#include "User.h"
#include "Account.h"
#include "Loan.h"

class FileStorage {
private:
    std::string dbHost;
    std::string dbUser;
    std::string dbPass;
    std::string dbName;
    unsigned int dbPort;

public:
    explicit FileStorage(const std::string& dir = "data/");
    ~FileStorage();

    bool saveAll(const std::vector<User*>& users, const std::vector<Account*>& accounts,
                 const std::vector<Loan*>& loans) const;
    bool loadAll(std::vector<User*>& externalUserPool, std::vector<User*>& serviceUsers,
                 std::vector<Account*>& accounts, std::vector<Loan*>& loans) const;
};