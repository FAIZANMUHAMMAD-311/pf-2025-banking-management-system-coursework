import { readFile } from "node:fs/promises";
import path from "node:path";
import { fileURLToPath } from "node:url";

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..");
const bytes = await readFile(path.join(root, "public/banking.wasm"));
const decoder = new TextDecoder();
const encoder = new TextEncoder();

async function createRuntime(snapshot) {
  const { instance } = await WebAssembly.instantiate(bytes, {});
  const e = instance.exports;
  const memory = e.memory;

  if (snapshot) {
    const target = new Uint8Array(memory.buffer, e.bank_persistent_ptr(), e.bank_persistent_size());
    target.set(snapshot);
  }

  e.bank_initialize();

  return {
    e,
    memory,
    read(pointer, length) {
      return decoder.decode(new Uint8Array(memory.buffer, pointer, length));
    },
    output() {
      return this.read(e.bank_output_ptr(), e.bank_output_length());
    },
    file(name) {
      const names = {
        account: ["bank_account_file_ptr", "bank_account_file_length"],
        transactions: ["bank_transaction_file_ptr", "bank_transaction_file_length"],
        admins: ["bank_admin_file_ptr", "bank_admin_file_length"],
      };
      const [pointer, length] = names[name];
      return this.read(e[pointer](), e[length]());
    },
    submit(value = "") {
      const encoded = encoder.encode(value);
      const pointer = e.bank_input_ptr();
      const capacity = e.bank_input_capacity();
      const target = new Uint8Array(memory.buffer, pointer, capacity);
      target.fill(0);
      target.set(encoded.subarray(0, capacity - 1));
      e.bank_submit(Math.min(encoded.length, capacity - 1));
    },
    snapshot() {
      return new Uint8Array(
        memory.buffer,
        e.bank_persistent_ptr(),
        e.bank_persistent_size(),
      ).slice();
    },
  };
}

function expectText(actual, expected, label) {
  if (!actual.includes(expected)) {
    throw new Error(`${label}: expected ${JSON.stringify(expected)} in:\n${actual}`);
  }
}

function continueScreen(runtime) {
  if (runtime.e.bank_input_mode() !== 2) {
    throw new Error(`Expected a continue prompt, received mode ${runtime.e.bank_input_mode()}`);
  }
  runtime.submit();
}

function managerCreateAccount(runtime, name, number, pin, balance) {
  runtime.submit("1");
  expectText(runtime.output(), "Enter account holder name", "Open-account name prompt");
  runtime.submit(name);
  runtime.submit(String(number));
  runtime.submit(String(pin));
  runtime.submit(String(balance));
  expectText(runtime.output(), "Account created successfully", "Account creation");
  continueScreen(runtime);
}

function managerSetStatus(runtime, number, status, confirmation) {
  runtime.submit("4");
  runtime.submit(String(number));
  runtime.submit(status);
  expectText(runtime.output(), confirmation, `Status ${status}`);
  continueScreen(runtime);
}

let runtime = await createRuntime();
expectText(runtime.output(), "Welcome to the Banking Management System", "Welcome screen");
continueScreen(runtime);
expectText(runtime.output(), "MAIN MENU", "Main menu");

runtime.submit("2");
expectText(runtime.output(), "Create a new 4 digit password", "Manager password setup");
runtime.submit("1234");
expectText(runtime.file("admins"), "1234", "admins.txt live update");
continueScreen(runtime);
expectText(runtime.output(), "MANAGER MENU", "Manager menu");

managerCreateAccount(runtime, "Ali Ahmed", 100101, 4321, 5000);
expectText(runtime.file("account"), "100101 5000 P 0 Ali Ahmed", "account.txt live update");
managerCreateAccount(runtime, "Sara Khan", 100102, 5678, 2000);
managerCreateAccount(runtime, "Noor Malik", 100103, 2468, 3000);
managerCreateAccount(runtime, "Omar Shah", 100104, 1357, 4000);
managerCreateAccount(runtime, "Zara Iqbal", 100105, 9876, 1000);

runtime.submit("1");
expectText(runtime.output(), "Limit has reached cannot open new accounts", "Five-account limit");
continueScreen(runtime);

runtime.submit("5");
for (let i = 0; i < 5; i += 1) runtime.submit("Y");
expectText(runtime.output(), "No more pending accounts", "Pending-account approval");
continueScreen(runtime);

managerSetStatus(runtime, 100103, "D", "Status Updated successfully");
managerSetStatus(runtime, 100104, "C", "Status Updated successfully");
managerSetStatus(runtime, 100105, "L", "Status Updated successfully");

runtime.submit("2");
expectText(runtime.output(), "Ali Ahmed", "View all accounts");
expectText(runtime.output(), "Deactivated", "Deactivated status");
expectText(runtime.output(), "Closed", "Closed status");
expectText(runtime.output(), "Locked", "Locked status");
continueScreen(runtime);

runtime.submit("3");
runtime.submit("100101");
expectText(runtime.output(), "Name: Ali Ahmed", "Account-holder name search");
continueScreen(runtime);

runtime.submit("6");
runtime.submit("4");
expectText(runtime.output(), "SORTED ACCOUNTS", "Sort accounts");
continueScreen(runtime);

runtime.submit("7");
expectText(runtime.output(), "MANAGER SUMMARY REPORT", "Manager summary");
expectText(runtime.output(), "Total Accounts: 5", "Manager account count");
continueScreen(runtime);

runtime.submit("0");
continueScreen(runtime);
runtime.submit("1");
runtime.submit("100101");
runtime.submit("4321");
continueScreen(runtime);
expectText(runtime.output(), "CUSTOMER MENU", "Customer login");

runtime.submit("1");
expectText(runtime.output(), "your current balance is: $5000", "Display balance");
continueScreen(runtime);

runtime.submit("2");
runtime.submit("1000");
expectText(runtime.output(), "Deposit successful", "Deposit");
expectText(runtime.file("transactions"), "000001 |  1 | 100101 |     -1 |     1000 |     6000", "Deposit row");
continueScreen(runtime);

runtime.submit("3");
runtime.submit("500");
expectText(runtime.output(), "Withdraw successful", "Withdrawal");
expectText(runtime.file("transactions"), "000002 |  2 | 100101 |     -1 |      500 |     5500", "Withdrawal row");
continueScreen(runtime);

runtime.submit("4");
runtime.submit("100102");
runtime.submit("750");
expectText(runtime.output(), "Transfer successful", "Transfer");
expectText(runtime.file("transactions"), "000003 |  3 | 100101 | 100102 |      750 |     4750", "Transfer-out row");
expectText(runtime.file("transactions"), "000003 |  4 | 100102 | 100101 |      750 |     2750", "Transfer-in row");
continueScreen(runtime);

runtime.submit("6");
runtime.submit("10");
expectText(runtime.output(), "MINI STATEMENT", "Mini statement");
expectText(runtime.output(), "Balance after: 4750", "Mini-statement balance");
continueScreen(runtime);

runtime.submit("5");
runtime.submit("1111");
expectText(runtime.output(), "Incorrect pin entered", "Invalid PIN change");
if (runtime.e.bank_input_mode() !== 2) throw new Error("Invalid PIN change did not stop");
continueScreen(runtime);

runtime.submit("0");
continueScreen(runtime);
runtime.submit("1");
runtime.submit("100101");
runtime.submit("1111");
runtime.submit("2222");
runtime.submit("3333");
expectText(runtime.output(), "Account LOCKED after 3 failed attempts", "Three-attempt lock");
expectText(runtime.file("account"), "100101 4750 L 3 Ali Ahmed", "Locked account persistence");
continueScreen(runtime);

runtime.submit("2");
runtime.submit("1234");
continueScreen(runtime);
managerSetStatus(runtime, 100101, "U", "Account unlocked and activated");
expectText(runtime.file("account"), "100101 4750 A 0 Ali Ahmed", "Unlock persistence");

runtime.submit("2");
expectText(runtime.output(), "100101", "Final account listing");
continueScreen(runtime);

const saved = runtime.snapshot();
runtime.e.bank_restart_program();
expectText(runtime.output(), "Welcome to the Banking Management System", "Restart");
expectText(runtime.file("account"), "100101 4750 A 0 Ali Ahmed", "Restart data retention");

runtime = await createRuntime(saved);
expectText(runtime.file("account"), "100101 4750 A 0 Ali Ahmed", "Refresh persistence");
expectText(runtime.file("transactions"), "000003", "Transaction refresh persistence");
expectText(runtime.file("admins"), "1234", "Admin refresh persistence");

runtime.e.bank_reset_all();
if (runtime.file("account") !== "0\n") throw new Error("Reset did not clear account.txt");
if (runtime.file("transactions") !== "") throw new Error("Reset did not clear transactions.txt");
if (runtime.file("admins") !== "") throw new Error("Reset did not clear admins.txt");

console.log("Complete C++ WebAssembly customer, manager, persistence, restart, and reset flow passed.");
