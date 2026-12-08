#pragma once
#include "Types.h"
#include <ctime>

// ===== Helpers =====
bool   isStrongPin(const std::string& pin);
double minBalance(const Account& acc);
double availableBalance(const Account& acc);
double withdrawalFee(const Account& acc);
double transferFee(int amount);
int    findAccount(const Bank& bank, int number);
void   resetDailyCounters(Account& acc);
bool   isSessionExpired(time_t loginTime);

// ===== Customer operations =====
Result login(Bank& bank, int number, const std::string& pin, int& index);
Result deposit(Account& acc, int amount, Receipt& receipt);
Result withdraw(Bank& bank, Account& acc, int amount, Receipt& receipt);
Result transfer(Bank& bank, Account& from, int toNumber, int amount, Receipt& receipt);
Result changePin(Account& acc, const std::string& oldPin, const std::string& newPin);

// ===== Admin operations =====
Result openAccount(Bank& bank, const std::string& name, AccountType type,
                   int initialDeposit, const std::string& pin, int& newNumber);
Result unlockAccount(Bank& bank, int number);
void   refillAtm(Bank& bank);
Result applyMonthlyInterest(Bank& bank, double& totalPaid);

// ===== Reports =====
int    atmCashTotal(const Bank& bank);
double totalCustomerMoney(const Bank& bank);
