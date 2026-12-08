#include "Bank.h"
#include <algorithm>
#include <cctype>
using namespace std;

// ===================== Private helpers =====================

static long today() {
    return (long)(time(nullptr) / 86400);
}

static void record(Account& acc, TransactionType type, double amount, const string& note) {
    acc.history.push_back({type, amount, acc.balance, note});
}

static Receipt makeReceipt(double amount, double fee, const Account& acc) {
    Receipt r;
    r.amount = amount;
    r.fee = fee;
    r.balanceAfter = acc.balance;
    return r;
}

// Greedy works because 50 | 100 | 200. If the bank adds a new note, revisit this.
static bool planNotes(const vector<NoteSlot>& cash, int amount, vector<NoteSlot>& plan) {
    plan.clear();
    for (const NoteSlot& slot : cash) {
        int use = min(slot.count, amount / slot.value);
        if (use > 0) {
            plan.push_back({slot.value, use});
            amount -= use * slot.value;
        }
    }
    return amount == 0;
}

static void takeNotesFromAtm(Bank& bank, const vector<NoteSlot>& plan) {
    for (const NoteSlot& used : plan)
        for (NoteSlot& slot : bank.atmCash)
            if (slot.value == used.value)
                slot.count -= used.count;
}

// ===================== Public helpers =====================

bool isStrongPin(const string& pin) {
    if (pin.size() != 4) return false;
    for (char c : pin)
        if (!isdigit((unsigned char)c)) return false;

    bool allSame = true, ascending = true, descending = true;
    for (int i = 1; i < 4; i++) {
        if (pin[i] != pin[0])         allSame = false;
        if (pin[i] != pin[i - 1] + 1) ascending = false;
        if (pin[i] != pin[i - 1] - 1) descending = false;
    }
    return !allSame && !ascending && !descending;
}

double minBalance(const Account& acc) {
    return acc.type == AccountType::Savings ? Rules::SAVINGS_MIN_BALANCE
                                            : Rules::CURRENT_MIN_BALANCE;
}

double availableBalance(const Account& acc) {
    return max(0.0, acc.balance - minBalance(acc));
}

double withdrawalFee(const Account& acc) {
    return acc.withdrawalsToday >= Rules::FREE_WITHDRAWALS_PER_DAY
               ? Rules::EXTRA_WITHDRAWAL_FEE : 0.0;
}

double transferFee(int amount) {
    double fee = amount * Rules::TRANSFER_FEE_RATE;
    return min(max(fee, Rules::MIN_TRANSFER_FEE), Rules::MAX_TRANSFER_FEE);
}

int findAccount(const Bank& bank, int number) {
    for (size_t i = 0; i < bank.accounts.size(); i++)
        if (bank.accounts[i].number == number)
            return (int)i;
    return -1;
}

void resetDailyCounters(Account& acc) {
    if (acc.currentDay != today()) {
        acc.currentDay = today();
        acc.withdrawnToday = 0;
        acc.withdrawalsToday = 0;
    }
}

bool isSessionExpired(time_t loginTime) {
    return difftime(time(nullptr), loginTime) > Rules::SESSION_LIMIT_SECONDS;
}

// ===================== Customer operations =====================

Result login(Bank& bank, int number, const string& pin, int& index) {
    index = findAccount(bank, number);
    if (index == -1) return Result::AccountNotFound;

    Account& acc = bank.accounts[index];
    if (acc.status == AccountStatus::Locked) return Result::AccountLocked;

    if (acc.pin != pin) {
        acc.failedPinAttempts++;
        if (acc.failedPinAttempts >= Rules::MAX_PIN_ATTEMPTS) {
            acc.status = AccountStatus::Locked;
            return Result::AccountJustLocked;
        }
        return Result::WrongPin;
    }

    acc.failedPinAttempts = 0;
    return Result::Success;
}

Result deposit(Account& acc, int amount, Receipt& receipt) {
    if (amount < Rules::MIN_DEPOSIT) return Result::InvalidAmount;
    if (amount > Rules::MAX_DEPOSIT) return Result::OverTransactionLimit;

    acc.balance += amount;
    record(acc, TransactionType::Deposit, amount, "Cash deposit");
    receipt = makeReceipt(amount, 0, acc);
    return Result::Success;
}

Result withdraw(Bank& bank, Account& acc, int amount, Receipt& receipt) {
    // ---- 1. Validate ----
    resetDailyCounters(acc);
    if (amount < Rules::MIN_WITHDRAW) return Result::InvalidAmount;
    if (amount > Rules::MAX_WITHDRAW) return Result::OverTransactionLimit;
    if (amount % Rules::WITHDRAW_MULTIPLE != 0) return Result::NotMultipleOf50;
    if (acc.withdrawnToday + amount > Rules::DAILY_WITHDRAW_LIMIT) return Result::OverDailyLimit;

    double fee = withdrawalFee(acc);
    if (acc.balance - amount - fee < minBalance(acc)) return Result::InsufficientBalance;

    vector<NoteSlot> notes;
    if (!planNotes(bank.atmCash, amount, notes)) return Result::AtmOutOfCash;

    // ---- 2. Execute ----
    takeNotesFromAtm(bank, notes);
    acc.balance -= amount;
    record(acc, TransactionType::Withdraw, amount, "Cash withdrawal");

    if (fee > 0) {
        acc.balance -= fee;
        bank.feeRevenue += fee;
        record(acc, TransactionType::Fee, fee, "Extra withdrawal fee");
    }

    acc.withdrawnToday += amount;
    acc.withdrawalsToday++;

    receipt = makeReceipt(amount, fee, acc);
    receipt.notes = notes;
    return Result::Success;
}

Result transfer(Bank& bank, Account& from, int toNumber, int amount, Receipt& receipt) {
    // ---- 1. Validate ----
    if (toNumber == from.number) return Result::SameAccount;

    int toIndex = findAccount(bank, toNumber);
    if (toIndex == -1) return Result::AccountNotFound;

    Account& to = bank.accounts[toIndex];
    if (to.status != AccountStatus::Active) return Result::TargetNotActive;
    if (amount < Rules::MIN_TRANSFER) return Result::InvalidAmount;
    if (amount > Rules::MAX_TRANSFER) return Result::OverTransactionLimit;

    double fee = transferFee(amount);
    if (from.balance - amount - fee < minBalance(from)) return Result::InsufficientBalance;

    // ---- 2. Execute ----
    from.balance -= amount;
    record(from, TransactionType::TransferOut, amount, "To #" + to_string(to.number));

    from.balance -= fee;
    bank.feeRevenue += fee;
    record(from, TransactionType::Fee, fee, "Transfer fee");

    to.balance += amount;
    record(to, TransactionType::TransferIn, amount, "From #" + to_string(from.number));

    receipt = makeReceipt(amount, fee, from);
    return Result::Success;
}

Result changePin(Account& acc, const string& oldPin, const string& newPin) {
    if (acc.pin != oldPin) return Result::WrongPin;
    if (newPin == oldPin) return Result::SamePin;
    if (!isStrongPin(newPin)) return Result::WeakPin;

    acc.pin = newPin;
    return Result::Success;
}

// ===================== Admin operations =====================

Result openAccount(Bank& bank, const string& name, AccountType type,
                   int initialDeposit, const string& pin, int& newNumber) {
    Account acc;
    acc.type = type;   // must be set before minBalance(acc) is checked

    if (!isStrongPin(pin)) return Result::WeakPin;
    if (initialDeposit < minBalance(acc)) return Result::InvalidAmount;
    if (initialDeposit > Rules::MAX_DEPOSIT) return Result::OverTransactionLimit;

    acc.number = bank.nextAccountNumber++;
    acc.name = name;
    acc.pin = pin;
    acc.balance = initialDeposit;
    acc.currentDay = today();
    record(acc, TransactionType::Deposit, initialDeposit, "Opening deposit");

    bank.accounts.push_back(acc);
    newNumber = acc.number;
    return Result::Success;
}

Result unlockAccount(Bank& bank, int number) {
    int index = findAccount(bank, number);
    if (index == -1) return Result::AccountNotFound;

    Account& acc = bank.accounts[index];
    if (acc.status != AccountStatus::Locked) return Result::NotLocked;

    acc.status = AccountStatus::Active;
    acc.failedPinAttempts = 0;
    return Result::Success;
}

void refillAtm(Bank& bank) {
    bank.atmCash = { {200, Rules::ATM_FULL_200},
                     {100, Rules::ATM_FULL_100},
                     {50,  Rules::ATM_FULL_50 } };
}

Result applyMonthlyInterest(Bank& bank, double& totalPaid) {
    totalPaid = 0;
    if (today() - bank.lastInterestDay < Rules::INTEREST_PERIOD_DAYS)
        return Result::InterestTooSoon;

    for (Account& acc : bank.accounts) {
        if (acc.type != AccountType::Savings || acc.status != AccountStatus::Active) continue;

        double interest = acc.balance * Rules::SAVINGS_MONTHLY_INTEREST;
        acc.balance += interest;
        record(acc, TransactionType::Interest, interest, "Monthly interest");
        totalPaid += interest;
    }

    bank.interestPaid += totalPaid;
    bank.lastInterestDay = today();
    return Result::Success;
}

// ===================== Reports =====================

int atmCashTotal(const Bank& bank) {
    int total = 0;
    for (const NoteSlot& slot : bank.atmCash)
        total += slot.value * slot.count;
    return total;
}

double totalCustomerMoney(const Bank& bank) {
    double total = 0;
    for (const Account& acc : bank.accounts)
        total += acc.balance;
    return total;
}
