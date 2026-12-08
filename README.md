# Simple Bank ATM (C++)

A console ATM system for a fictional bank (Delta Community Bank), built chapter by chapter from real business rules.

## Features

**Customer**
- Login with account number + PIN (account locks after 3 wrong PINs, session lasts 2 hours max)
- Balance (total, available, daily limit left, free withdrawals left)
- Deposit (10 – 50,000 EGP)
- Withdraw (50 – 5,000 EGP, multiples of 50, 10,000 EGP daily limit, 3 free withdrawals/day then 5 EGP fee)
- Transfer (10 – 50,000 EGP, fee = 1%, min 2, max 20 EGP)
- Mini statement (last 5 transactions)
- Change PIN (must be strong and different)

**Admin** (PIN: `2580`)
- Open account (Savings: min 500 EGP, Current: min 0)
- Unlock account
- Refill ATM (200 / 100 / 50 notes)
- Apply monthly interest (1% for active Savings accounts, once every 30 days)
- Bank report (customer money, fee revenue, interest paid, net profit, ATM cash)

## Design

| File | Role |
|---|---|
| `Types.h` | Data model (`Account`, `Transaction`, `Bank`…), business rules (`namespace Rules`), and `enum class Result` |
| `Bank.h` / `Bank.cpp` | Business logic only — every operation validates all rules first, then changes data, and returns a `Result` |
| `main.cpp` | UI only — menus, safe input, and turning a `Result` into a message |

- Business rules live in one place as named constants.
- Business code never prints; the UI decides how to show each `Result`.
- ATM notes are planned greedily (works because 50 | 100 | 200).

## Build & Run

```bash
# g++
g++ -std=c++17 -o atm main.cpp Bank.cpp
./atm

# MSVC (Developer Command Prompt)
cl /EHsc /std:c++17 main.cpp Bank.cpp
main.exe
```

## Test Accounts

| Account | Name | Type | PIN |
|---|---|---|---|
| 1001 | Ahmed Ali | Savings | 4826 |
| 1002 | Sara Mohamed | Current | 7351 |
