// Browser-compatible C++ adaptation of the Banking Management System coursework.
// Compiled to WebAssembly without a runtime. The browser provides the terminal
// shell and persists the binary program state in localStorage.

extern "C" void* memset(void* dest, int value, unsigned long count) {
  unsigned char* p = (unsigned char*)dest;
  for (unsigned long i = 0; i < count; ++i) p[i] = (unsigned char)value;
  return dest;
}

extern "C" void* memcpy(void* dest, const void* src, unsigned long count) {
  unsigned char* d = (unsigned char*)dest;
  const unsigned char* s = (const unsigned char*)src;
  for (unsigned long i = 0; i < count; ++i) d[i] = s[i];
  return dest;
}

typedef unsigned int u32;
typedef unsigned long long u64;
typedef long long i64;

static const u32 DATA_MAGIC = 0x42414E4B; // BANK
static const int DATA_VERSION = 1;
static const int TOTAL_ACCOUNTS = 5;
static const int MAX_TXN = 500;
static const int OUTPUT_CAP = 65536;
static const int FILE_CAP = 49152;
static const int INPUT_CAP = 256;

struct Account {
  int number;
  int pin_scrambled[4];
  int pin;
  int balance;
  int status;
  int failed_attempts;
  char name[30];
};

struct Transaction {
  i64 id;
  int type;
  int amount;
  int balance_after;
  int other_account;
  int account_index;
  int source_account;
  int destination_account;
};

struct PersistentData {
  u32 magic;
  int version;
  int account_count;
  Account accounts[TOTAL_ACCOUNTS];
  int total_transactions;
  Transaction transactions[MAX_TXN];
  int manager_password;
  i64 next_transaction_id;
};

static PersistentData data;
static char output_buffer[OUTPUT_CAP];
static int output_length = 0;
static char input_buffer[INPUT_CAP];
static char account_file[FILE_CAP];
static int account_file_length = 0;
static char transaction_file[FILE_CAP];
static int transaction_file_length = 0;
static char admin_file[128];
static int admin_file_length = 0;
static char status_buffer[256];
static int status_length = 0;

static int current_account = -1;
static int pending_destination = -1;
static int pending_new_pin = -1;
static int pending_account_number = -1;
static int pending_initial_balance = 0;
static char pending_name[30];
static int approval_index = 0;
static int program_exited = 0;

enum InputMode {
  MODE_TEXT = 0,
  MODE_PIN = 1,
  MODE_CONTINUE = 2,
  MODE_DISABLED = 3
};

enum ScreenState {
  STATE_START_CONTINUE = 0,
  STATE_MAIN_CHOICE,
  STATE_CUSTOMER_ACCOUNT,
  STATE_CUSTOMER_PIN,
  STATE_CUSTOMER_MENU,
  STATE_DEPOSIT_AMOUNT,
  STATE_WITHDRAW_AMOUNT,
  STATE_TRANSFER_DEST,
  STATE_TRANSFER_AMOUNT,
  STATE_PIN_CURRENT,
  STATE_PIN_NEW,
  STATE_PIN_CONFIRM,
  STATE_MINI_COUNT,
  STATE_MANAGER_CREATE_PASSWORD,
  STATE_MANAGER_LOGIN_PASSWORD,
  STATE_MANAGER_MENU,
  STATE_OPEN_NAME,
  STATE_OPEN_ACCOUNT_NUMBER,
  STATE_OPEN_PIN,
  STATE_OPEN_BALANCE,
  STATE_SEARCH_ACCOUNT,
  STATE_STATUS_ACCOUNT,
  STATE_STATUS_CHOICE,
  STATE_APPROVE_ACCOUNT,
  STATE_SORT_CHOICE,
  STATE_CONTINUE_MAIN,
  STATE_CONTINUE_CUSTOMER,
  STATE_CONTINUE_MANAGER,
  STATE_EXITED
};

static ScreenState state = STATE_START_CONTINUE;

static void zero_bytes(void* ptr, int count) {
  unsigned char* p = (unsigned char*)ptr;
  for (int i = 0; i < count; ++i) p[i] = 0;
}

static int str_len(const char* text) {
  int n = 0;
  while (text && text[n]) ++n;
  return n;
}

static void copy_text(char* dst, const char* src, int cap) {
  if (cap <= 0) return;
  int i = 0;
  while (src && src[i] && i < cap - 1) {
    dst[i] = src[i];
    ++i;
  }
  dst[i] = 0;
}

static int parse_int(const char* text, int* ok) {
  int i = 0;
  while (text[i] == ' ' || text[i] == '\t') ++i;
  int sign = 1;
  if (text[i] == '-') { sign = -1; ++i; }
  int value = 0;
  int digits = 0;
  while (text[i] >= '0' && text[i] <= '9') {
    value = value * 10 + (text[i] - '0');
    ++i;
    ++digits;
  }
  while (text[i] == ' ' || text[i] == '\t') ++i;
  *ok = digits > 0 && text[i] == 0;
  return sign * value;
}

static void clear_output() {
  output_length = 0;
  output_buffer[0] = 0;
}

static void append_char_to(char* buffer, int* length, int cap, char c) {
  if (*length >= cap - 1) return;
  buffer[(*length)++] = c;
  buffer[*length] = 0;
}

static void append_text_to(char* buffer, int* length, int cap, const char* text) {
  for (int i = 0; text && text[i]; ++i) append_char_to(buffer, length, cap, text[i]);
}

static void append_int_to(char* buffer, int* length, int cap, i64 value) {
  if (value == 0) {
    append_char_to(buffer, length, cap, '0');
    return;
  }
  if (value < 0) {
    append_char_to(buffer, length, cap, '-');
    value = -value;
  }
  char digits[32];
  int n = 0;
  while (value > 0 && n < 31) {
    digits[n++] = (char)('0' + (value % 10));
    value /= 10;
  }
  for (int i = n - 1; i >= 0; --i) append_char_to(buffer, length, cap, digits[i]);
}

static int digit_count(i64 value) {
  if (value == 0) return 1;
  int count = value < 0 ? 1 : 0;
  if (value < 0) value = -value;
  while (value > 0) { value /= 10; ++count; }
  return count;
}

static void append_padded_int_to(char* buffer, int* length, int cap, i64 value, int width, char fill) {
  int count = digit_count(value);
  for (int i = count; i < width; ++i) append_char_to(buffer, length, cap, fill);
  append_int_to(buffer, length, cap, value);
}

static void out(const char* text) { append_text_to(output_buffer, &output_length, OUTPUT_CAP, text); }
static void out_int(i64 value) { append_int_to(output_buffer, &output_length, OUTPUT_CAP, value); }

static void set_status(const char* text) {
  status_length = 0;
  status_buffer[0] = 0;
  append_text_to(status_buffer, &status_length, 256, text);
}

static void reset_persistent_data() {
  zero_bytes(&data, (int)sizeof(PersistentData));
  data.magic = DATA_MAGIC;
  data.version = DATA_VERSION;
  data.account_count = 0;
  data.total_transactions = 0;
  data.manager_password = -1;
  data.next_transaction_id = 1;
}

static int find_account(int account_number) {
  for (int i = 0; i < data.account_count; ++i) {
    if (data.accounts[i].number == account_number) return i;
  }
  return -1;
}

static void pin_scramble(int pin, int out_digits[4]) {
  out_digits[0] = ((pin / 1000) % 10) ^ 7;
  out_digits[1] = ((pin / 100) % 10) ^ 7;
  out_digits[2] = ((pin / 10) % 10) ^ 7;
  out_digits[3] = (pin % 10) ^ 7;
}

static const char* status_name(int status) {
  if (status == 'A') return "Active";
  if (status == 'P') return "Pending";
  if (status == 'D') return "Deactivated";
  if (status == 'C') return "Closed";
  if (status == 'L') return "Locked";
  return "Unknown";
}

static void rebuild_files() {
  account_file_length = 0;
  account_file[0] = 0;
  append_int_to(account_file, &account_file_length, FILE_CAP, data.account_count);
  append_char_to(account_file, &account_file_length, FILE_CAP, '\n');
  for (int i = 0; i < data.account_count; ++i) {
    Account* a = &data.accounts[i];
    append_int_to(account_file, &account_file_length, FILE_CAP, a->number);
    append_char_to(account_file, &account_file_length, FILE_CAP, ' ');
    append_int_to(account_file, &account_file_length, FILE_CAP, a->balance);
    append_char_to(account_file, &account_file_length, FILE_CAP, ' ');
    append_char_to(account_file, &account_file_length, FILE_CAP, (char)a->status);
    append_char_to(account_file, &account_file_length, FILE_CAP, ' ');
    append_int_to(account_file, &account_file_length, FILE_CAP, a->failed_attempts);
    append_char_to(account_file, &account_file_length, FILE_CAP, ' ');
    append_text_to(account_file, &account_file_length, FILE_CAP, a->name);
    append_char_to(account_file, &account_file_length, FILE_CAP, '\n');
    for (int k = 0; k < 4; ++k) {
      append_int_to(account_file, &account_file_length, FILE_CAP, a->pin_scrambled[k]);
      append_char_to(account_file, &account_file_length, FILE_CAP, ' ');
    }
    append_char_to(account_file, &account_file_length, FILE_CAP, '\n');
  }

  transaction_file_length = 0;
  transaction_file[0] = 0;
  for (int i = 0; i < data.total_transactions; ++i) {
    Transaction* t = &data.transactions[i];
    append_padded_int_to(transaction_file, &transaction_file_length, FILE_CAP, t->id, 6, '0');
    append_text_to(transaction_file, &transaction_file_length, FILE_CAP, " | ");
    append_padded_int_to(transaction_file, &transaction_file_length, FILE_CAP, t->type, 2, ' ');
    append_text_to(transaction_file, &transaction_file_length, FILE_CAP, " | ");
    append_padded_int_to(transaction_file, &transaction_file_length, FILE_CAP, t->source_account, 6, ' ');
    append_text_to(transaction_file, &transaction_file_length, FILE_CAP, " | ");
    append_padded_int_to(transaction_file, &transaction_file_length, FILE_CAP, t->destination_account, 6, ' ');
    append_text_to(transaction_file, &transaction_file_length, FILE_CAP, " | ");
    append_padded_int_to(transaction_file, &transaction_file_length, FILE_CAP, t->amount, 8, ' ');
    append_text_to(transaction_file, &transaction_file_length, FILE_CAP, " | ");
    append_padded_int_to(transaction_file, &transaction_file_length, FILE_CAP, t->balance_after, 8, ' ');
    append_char_to(transaction_file, &transaction_file_length, FILE_CAP, '\n');
  }

  admin_file_length = 0;
  admin_file[0] = 0;
  if (data.manager_password != -1) {
    append_int_to(admin_file, &admin_file_length, 128, data.manager_password);
  }
}

static void record_transaction(i64 transaction_id, int account_index, int type, int amount, int other_account) {
  if (data.total_transactions >= MAX_TXN) data.total_transactions = 0;
  int slot = data.total_transactions++;
  Transaction* t = &data.transactions[slot];
  t->id = transaction_id;
  t->type = type;
  t->amount = amount;
  t->balance_after = data.accounts[account_index].balance;
  t->other_account = other_account;
  t->account_index = account_index;
  t->source_account = data.accounts[account_index].number;
  t->destination_account = other_account;
  rebuild_files();
}

static void first_page(int fresh) {
  clear_output();
  if (fresh) {
    out("account.txt not found, created empty file...\n");
    out("Transactions.txt not found, starting with id 1.\n\n");
  }
  out("========================================\n");
  out("  Welcome to the Banking Management System\n");
  out("     ---------------------------\n");
  out("========================================\n\n\n");
  out("Press Enter to continue to the main menu.....");
  state = STATE_START_CONTINUE;
  set_status("Program started");
}

static void show_main_menu() {
  clear_output();
  out("<><><><><><><> MAIN MENU <><><><><><><>\n");
  out("1. Customer login\n");
  out("2. Manager login (admin)\n");
  out("0. Exit\n\n\n");
  out("Enter choice: ");
  state = STATE_MAIN_CHOICE;
  current_account = -1;
  set_status("Main menu");
}

static void show_customer_menu() {
  clear_output();
  out("<><><><><><> CUSTOMER MENU <><><><><><>\n");
  out("1. Display Balance\n");
  out("2. Deposit\n");
  out("3. Withdraw\n");
  out("4. Transfer Funds\n");
  out("5. Change Pin\n");
  out("6. Mini statement\n");
  out("0. Logout\n");
  out("<><><><><><><><><><><><><><><><><><><><>\n\n");
  out("Enter choice: ");
  state = STATE_CUSTOMER_MENU;
  set_status("Customer menu");
}

static void show_manager_menu() {
  clear_output();
  out("========= MANAGER MENU =========\n");
  out("1. Open New Account\n");
  out("2. View All Account\n");
  out("3. Search Account\n");
  out("4. Modify Account Status\n");
  out("5. Approve Pending Accounts\n");
  out("6. View Accounts (Sorted)\n");
  out("7. Manager summary\n");
  out("0. Logout\n\n");
  out("Enter choice: ");
  state = STATE_MANAGER_MENU;
  set_status("Manager menu");
}

static void append_submitted_input(const char* text, int pin_mode) {
  if (pin_mode) out("****\n");
  else { out(text); out("\n"); }
}

static void continue_to(ScreenState next, const char* message) {
  out("\n");
  out(message);
  if (next == STATE_CONTINUE_MAIN) state = STATE_CONTINUE_MAIN;
  else if (next == STATE_CONTINUE_CUSTOMER) state = STATE_CONTINUE_CUSTOMER;
  else state = STATE_CONTINUE_MANAGER;
}

static void print_balance(int idx) {
  out("________________________________\n");
  out("your current balance is: $");
  out_int(data.accounts[idx].balance);
  out("\n________________________________\n\n");
}

static void print_mini_statement(int idx, int requested) {
  out("\n----------------------- MINI STATEMENT -----------------------\n");
  out("TYPE                         AMOUNT       BALANCE AFTER\n");
  out("--------------------------------------------------------------\n");
  int count = 0;
  for (int i = data.total_transactions - 1; i >= 0 && count < requested; --i) {
    Transaction* t = &data.transactions[i];
    if (t->account_index != idx) continue;
    if (t->type == 1) out("Deposit");
    else if (t->type == 2) out("Withdraw");
    else if (t->type == 3) { out("Transfer out to "); out_int(t->other_account); }
    else if (t->type == 4) { out("Transfer in from "); out_int(t->other_account); }
    else out("Unknown Transaction");
    out(" | Amount: "); out_int(t->amount);
    out(" | Balance after: "); out_int(t->balance_after);
    out("\n");
    ++count;
  }
  if (count == 0) out("No recent transactions found!\n");
  out("--------------------------------------------------------------\n");
}

static void print_all_accounts() {
  if (data.account_count == 0) {
    out("No accounts exist in system.\n");
    return;
  }
  out("=========== ALL ACCOUNTS ===========\n");
  out("Name                 Account     PIN     Balance     Status     Failed Attempts\n");
  out("-------------------------------------------------------------------------------\n");
  for (int i = 0; i < data.account_count; ++i) {
    Account* a = &data.accounts[i];
    out(a->name); out(" | "); out_int(a->number); out(" | "); out_int(a->pin);
    out(" | "); out_int(a->balance); out(" | "); out(status_name(a->status));
    out(" | "); out_int(a->failed_attempts); out("\n");
  }
  out("-------------------------------------------------------------------------------\n");
}

static void show_next_pending() {
  while (approval_index < data.account_count && data.accounts[approval_index].status != 'P') ++approval_index;
  if (approval_index >= data.account_count) {
    out("No more pending accounts.\n");
    rebuild_files();
    continue_to(STATE_CONTINUE_MANAGER, "Press Enter to continue.....");
    return;
  }
  Account* a = &data.accounts[approval_index];
  out("Account Number: "); out_int(a->number); out("\n");
  out("Initial Balance: "); out_int(a->balance); out("\n");
  out("Approve this account? (Y/N): ");
  state = STATE_APPROVE_ACCOUNT;
}

static void print_sorted_accounts(int choice) {
  int order[TOTAL_ACCOUNTS];
  for (int i = 0; i < data.account_count; ++i) order[i] = i;
  for (int i = 0; i < data.account_count - 1; ++i) {
    for (int j = i + 1; j < data.account_count; ++j) {
      Account* a = &data.accounts[order[i]];
      Account* b = &data.accounts[order[j]];
      int swap = 0;
      if (choice == 1 && a->number > b->number) swap = 1;
      else if (choice == 2 && a->number < b->number) swap = 1;
      else if (choice == 3 && a->balance > b->balance) swap = 1;
      else if (choice == 4 && a->balance < b->balance) swap = 1;
      if (swap) { int t = order[i]; order[i] = order[j]; order[j] = t; }
    }
  }
  out("=========== SORTED ACCOUNTS ===========\n\n");
  out("Account     PIN     Balance     Status     Failed Attempts\n");
  out("----------------------------------------------------------\n");
  for (int i = 0; i < data.account_count; ++i) {
    Account* a = &data.accounts[order[i]];
    out_int(a->number); out(" | "); out_int(a->pin); out(" | "); out_int(a->balance);
    out(" | "); out(status_name(a->status)); out(" | "); out_int(a->failed_attempts); out("\n");
  }
  out("----------------------------------------------------------\n");
}

static void print_manager_summary() {
  out("=========== MANAGER SUMMARY REPORT ============\n");
  if (data.account_count == 0) { out("No account exist in system.\n"); return; }
  int active = 0, deactive = 0, closed = 0, locked = 0, pending = 0;
  i64 total_money = 0;
  int highest = 0, lowest = 0;
  for (int i = 0; i < data.account_count; ++i) {
    int s = data.accounts[i].status;
    if (s == 'A') ++active;
    else if (s == 'D') ++deactive;
    else if (s == 'C') ++closed;
    else if (s == 'L') ++locked;
    else if (s == 'P') ++pending;
    total_money += data.accounts[i].balance;
    if (data.accounts[i].balance > data.accounts[highest].balance) highest = i;
    if (data.accounts[i].balance < data.accounts[lowest].balance) lowest = i;
  }
  out("Total Accounts: "); out_int(data.account_count); out("\n");
  out("Active Accounts: "); out_int(active); out("\n");
  out("Deactivated Accounts: "); out_int(deactive); out("\n");
  out("Closed Accounts: "); out_int(closed); out("\n");
  out("Locked Accounts: "); out_int(locked); out("\n");
  out("Pending Approval: "); out_int(pending); out("\n\n");
  out("Total money in bank: "); out_int(total_money); out("\n\n");
  out("Highest balance account: "); out_int(data.accounts[highest].number);
  out(" | Balance: "); out_int(data.accounts[highest].balance); out("\n");
  out("Lowest balance account: "); out_int(data.accounts[lowest].number);
  out(" | Balance: "); out_int(data.accounts[lowest].balance); out("\n\n");
  out("Total Transactions Recorded: "); out_int(data.total_transactions); out("\n");
  out("===============================================\n");
}

extern "C" {

__attribute__((export_name("bank_persistent_ptr"))) int bank_persistent_ptr() { return (int)(unsigned long)&data; }
__attribute__((export_name("bank_persistent_size"))) int bank_persistent_size() { return (int)sizeof(PersistentData); }
__attribute__((export_name("bank_input_ptr"))) int bank_input_ptr() { return (int)(unsigned long)input_buffer; }
__attribute__((export_name("bank_input_capacity"))) int bank_input_capacity() { return INPUT_CAP; }
__attribute__((export_name("bank_output_ptr"))) int bank_output_ptr() { return (int)(unsigned long)output_buffer; }
__attribute__((export_name("bank_output_length"))) int bank_output_length() { return output_length; }
__attribute__((export_name("bank_account_file_ptr"))) int bank_account_file_ptr() { return (int)(unsigned long)account_file; }
__attribute__((export_name("bank_account_file_length"))) int bank_account_file_length() { return account_file_length; }
__attribute__((export_name("bank_transaction_file_ptr"))) int bank_transaction_file_ptr() { return (int)(unsigned long)transaction_file; }
__attribute__((export_name("bank_transaction_file_length"))) int bank_transaction_file_length() { return transaction_file_length; }
__attribute__((export_name("bank_admin_file_ptr"))) int bank_admin_file_ptr() { return (int)(unsigned long)admin_file; }
__attribute__((export_name("bank_admin_file_length"))) int bank_admin_file_length() { return admin_file_length; }
__attribute__((export_name("bank_status_ptr"))) int bank_status_ptr() { return (int)(unsigned long)status_buffer; }
__attribute__((export_name("bank_status_length"))) int bank_status_length() { return status_length; }
__attribute__((export_name("bank_state"))) int bank_state() { return (int)state; }
__attribute__((export_name("bank_program_exited"))) int bank_program_exited() { return program_exited; }

__attribute__((export_name("bank_input_mode"))) int bank_input_mode() {
  if (state == STATE_CUSTOMER_PIN || state == STATE_PIN_CURRENT || state == STATE_PIN_NEW ||
      state == STATE_PIN_CONFIRM || state == STATE_MANAGER_CREATE_PASSWORD ||
      state == STATE_MANAGER_LOGIN_PASSWORD || state == STATE_OPEN_PIN) return MODE_PIN;
  if (state == STATE_START_CONTINUE || state == STATE_CONTINUE_MAIN ||
      state == STATE_CONTINUE_CUSTOMER || state == STATE_CONTINUE_MANAGER) return MODE_CONTINUE;
  if (state == STATE_EXITED) return MODE_DISABLED;
  return MODE_TEXT;
}

__attribute__((export_name("bank_initialize"))) void bank_initialize() {
  int fresh = 0;
  if (data.magic != DATA_MAGIC || data.version != DATA_VERSION || data.account_count < 0 ||
      data.account_count > TOTAL_ACCOUNTS || data.total_transactions < 0 ||
      data.total_transactions > MAX_TXN) {
    reset_persistent_data();
    fresh = 1;
  }
  rebuild_files();
  current_account = -1;
  pending_destination = -1;
  pending_new_pin = -1;
  program_exited = 0;
  first_page(fresh);
}

__attribute__((export_name("bank_restart_program"))) void bank_restart_program() {
  current_account = -1;
  program_exited = 0;
  first_page(0);
}

__attribute__((export_name("bank_reset_all"))) void bank_reset_all() {
  reset_persistent_data();
  rebuild_files();
  current_account = -1;
  program_exited = 0;
  first_page(1);
}

__attribute__((export_name("bank_submit"))) void bank_submit(int input_length) {
  if (input_length < 0) input_length = 0;
  if (input_length >= INPUT_CAP) input_length = INPUT_CAP - 1;
  input_buffer[input_length] = 0;
  int ok = 0;
  int value = 0;

  if (state == STATE_START_CONTINUE) { show_main_menu(); return; }
  if (state == STATE_CONTINUE_MAIN) { show_main_menu(); return; }
  if (state == STATE_CONTINUE_CUSTOMER) { show_customer_menu(); return; }
  if (state == STATE_CONTINUE_MANAGER) { show_manager_menu(); return; }
  if (state == STATE_EXITED) return;

  int pin_mode = bank_input_mode() == MODE_PIN;
  append_submitted_input(input_buffer, pin_mode);

  if (state == STATE_MAIN_CHOICE) {
    value = parse_int(input_buffer, &ok);
    if (!ok) { out("Invalid option. Try again\nEnter choice: "); return; }
    if (value == 1) {
      clear_output();
      if (data.account_count == 0) {
        out("No accounts exist. Ask manager to open an account first.\n");
        continue_to(STATE_CONTINUE_MAIN, "Press Enter to return to the main menu...");
      } else {
        out("Enter Account Number: "); state = STATE_CUSTOMER_ACCOUNT;
      }
    } else if (value == 2) {
      clear_output(); out("========== MANAGER LOGIN ==========\n");
      if (data.manager_password == -1) {
        out("No admin password set. Create a new 4 digit password: ");
        state = STATE_MANAGER_CREATE_PASSWORD;
      } else {
        out("Enter manager password: "); state = STATE_MANAGER_LOGIN_PASSWORD;
      }
    } else if (value == 0) {
      out("Exiting. Goodbye\n");
      state = STATE_EXITED; program_exited = 1; set_status("Program exited");
    } else {
      out("Invalid option. Try again\nEnter choice: ");
    }
    return;
  }

  if (state == STATE_CUSTOMER_ACCOUNT) {
    value = parse_int(input_buffer, &ok);
    current_account = ok ? find_account(value) : -1;
    if (current_account == -1) {
      out("Error: Account does not exist!\n");
      continue_to(STATE_CONTINUE_MAIN, "Press Enter to return to the main menu..."); return;
    }
    int s = data.accounts[current_account].status;
    if (s == 'C' || s == 'D' || s == 'L') {
      out("Login failed: This account is "); out(status_name(s)); out(".\n");
      continue_to(STATE_CONTINUE_MAIN, "Press Enter to return to the main menu..."); return;
    }
    out("Enter 4-digit PIN: "); state = STATE_CUSTOMER_PIN; return;
  }

  if (state == STATE_CUSTOMER_PIN) {
    value = parse_int(input_buffer, &ok);
    Account* a = &data.accounts[current_account];
    if (ok && value == a->pin) {
      out("Login successful!\n"); a->failed_attempts = 0; rebuild_files();
      continue_to(STATE_CONTINUE_CUSTOMER, "Press Enter to open the customer menu...");
    } else {
      ++a->failed_attempts; rebuild_files();
      int left = 3 - a->failed_attempts;
      if (left > 0) {
        out("Wrong PIN! ("); out_int(left); out(" attempts left)\nEnter 4-digit PIN: ");
      } else {
        a->status = 'L'; rebuild_files();
        out("Account LOCKED after 3 failed attempts.\n");
        continue_to(STATE_CONTINUE_MAIN, "Press Enter to return to the main menu...");
      }
    }
    return;
  }

  if (state == STATE_CUSTOMER_MENU) {
    value = parse_int(input_buffer, &ok);
    if (!ok) { out("Invalid choice. Please try again.\nEnter choice: "); return; }
    Account* a = &data.accounts[current_account];
    if (a->status == 'P' && value != 1 && value != 0) {
      out("=============================================\n");
      out("   Your account is PENDING approval.\n");
      out("   You can LOGIN but cannot perform actions.\n");
      out("   Please wait for Manager approval.\n");
      out("=============================================\n");
      continue_to(STATE_CONTINUE_CUSTOMER, "Press Enter to return to menu..."); return;
    }
    if (value == 1) {
      print_balance(current_account);
      continue_to(STATE_CONTINUE_CUSTOMER, "Press Enter to return to the menu...");
    } else if (value == 2) { out("Enter amount to deposit: "); state = STATE_DEPOSIT_AMOUNT; }
    else if (value == 3) { out("Enter withdraw amount: "); state = STATE_WITHDRAW_AMOUNT; }
    else if (value == 4) { out("Enter destination account number: "); state = STATE_TRANSFER_DEST; }
    else if (value == 5) { out("Enter current pin: "); state = STATE_PIN_CURRENT; }
    else if (value == 6) { out("How many recent transactions do you wanna see? "); state = STATE_MINI_COUNT; }
    else if (value == 0) {
      out("logging out. Thank you for using our ATM service.\n");
      continue_to(STATE_CONTINUE_MAIN, "Press Enter to return to the main menu...");
    } else { out("Invalid choice. Please try again.\nEnter choice: "); }
    return;
  }

  if (state == STATE_DEPOSIT_AMOUNT) {
    value = parse_int(input_buffer, &ok);
    if (ok && value > 0) {
      data.accounts[current_account].balance += value;
      i64 id = data.next_transaction_id++;
      record_transaction(id, current_account, 1, value, -1);
      out("Deposit successful!\n");
    } else out("Invalid or insufficient fund!\n");
    continue_to(STATE_CONTINUE_CUSTOMER, "Press Enter to return to the menu..."); return;
  }

  if (state == STATE_WITHDRAW_AMOUNT) {
    value = parse_int(input_buffer, &ok);
    if (ok && value > 0 && value <= data.accounts[current_account].balance) {
      data.accounts[current_account].balance -= value;
      i64 id = data.next_transaction_id++;
      record_transaction(id, current_account, 2, value, -1);
      out("Withdraw successful!\n");
    } else out("Invalid or insufficient funds!\n");
    continue_to(STATE_CONTINUE_CUSTOMER, "Press Enter to return to the menu..."); return;
  }

  if (state == STATE_TRANSFER_DEST) {
    value = parse_int(input_buffer, &ok);
    pending_destination = ok ? find_account(value) : -1;
    if (pending_destination == -1) {
      out("Destination account not found!\n");
      continue_to(STATE_CONTINUE_CUSTOMER, "Press Enter to return to the menu...");
    } else if (data.accounts[pending_destination].status != 'A') {
      out("Destination account is not active!\n");
      continue_to(STATE_CONTINUE_CUSTOMER, "Press Enter to return to the menu...");
    } else if (pending_destination == current_account) {
      out("You cannot transfer funds to the same account.\n");
      continue_to(STATE_CONTINUE_CUSTOMER, "Press Enter to return to the menu...");
    } else {
      out("Enter amount to transfer: "); state = STATE_TRANSFER_AMOUNT;
    }
    return;
  }

  if (state == STATE_TRANSFER_AMOUNT) {
    value = parse_int(input_buffer, &ok);
    if (ok && value > 0 && value <= data.accounts[current_account].balance) {
      int receiver_number = data.accounts[pending_destination].number;
      int sender_number = data.accounts[current_account].number;
      data.accounts[current_account].balance -= value;
      data.accounts[pending_destination].balance += value;
      i64 id = data.next_transaction_id++;
      record_transaction(id, current_account, 3, value, receiver_number);
      record_transaction(id, pending_destination, 4, value, sender_number);
      out("Transfer successful!\nSent "); out_int(value); out(" to account "); out_int(receiver_number); out("\n");
    } else out("Invalid or insufficient funds!\n");
    continue_to(STATE_CONTINUE_CUSTOMER, "Press Enter to return to the menu..."); return;
  }

  if (state == STATE_PIN_CURRENT) {
    value = parse_int(input_buffer, &ok);
    if (!ok || value != data.accounts[current_account].pin) {
      out("Incorrect pin entered;\n");
      continue_to(STATE_CONTINUE_CUSTOMER, "Press Enter to return to the menu...");
    } else { out("Enter new 4-digit pin: "); state = STATE_PIN_NEW; }
    return;
  }

  if (state == STATE_PIN_NEW) {
    value = parse_int(input_buffer, &ok);
    if (!ok || value < 1000 || value > 9999) {
      out("Pin must be exactly 4 digits!\n");
      continue_to(STATE_CONTINUE_CUSTOMER, "Press Enter to return to the menu...");
    } else if (value == data.accounts[current_account].pin) {
      out("New pin cannot be same as old pin.\n");
      continue_to(STATE_CONTINUE_CUSTOMER, "Press Enter to return to the menu...");
    } else {
      pending_new_pin = value; out("Confirm pin: "); state = STATE_PIN_CONFIRM;
    }
    return;
  }

  if (state == STATE_PIN_CONFIRM) {
    value = parse_int(input_buffer, &ok);
    if (!ok || value != pending_new_pin) out("Pin confirmation failed!\n");
    else {
      data.accounts[current_account].pin = pending_new_pin;
      pin_scramble(pending_new_pin, data.accounts[current_account].pin_scrambled);
      rebuild_files(); out("Pin changed successfully.\n");
    }
    continue_to(STATE_CONTINUE_CUSTOMER, "Press Enter to return to the menu..."); return;
  }

  if (state == STATE_MINI_COUNT) {
    value = parse_int(input_buffer, &ok);
    if (!ok || value <= 0) out("Invalid number!\n");
    else print_mini_statement(current_account, value);
    continue_to(STATE_CONTINUE_CUSTOMER, "Press Enter to return to the menu..."); return;
  }

  if (state == STATE_MANAGER_CREATE_PASSWORD) {
    value = parse_int(input_buffer, &ok);
    if (!ok || value < 1000 || value > 9999) {
      out("Password must be 4 digits.\n");
      continue_to(STATE_CONTINUE_MAIN, "Press Enter to return to the main menu...");
    } else {
      data.manager_password = value; rebuild_files(); out("Manager password set successfully.\n");
      continue_to(STATE_CONTINUE_MANAGER, "Press Enter to open the manager menu...");
    }
    return;
  }

  if (state == STATE_MANAGER_LOGIN_PASSWORD) {
    value = parse_int(input_buffer, &ok);
    if (ok && value == data.manager_password) {
      out("Manager login successful\n");
      continue_to(STATE_CONTINUE_MANAGER, "Press Enter to open the manager menu...");
    } else {
      out("Invalid password\n");
      continue_to(STATE_CONTINUE_MAIN, "Press Enter to return to the main menu...");
    }
    return;
  }

  if (state == STATE_MANAGER_MENU) {
    value = parse_int(input_buffer, &ok);
    if (!ok) { out("Invalid option.\nEnter choice: "); return; }
    if (value == 1) {
      clear_output();
      if (data.account_count >= TOTAL_ACCOUNTS) {
        out("Limit has reached cannot open new accounts (meow meow).\n");
        continue_to(STATE_CONTINUE_MANAGER, "Press Enter to return to the manager menu...");
      } else { out("===== OPEN NEW ACCOUNT =====\nEnter account holder name: "); state = STATE_OPEN_NAME; }
    } else if (value == 2) {
      clear_output(); print_all_accounts();
      continue_to(STATE_CONTINUE_MANAGER, "Press Enter to return to the manager menu...");
    } else if (value == 3) {
      clear_output();
      if (data.account_count == 0) {
        out("No account exist\n"); continue_to(STATE_CONTINUE_MANAGER, "Press Enter to return to the manager menu...");
      } else { out("Enter account number to search: "); state = STATE_SEARCH_ACCOUNT; }
    } else if (value == 4) {
      clear_output();
      if (data.account_count == 0) {
        out("No accounts exist\n"); continue_to(STATE_CONTINUE_MANAGER, "Press Enter to return to the manager menu...");
      } else { out("Enter account number to modify: "); state = STATE_STATUS_ACCOUNT; }
    } else if (value == 5) {
      clear_output(); out("======= APPROVE PENDING ACCOUNTS =======\n"); approval_index = 0; show_next_pending();
    } else if (value == 6) {
      clear_output();
      if (data.account_count == 0) {
        out("No account exists in system.\n"); continue_to(STATE_CONTINUE_MANAGER, "Press Enter to return to the manager menu...");
      } else {
        out("======= SORT OPTIONS ========\n");
        out("1. Sort by Account Number (Ascending)\n2. Sort by Account Number (Descending)\n");
        out("3. Sort by Balance (Ascending)\n4. Sort by Balance (Descending)\nChoose option: ");
        state = STATE_SORT_CHOICE;
      }
    } else if (value == 7) {
      clear_output(); print_manager_summary();
      continue_to(STATE_CONTINUE_MANAGER, "Press Enter to continue...");
    } else if (value == 0) {
      out("Logging out.\n"); continue_to(STATE_CONTINUE_MAIN, "Press Enter to return to the main menu...");
    } else out("Invalid option.\nEnter choice: ");
    return;
  }

  if (state == STATE_OPEN_NAME) {
    copy_text(pending_name, input_buffer, 30);
    if (str_len(pending_name) == 0) {
      out("Name cannot be empty.\nEnter account holder name: "); return;
    }
    out("Enter new account number: "); state = STATE_OPEN_ACCOUNT_NUMBER; return;
  }

  if (state == STATE_OPEN_ACCOUNT_NUMBER) {
    value = parse_int(input_buffer, &ok);
    if (!ok || value <= 0) { out("Invalid account number.\nEnter new account number: "); return; }
    if (find_account(value) != -1) {
      out("Account number already exists!\n");
      continue_to(STATE_CONTINUE_MANAGER, "Press Enter to return to the manager menu..."); return;
    }
    pending_account_number = value;
    out("Set 4-digit PIN: "); state = STATE_OPEN_PIN; return;
  }

  if (state == STATE_OPEN_PIN) {
    value = parse_int(input_buffer, &ok);
    if (!ok || value < 1000 || value > 9999) {
      out("PIN must be 4 digits\n");
      continue_to(STATE_CONTINUE_MANAGER, "Press Enter to return to the manager menu..."); return;
    }
    pending_new_pin = value;
    out("Enter initial deposit amount: "); state = STATE_OPEN_BALANCE; return;
  }

  if (state == STATE_OPEN_BALANCE) {
    value = parse_int(input_buffer, &ok);
    if (!ok) value = 0;
    if (value < 0) value = 0;
    int idx = data.account_count++;
    Account* a = &data.accounts[idx];
    zero_bytes(a, (int)sizeof(Account));
    a->number = pending_account_number;
    a->pin = pending_new_pin;
    pin_scramble(a->pin, a->pin_scrambled);
    a->balance = value;
    a->status = 'P';
    a->failed_attempts = 0;
    copy_text(a->name, pending_name, 30);
    rebuild_files(); out("Account created successfully!\n");
    continue_to(STATE_CONTINUE_MANAGER, "Press Enter to return to the manager menu..."); return;
  }

  if (state == STATE_SEARCH_ACCOUNT) {
    value = parse_int(input_buffer, &ok);
    int idx = ok ? find_account(value) : -1;
    if (idx == -1) out("Account not found\n");
    else {
      Account* a = &data.accounts[idx];
      out("======= ACCOUNT DETAILS =======\n");
      out("Name: "); out(a->name); out("\n");
      out("Account Number: "); out_int(a->number); out("\n");
      out("PIN: "); out_int(a->pin); out("\n");
      out("Balance: "); out_int(a->balance); out("\n");
      out("Status: "); out(status_name(a->status)); out("\n");
      out("Failed Attempts: "); out_int(a->failed_attempts); out("\n");
      out("===============================\n");
    }
    continue_to(STATE_CONTINUE_MANAGER, "Press Enter to return to the manager menu..."); return;
  }

  if (state == STATE_STATUS_ACCOUNT) {
    value = parse_int(input_buffer, &ok);
    pending_destination = ok ? find_account(value) : -1;
    if (pending_destination == -1) {
      out("Account not found\n"); continue_to(STATE_CONTINUE_MANAGER, "Press Enter to return to the manager menu...");
    } else {
      out("Current Status: "); out(status_name(data.accounts[pending_destination].status)); out("\n");
      out("Choose new status (Uppercase):\nA - Activate\nD - Deactivate\nC - Close\nL - Lock\nU - Unlock\n");
      out("Enter choice: "); state = STATE_STATUS_CHOICE;
    }
    return;
  }

  if (state == STATE_STATUS_CHOICE) {
    char choice = input_buffer[0];
    if (choice >= 'a' && choice <= 'z') choice = (char)(choice - 'a' + 'A');
    Account* a = &data.accounts[pending_destination];
    if (choice == 'A') { a->status = 'A'; a->failed_attempts = 0; out("Account Activated and failed attempts cleared.\n"); }
    else if (choice == 'D' || choice == 'C' || choice == 'L') { a->status = choice; out("Status Updated successfully.\n"); }
    else if (choice == 'U') { a->status = 'A'; a->failed_attempts = 0; out("Account unlocked and activated\n"); }
    else out("Invalid status option.\n");
    rebuild_files(); continue_to(STATE_CONTINUE_MANAGER, "Press Enter to return to the manager menu..."); return;
  }

  if (state == STATE_APPROVE_ACCOUNT) {
    char choice = input_buffer[0];
    if (choice == 'Y' || choice == 'y') {
      data.accounts[approval_index].status = 'A'; data.accounts[approval_index].failed_attempts = 0;
      out("Account Approved and Activated!\n");
    } else out("Account left as pending\n");
    ++approval_index; rebuild_files(); show_next_pending(); return;
  }

  if (state == STATE_SORT_CHOICE) {
    value = parse_int(input_buffer, &ok);
    if (!ok || value < 1 || value > 4) out("Invalid sort option.\n");
    else print_sorted_accounts(value);
    continue_to(STATE_CONTINUE_MANAGER, "Press Enter to return to the manager menu..."); return;
  }
}

}
