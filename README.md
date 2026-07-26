# Banking Management System

Repository/package name: `pf-2025-banking-management-system-coursework`

A browser-based version of a Programming Fundamentals C++ coursework project. The interface remains an interactive developer console: users enter the original menu numbers while `account.txt`, `transactions.txt`, and `admins.txt` are shown beside it.

## Architecture

- `source/original/project01.cpp` preserves the cleaned coursework source. The public download copy is `public/source/project01.cpp`.
- `src/banking_wasm.cpp` is the browser-compatible C++ state-machine adaptation.
- `public/banking.wasm` is compiled from that C++ adaptation and runs all banking rules, menus, accounts, logins, and transactions.
- `public/app.js` only loads WebAssembly, bridges terminal input/output, stores the C++ persistent memory snapshot in `localStorage`, renders the three text files, and downloads their current contents.
- `public/index.html` and `public/styles.css` provide the responsive console layout.
- `scripts/` contains the WebAssembly build, static-site build, verification, and functional smoke-test scripts.

The JavaScript does not simulate or reimplement the banking program.

## Supported coursework features

The WebAssembly program retains customer and manager login, initial manager-password creation, a maximum of five accounts, pending approval, active/pending/locked/deactivated/closed states, locking after three failed PIN attempts, balance display, deposits, withdrawals, transfers, PIN changes, mini statements, account search and listing, status changes, sorting, the manager summary, restart/reset, and browser persistence.

## Browser compatibility adaptation

The Windows console source uses `conio.h`, `_getch()`, and `system("cls")`. Those APIs do not run in a browser, so the live version uses a browser-compatible C++ input state machine compiled to WebAssembly. JavaScript supplies the terminal and browser storage bridge; the untouched Windows behavior is not claimed to run directly in the browser.

The cleaned coursework source differs only where public identity text was removed. The browser-compatible version also contains focused correctness adaptations:

- invalid PIN changes stop before updating the account;
- account search prints the account-holder name;
- transaction rows persist the balance-after value;
- transaction state and IDs persist across refreshes;
- restart reloads the saved C++ state before returning to the welcome screen.

## Author

**Faizan Muhammad**


