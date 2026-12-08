#pragma once
#include <string>
#include <vector>

// ===== Business vocabulary =====
enum class AccountType { Savings, Current };
enum class AccountStatus { Active, Locked };
enum class TransactionType { Deposit, Withdraw, TransferIn, TransferOut, Fee, Interest };

// ===== Data model =====
struct Transaction {
    TransactionType type;
    double amount;
    double balanceAfter;
    std::string note;
};

struct NoteSlot {          // one ATM cassette
    int value;             // 200, 100, 50
    int count;             // how many notes left
};

struct Receipt {
    double amount = 0;
    double fee = 0;
    double balanceAfter = 0;
    std::vector<NoteSlot> notes;   // notes given (withdraw only)
};

struct Account {
    int number = 0;
    std::string name;
    std::string pin;
    AccountType type = AccountType::Current;
    AccountStatus status = AccountStatus::Active;
    int failedPinAttempts = 0;
    double balance = 0;

    // Daily counters (reset automatically every new day)
    long currentDay = 0;
    int withdrawnToday = 0;
    int withdrawalsToday = 0;

    std::vector<Transaction> history;
};

struct Bank {
    std::vector<Account> accounts;
    std::vector<NoteSlot> atmCash;   // biggest note first
    double feeRevenue = 0;           // bank profit from fees
    double interestPaid = 0;         // bank cost of interest
    long lastInterestDay = 0;
    int nextAccountNumber = 1001;
};

// ===== Business rules: every number the manager decides =====
namespace Rules {
    // Security
    const int         MAX_PIN_ATTEMPTS      = 3;
    const long        SESSION_LIMIT_SECONDS = 2 * 60 * 60;   // 2 hours
    const std::string ADMIN_PIN             = "2580";

    // Withdrawal
    const int    MIN_WITHDRAW             = 50;
    const int    MAX_WITHDRAW             = 5000;
    const int    WITHDRAW_MULTIPLE        = 50;
    const int    DAILY_WITHDRAW_LIMIT     = 100000;
    const int    FREE_WITHDRAWALS_PER_DAY = 3;
    const double EXTRA_WITHDRAWAL_FEE     = 5.0;

    // Deposit
    const int MIN_DEPOSIT = 10;
    const int MAX_DEPOSIT = 50000;

    // Transfer
    const int    MIN_TRANSFER      = 10;
    const int    MAX_TRANSFER      = 50000;
    const double TRANSFER_FEE_RATE = 0.01;   // 1%
    const double MIN_TRANSFER_FEE  = 2.0;
    const double MAX_TRANSFER_FEE  = 20.0;

    // Balance & interest
    const double SAVINGS_MIN_BALANCE      = 500.0;
    const double CURRENT_MIN_BALANCE      = 0.0;
    const double SAVINGS_MONTHLY_INTEREST = 0.01;   // 1%
    const int    INTEREST_PERIOD_DAYS     = 30;

    // ATM capacity (when full)
    const int ATM_FULL_200 = 50;
    const int ATM_FULL_100 = 50;
    const int ATM_FULL_50  = 100;

    const int MINI_STATEMENT_COUNT = 5;
}

// ===== Every possible business answer =====
enum class Result {
    Success,
    AccountNotFound, AccountLocked, WrongPin, AccountJustLocked,
    WeakPin, SamePin,
    InvalidAmount, NotMultipleOf50, OverTransactionLimit, OverDailyLimit,
    InsufficientBalance, AtmOutOfCash,
    SameAccount, TargetNotActive, NotLocked, InterestTooSoon
};
