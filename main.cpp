#include "Bank.h"
#include <iostream>
#include <iomanip>
#include <cstdlib>
#include <algorithm>
using namespace std;

enum class MainOption
{
    Customer = 1,
    Admin,
    Exit
};
enum class CustomerOption
{
    Balance = 1,
    Deposit,
    Withdraw,
    Transfer,
    Statement,
    ChangePin,
    Logout
};
enum class AdminOption
{
    OpenAccount = 1,
    UnlockAccount,
    RefillAtm,
    ApplyInterest,
    BankReport,
    Back
};

// ===================== Safe input =====================

int readInt(const string& prompt)
{
    int value;
    cout << prompt;
    while (!(cin >> value))
    {
        if (cin.eof())
            exit(0);
        cin.clear();
        cin.ignore(1000, '\n');
        cout << "Numbers only: ";
    }
    return value;
}

string readText(const string& prompt)
{
    string text;
    cout << prompt;
    if (!(cin >> text))
        exit(0);
    return text;
}

// ===================== Result -> words =====================

string describe(Result result)
{
    switch (result)
    {
    case Result::Success:
        return "Operation completed successfully.";
    case Result::AccountNotFound:
        return "Account not found.";
    case Result::AccountLocked:
        return "Account is locked. Please contact the bank.";
    case Result::WrongPin:
        return "Wrong PIN.";
    case Result::AccountJustLocked:
        return "Too many wrong PINs. Your account is now locked.";
    case Result::WeakPin:
        return "Weak PIN: use 4 digits, not repeated or sequential (e.g. 1111, 1234, 4321).";
    case Result::SamePin:
        return "The new PIN must be different from the old one.";
    case Result::InvalidAmount:
        return "Amount is below the allowed minimum.";
    case Result::NotMultipleOf50:
        return "Amount must be a multiple of 50.";
    case Result::OverTransactionLimit:
        return "Amount is above the limit for one operation.";
    case Result::OverDailyLimit:
        return "This exceeds your daily withdrawal limit.";
    case Result::InsufficientBalance:
        return "Insufficient balance (minimum balance and fees included).";
    case Result::AtmOutOfCash:
        return "The ATM cannot pay this amount with the notes it has.";
    case Result::SameAccount:
        return "You cannot transfer to the same account.";
    case Result::TargetNotActive:
        return "The target account is not active.";
    case Result::NotLocked:
        return "This account is not locked.";
    case Result::InterestTooSoon:
        return "Interest can only be applied once every 30 days.";
    }
    return "Unknown result.";
}

void showResult(Result result)
{
    cout << (result == Result::Success ? "[OK] " : "[X] ") << describe(result) << '\n';
}

void showReceipt(Result result, const Receipt& r)
{
    showResult(result);
    if (result != Result::Success)
        return;

    cout << "------ RECEIPT ------\n";
    cout << "Amount : " << r.amount << " EGP\n";
    if (r.fee > 0)
        cout << "Fee    : " << r.fee << " EGP\n";
    for (const NoteSlot& n : r.notes)
        cout << "Notes  : " << n.count << " x " << n.value << " EGP\n";
    cout << "Balance: " << r.balanceAfter << " EGP\n";
    cout << "---------------------\n";
}

string typeName(TransactionType type)
{
    switch (type)
    {
    case TransactionType::Deposit:
        return "Deposit    ";
    case TransactionType::Withdraw:
        return "Withdraw   ";
    case TransactionType::TransferIn:
        return "TransferIn ";
    case TransactionType::TransferOut:
        return "TransferOut";
    case TransactionType::Fee:
        return "Fee        ";
    case TransactionType::Interest:
        return "Interest   ";
    }
    return "Unknown    ";
}

// ===================== Account services =====================

void showBalance(Account& acc)
{
    resetDailyCounters(acc);
    cout << "Balance          : " << acc.balance << " EGP\n";
    cout << "Available        : " << availableBalance(acc) << " EGP\n";
    cout << "Daily limit left : " << Rules::DAILY_WITHDRAW_LIMIT - acc.withdrawnToday << " EGP\n";
    cout << "Free withdrawals : "
         << max(0, Rules::FREE_WITHDRAWALS_PER_DAY - acc.withdrawalsToday) << " left today\n";
}

void showStatement(const Account& acc)
{
    int start = max(0, (int)acc.history.size() - Rules::MINI_STATEMENT_COUNT);
    cout << "--- Last " << Rules::MINI_STATEMENT_COUNT << " transactions ---\n";
    for (int i = (int)acc.history.size() - 1; i >= start; i--)
    {
        const Transaction& t = acc.history[i];
        cout << typeName(t.type) << " | " << setw(10) << t.amount << " | "
             << setw(10) << t.balanceAfter << " | " << t.note << '\n';
    }
}

// ===================== Customer =====================

void customerSession(Bank& bank, int index)
{
    time_t loginTime = time(nullptr);

    while (true)
    {
        // Re-read the account every loop: the vector may grow and move it.
        Account& acc = bank.accounts[index];
        cout << "\n--- Welcome, " << acc.name << " (#" << acc.number << ") ---\n"
             << "1.Balance 2.Deposit 3.Withdraw 4.Transfer 5.Statement 6.Change PIN 7.Logout\n";

        CustomerOption option = static_cast<CustomerOption>(readInt("Choice: "));
        if (isSessionExpired(loginTime))
        {
            cout << "[X] Session expired (max 2 hours). Please login again.\n";
            return;
        }

        Receipt r;
        switch (option)
        {
        case CustomerOption::Balance:
            showBalance(acc);
            break;
        case CustomerOption::Deposit:
            showReceipt(deposit(acc, readInt("Amount: "), r), r);
            break;
        case CustomerOption::Withdraw:
            showReceipt(withdraw(bank, acc, readInt("Amount: "), r), r);
            break;
        case CustomerOption::Transfer:
        {
            int to = readInt("To account: ");
            int amount = readInt("Amount: ");
            cout << "Fee will be: " << transferFee(amount) << " EGP\n";
            showReceipt(transfer(bank, acc, to, amount, r), r);
            break;
        }
        case CustomerOption::Statement:
            showStatement(acc);
            break;
        case CustomerOption::ChangePin:
        {
            string oldPin = readText("Old PIN: ");
            string newPin = readText("New PIN: ");
            showResult(changePin(acc, oldPin, newPin));
            break;
        }
        case CustomerOption::Logout:
            cout << "Goodbye, " << acc.name << ".\n";
            return;
        default:
            cout << "Invalid choice.\n";
        }
    }
}

void customerLogin(Bank& bank)
{
    int number = readInt("Account number: ");
    int index = -1;
    Result result = Result::WrongPin;

    while (result == Result::WrongPin)
    {
        result = login(bank, number, readText("PIN: "), index);
        if (result == Result::WrongPin)
            cout << "[X] Wrong PIN. Attempts left: "
                 << Rules::MAX_PIN_ATTEMPTS - bank.accounts[index].failedPinAttempts << '\n';
    }

    if (result != Result::Success)
    {
        showResult(result);
        return;
    }
    customerSession(bank, index);
}

// ===================== Admin =====================

void adminOpenAccount(Bank& bank)
{
    string name;
    cout << "Name: ";
    getline(cin >> ws, name);

    AccountType type = readInt("Type (1.Savings 2.Current): ") == 1
                           ? AccountType::Savings
                           : AccountType::Current;
    int initial = readInt("Initial deposit: ");
    string pin = readText("PIN: ");

    int newNumber = 0;
    Result result = openAccount(bank, name, type, initial, pin, newNumber);
    showResult(result);
    if (result == Result::Success)
        cout << "New account number: " << newNumber << '\n';
}

void bankReport(const Bank& bank)
{
    cout << "--- BANK REPORT ---\n";
    cout << "Accounts       : " << bank.accounts.size() << '\n';
    cout << "Customer money : " << totalCustomerMoney(bank) << " EGP\n";
    cout << "Fee revenue    : " << bank.feeRevenue << " EGP\n";
    cout << "Interest paid  : " << bank.interestPaid << " EGP\n";
    cout << "Net profit     : " << bank.feeRevenue - bank.interestPaid << " EGP\n";
    cout << "ATM cash       : " << atmCashTotal(bank) << " EGP (";
    for (const NoteSlot& s : bank.atmCash)
        cout << s.value << "x" << s.count << " ";
    cout << ")\n";
}

void adminPanel(Bank& bank)
{
    if (readText("Admin PIN: ") != Rules::ADMIN_PIN)
    {
        cout << "[X] Access denied.\n";
        return;
    }

    while (true)
    {
        cout << "\n=== ADMIN ===\n"
             << "1.Open account 2.Unlock account 3.Refill ATM 4.Apply interest 5.Bank report 6.Back\n";

        AdminOption option = static_cast<AdminOption>(readInt("Choice: "));
        switch (option)
        {
        case AdminOption::OpenAccount:
            adminOpenAccount(bank);
            break;
        case AdminOption::UnlockAccount:
            showResult(unlockAccount(bank, readInt("Account number: ")));
            break;
        case AdminOption::RefillAtm:
            refillAtm(bank);
            cout << "[OK] ATM refilled. Cash now: " << atmCashTotal(bank) << " EGP\n";
            break;
        case AdminOption::ApplyInterest:
        {
            double totalPaid = 0;
            Result result = applyMonthlyInterest(bank, totalPaid);
            showResult(result);
            if (result == Result::Success)
                cout << "Total interest paid: " << totalPaid << " EGP\n";
            break;
        }
        case AdminOption::BankReport:
            bankReport(bank);
            break;
        case AdminOption::Back:
            return;
        default:
            cout << "Invalid choice.\n";
        }
    }
}

// ===================== Front desk =====================

int main()
{
    cout << fixed << setprecision(2);

    Bank bank;
    refillAtm(bank);

    // Opening the branch with two test customers
    int n;
    openAccount(bank, "Ahmed Ali", AccountType::Savings, 15000, "4826", n);
    openAccount(bank, "Sara Mohamed", AccountType::Current, 8000, "7351", n);

    while (true)
    {

        cout << "\n===== WELCOME TO DELTA COMMUNITY BANK =====\n1.Customer 2.Admin 3.Exit\n";
        MainOption option = static_cast<MainOption>(readInt("Choice: "));

        switch (option)
        {
        case MainOption::Customer:
            customerLogin(bank);
            break;
        case MainOption::Admin:
            adminPanel(bank);
            break;
        case MainOption::Exit:
            cout << "Goodbye!\n";
            return 0;
        default:
            cout << "Invalid choice.\n";
        }
    }
}
