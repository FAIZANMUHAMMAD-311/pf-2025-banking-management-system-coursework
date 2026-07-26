#include<iostream>
#include<iomanip>
#include<fstream>
#include<cstdlib>
#include<conio.h>

using namespace std;

const int total_accounts = 5;
int account_count = 0;

int acc_num[total_accounts] ;
int acc_pin_scrambled[total_accounts][4];
int acc_pin[total_accounts];
int acc_balances[total_accounts];
char acc_status[total_accounts];
int failedAttempts[total_accounts];
char acc_name[total_accounts][30];

const int max_txn = 500;
int txn_type[max_txn];
int txn_amount[max_txn];
int txn_balance_after[max_txn];
int txn_other_acc[max_txn];
int txn_acc[max_txn];

int total_txns = 0;

int manager_password = -1;

long long next_transaction_id = 1;


//bonus task

void pin_scramble(int pin, int out[4]) {
	out[0] = ((pin / 1000) % 10) ^ 7;
	out[1] = ((pin / 100) % 10) ^ 7;
	out[2] = ((pin / 10) % 10) ^ 7;
	out[3] = (pin % 10) ^ 7;
}

int pin_descramble(int in[4]) {
	int d0 = in[0] ^ 7;
	int d1 = in[1] ^ 7;
	int d2 = in[2] ^ 7;
	int d3 = in[3] ^ 7;

	return (d0 * 1000) + (d1 * 100) + (d2 * 10) + d3;
}

void save_transaction(long long id, int type, int srcAcc, int dstAcc, int amount, int final_balance) {
	std::ofstream fout("transactions.txt", std::ios::app);

	if (!fout.is_open()) {
		std::cout << "Error: Could not open transactions.txt" << std::endl;
		return;
	}
	fout << setfill('0') << setw(6) << id << " | ";
	fout << right << setw(2) << type << " | ";
	fout << right << setw(6) << srcAcc << " | ";
	fout << right << setw(6) << dstAcc << " | ";
	fout << right << setw(8) << amount << endl;

	fout.close();
}

void record_transaction(long long txn_id, int acc_idx, int acc_type, int amount, int other_acc) {
	if (total_txns >= max_txn) {
		total_txns = 0;
	}

	txn_type[total_txns] = acc_type;
	txn_amount[total_txns] = amount;
	txn_balance_after[total_txns] = acc_balances[acc_idx];
	txn_other_acc[total_txns] = other_acc;
	txn_acc[total_txns] = acc_idx;

	total_txns++;

	save_transaction(txn_id, acc_type, acc_num[acc_idx], other_acc, amount, acc_balances[acc_idx]);



}

int findaccount(int entered_acc) {
	for (int i = 0; i < account_count; i++) {
		if (acc_num[i] == entered_acc) {
			return i;
		}
	}
	return -1;
}

void load_txns() {
	std::ifstream fin("transactions.txt");
	long long last_id = 0;
	total_txns = 0;

	if (!fin.is_open()) {
		cout << "Transactions.txt not found, starting with id 1." << endl;
		next_transaction_id = 1;
		return;
	}

	long long temp_id;
	int temp_type, temp_src, temp_dst, temp_amount, temp_balance_after;
	char pipe;
	char trash_pipe1, trash_pipe2, trash_pipe3, trash_pipe4, trash_pipe5;

	while (fin >> temp_id >> trash_pipe1 >> temp_type >> trash_pipe2 >> temp_src >> trash_pipe3 >> temp_dst >> trash_pipe4 >> temp_amount >> trash_pipe5 >> temp_balance_after) {

		if (total_txns >= max_txn) {
			break;
		}

		int acc_idx = findaccount(temp_src);

		if (acc_idx != -1) {
			txn_type[total_txns] = temp_type;
			txn_amount[total_txns] = temp_amount;
			txn_balance_after[total_txns] = temp_balance_after;

			txn_other_acc[total_txns] = (temp_type == 3 || temp_type == 4) ? temp_dst : -1;
			txn_acc[total_txns] = acc_idx;

			total_txns++;
		}

		last_id = temp_id;
	}

	fin.close();

	next_transaction_id = last_id + 1;
}

void mini_statement(int idx) {
	int k;
	cout << "How many recent transactions do you wanna see? ";
	cin >> k;

	if (k <= 0) {
		cout << "Invalid number!" << endl;
		return;
	}

	cout << "\n----------------------- MINI STATEMENT -----------------------" << endl;
	cout << left << setw(25) << "TYPE" << right << setw(15) << "AMOUNT" << right << setw(20) << "BALANCE AFTER" << endl;
	cout << "\n--------------------------------------------------------------" << endl;

	int count = 0;
	for (int i = total_txns - 1; i >= 0 && count < k; i--) {
		if (txn_acc[i] == idx) {
			cout << left << setw(25);

			if (txn_type[i] == 1) {
				cout << "Deposit";
			}
			else if (txn_type[i] == 2) {
				cout << "Withdraw";
			}
			else if (txn_type[i] == 3) {
				cout << "Transfer out to "<<txn_other_acc[i];
			}
			else if (txn_type[i] == 4) {
				cout << "Transfer in from " << txn_other_acc[i];
			}
			else {
				cout << "Unknown Transaction";
			}

			cout << right << setw(15) << txn_amount[i];
			cout << right << setw(20) << txn_balance_after[i]<<endl;

			count++;
		}

	}
	if (count == 0) {
		cout << "No recent transactions found!" << endl;
	}

	cout << "--------------------------------------------------------------" << endl;
}

void save_acc() {
	ofstream fout("account.txt");
	fout << account_count << endl;

	for (int i = 0; i < account_count; i++) {
		fout << acc_num[i] << " " << acc_balances[i] << " " << acc_status[i] << " " << failedAttempts[i] << " " << acc_name[i] << endl;


		for (int k = 0; k < 4; k++) {
			fout << acc_pin_scrambled[i][k] << " ";
		}

		fout << endl;
	}

	fout.close();
}

void load_acc() {
	ifstream fin("account.txt");

	if (!fin) {
		ofstream fout("account.txt");
		fout << 0 << endl;
		fout.close();

		account_count = 0;
		cout << "account.txt not found, created empty file...";
		return;
	}

	fin >> account_count;

	if (account_count<0 || account_count> total_accounts) {
		cout << "Error in file! " << endl;
		account_count = 0;
		fin.close();
		return;
	}

	for (int i = 0; i < account_count; i++) {
		fin >> acc_num[i] >> acc_balances[i] >> acc_status[i] >> failedAttempts[i];
		fin.ignore();
		fin. getline(acc_name[i], 30);

		for (int k = 0; k < 4; k++) {
			fin >> acc_pin_scrambled[i][k];
		}

		acc_pin[i] = pin_descramble(acc_pin_scrambled[i]);
	}

	fin.close();
}


void first_page() {
	cout << "========================================" << endl;
	cout << "  Welcome to the Banking Management System" << endl;
	cout << "     ---------------------------   " << endl;
	cout << "========================================" << endl;
	cout << endl;
	cout << endl;
}


int display_menu() {
	system("cls");
	int choice;
	cout << "<><><><><><> CUSTOMER MENU <><><><><><>" << endl;
	cout << "1. Display Balance" << endl;
	cout << "2. Deposit" << endl;
	cout << "3. Withdraw" << endl;
	cout << "4. Transfer Funds" << endl;
	cout << "5. Change Pin" << endl;
	cout << "6. Mini statement" << endl;
	cout << "0.Logout" << endl;
	cout << "<><><><><><><><><><><><><><><><><><><><>" << endl<<endl;
	cout << "Enter choice: ";
	cin >> choice;
	return choice;

}


int getmaskedpin() {
	char ch;
	int pin = 0;

	for (int i = 0; i < 4; i++) {
		ch = _getch();
		if (ch >= '0' && ch <= '9') {
			cout << "*";
			pin = pin * 10 + (ch - '0');
		}
		else {
			i--;
		}
	}
	cout << endl;
	return pin;
}



void display_balance(int idx) {
	cout << "________________________________" << endl;
	cout << "your current balance is: $" << acc_balances[idx] << endl;
	cout << "________________________________" << endl << endl << endl;
}

void do_deposit(int idx) {

	int amount;
	cout << "Enter amount to deposit: ";
	cin >> amount;

	if (amount > 0) {
		acc_balances[idx] = acc_balances[idx] + amount;
		long long id = next_transaction_id++;
		record_transaction(id,idx, 1, amount, -1);
		save_acc();
		cout << "Deposit successful!" << endl << endl << endl;
	}
	else {
		cout << "Invalid or insufficient fund!" << endl << endl << endl;
	}
	
}

void do_withdraw(int idx) {
	int amount;
	cout << "Enter withdraw amount: ";
	cin >> amount;

	if (amount > 0 && amount <= acc_balances[idx]) {
		acc_balances[idx] = acc_balances[idx] - amount;
		long long id = next_transaction_id++;
		record_transaction(id,idx, 2, amount, -1);
		save_acc();
		cout << "Withdraw successful!" << endl << endl << endl;
	}
	else {
		cout << "Invalid or insufficient funds!" << endl << endl << endl;
	}

}

void do_tranfer(int idx) {
	int receiver_acc, receiver_idx, amount;

	cout << "Enter destination account number: ";
	cin >> receiver_acc;

	receiver_idx = findaccount(receiver_acc);

	if (receiver_idx == -1) {
		cout << "Destination account not found!" << endl << endl << endl;
	}
	else if (acc_status[receiver_idx] != 'A') {
		cout << "Destination account is not actice!" << endl << endl << endl;
	}
	else {
		cout << "enter amount to transfer: ";
		cin >> amount;

		if (amount > 0 && amount <= acc_balances[idx]) {
			acc_balances[idx] = acc_balances[idx] - amount;
			acc_balances[receiver_idx] = acc_balances[receiver_idx] + amount;

			long long id = next_transaction_id++;

			record_transaction(id,idx, 3, amount, receiver_acc);
			record_transaction(id,receiver_idx, 4, amount, acc_num[idx]);
			save_acc();

			cout << "Transfer successful!" << endl;
			cout << "Sent " << amount << " to account " << receiver_acc << endl << endl << endl;
		}
		else {
			cout << "Invalid or insufiicient funds!" << endl << endl << endl;
		}
	}

}

bool login_user(int& current_idx) {
	system("cls");

	if (account_count == 0) {
		cout << "No accounts exist. Ask manager to open an account first.\n";
		cout << "Press any key to return to the main menu...";
		_getch();
		
		return false;
	}

	int entered_account;
	cout << "Enter Account Number: ";
	cin >> entered_account;

	current_idx = findaccount(entered_account);

	if (current_idx == -1) {
		cout << "Error: Account does not exist!\n";
		cout << "Press any key to return to the main menu...";
		_getch();
		return false;
	}

	
	char status = acc_status[current_idx];

	if (status == 'C') {
		cout << "Login failed: This account is CLOSED.\n";
		cout << "Press any key to return to the main menu...";
		_getch();
		return false;
	}
	if (status == 'D') {
		cout << "Login failed: This account is DEACTIVATED.\n";
		cout << "Press any key to return to the main menu...";
		_getch();
		return false;
	}
	if (status == 'L') {
		cout << "Login failed: This account is LOCKED.\n";
		cout << "Press any key to return to the main menu...";
		_getch();
		return false;
	}
	

	
	while (failedAttempts[current_idx] < 3) {
		cout << "Enter 4-digit PIN: ";
		int entered_pin = getmaskedpin();

		if (entered_pin == acc_pin[current_idx]) {
			cout << "Login successful!\n\n";
			failedAttempts[current_idx] = 0;   
			save_acc();
			return true;
		}

		
		failedAttempts[current_idx]++;
		save_acc();

		int attempts_left = 3 - failedAttempts[current_idx];

		if (attempts_left > 0) {
			cout << "Wrong PIN! (" << attempts_left << " attempts left)\n";
		}
	}

	
	acc_status[current_idx] = 'L';
	save_acc();

	cout << "Account LOCKED after 3 failed attempts.\n";
	cout << "Press any key to return to the main menu...";
	_getch();
	return false;
}


void pin_change(int idx) {
	int current_pin, new_pin, confirm_pin;

	cout << "Enter current pin: ";
	current_pin = getmaskedpin();

	if (current_pin != acc_pin[idx]) {
		cout << "Incorrect pin entered;"<<endl;
		return;
	}

	cout << "Enter new 4-digit pin:";
	new_pin = getmaskedpin();

	if (new_pin < 1000 || new_pin>9999) {
		cout << "Pin must exactly 4 digit!" << endl;
	}

	if (new_pin == acc_pin[idx]) {
		cout << "New pin cannot be same as old pin" << endl;
	}

	cout << "Confirm pin: ";
	confirm_pin = getmaskedpin();

	if (confirm_pin != new_pin) {
		cout << "Pin confirmation failed!" << endl;
	}

	pin_scramble(new_pin, acc_pin_scrambled[idx]);
	acc_pin[idx] = new_pin;
	save_acc();
	cout << "Pin changed successfull" << endl;
}

//manager functions


void load_manager_pass() {
	ifstream fin("admins.txt");

	if (!fin) {
		manager_password = -1;
		return;
	}
	fin >> manager_password;
	fin.close();
}

void save_manager_pass() {
	ofstream fout("admins.txt");
	fout << manager_password;
	fout.close();
}

bool manager_login() {
	system("cls");
	cout << "========== MANAGER LOGIN ==========" << endl;
	int pass=0;
	if (manager_password == -1) {
		cout << "No admin password set. Create a new 4 digit password: ";
		pass = getmaskedpin();


		if (pass < 1000 || pass > 9999) {
			cout << "Password must be 4 digits." << endl;
			return false;
		}

		manager_password = pass;
		save_manager_pass();
		cout << "Manager password set successfully." << endl;
		return true;
	}

	cout << "Enter manager passsword: ";
	int entered = getmaskedpin();

	if (entered == manager_password) {
		cout << "Manager login successful" << endl;
		return true;
	}
	else {
		cout << "Invalid password" << endl;
		cout << "Press any key to return to the main menu...";
		_getch();
		return false;
	}
}

int manager_menu() {
	system("cls");
	int choice;

	cout << "========= MANAGER MENU ========= " << endl;
	cout << "1. Open New Account" << endl;
	cout << "2. View All Account" << endl;
	cout << "3. Search Account" << endl;
	cout << "4. Modify Account Status" << endl;
	cout << "5. Approve Pending Accounts" << endl;
	cout << "6. View Accounts (Sorted)" << endl;
	cout << "7. Manager summary" << endl;
	cout << "0. logout" << endl;

	cout << "Enter choice: ";
	cin >> choice;

	return choice;
}

void open_acc() {
	system("cls");
	if (account_count >= total_accounts) {
		cout << "Limit has reached cannot open new accounts (meow meow)." << endl;
		return;
	}

	cout << "===== OPEN NEW ACCOUNT =====" << endl;

	cout << "Enter account holder name: ";
	cin.ignore();
	cin.getline(acc_name[account_count], 30);

	int new_acc_num;
	cout << "Enter new account number: ";
	cin >> new_acc_num;

	for (int i = 0; i < account_count; i++) {
		if (acc_num[i] == new_acc_num) {
			cout << "Account number already exists!" << endl;
			return;
		}
	}

	


	int new_pin;
	cout << "set 4-digit PIN:";
	new_pin = getmaskedpin();

	if (new_pin < 1000 || new_pin> 9999) {
		cout << "PIN must be 4 digits" << endl;
		return;
	}

	int balance;
	cout << "Enter initial desposit amount: ";
	cin >> balance;

	if (balance < 0) {
		balance = 0;
	}

	acc_num[account_count] = new_acc_num;
	acc_pin[account_count] = new_pin;
	pin_scramble(new_pin, acc_pin_scrambled[account_count]);
	acc_balances[account_count] = balance;
	acc_status[account_count] = 'P';
	failedAttempts[account_count] = 0;

	account_count++;
	save_acc();

	cout << "Account created successfully!" << endl;
}

void approve_accounts() {
	system("cls");
	bool found = false;

	cout << "======= APPROVE PENDING ACCOUNTS =======" << endl;
	for (int i = 0; i < account_count; i++) {
		if (acc_status[i] == 'P') {
			found = true;
			cout << "Account Number: " << acc_num[i]<<endl;
			cout << "Initial Balance: " << acc_balances[i]<<endl;
			cout << "Approve this account? (Y/N): ";

			char ch;
			cin >> ch;

			if (ch == 'Y' || ch == 'y') {
				acc_status[i] = 'A';
				failedAttempts[i] = 0;
				cout << "Account Approved & Activated!"<<endl;
			}
			else {
				cout << "Account left as pending" << endl;
			}
		}
	}

	if (!found) {
		cout << "No pending accounts found"<<endl;

		cout << "Press Enter to continue.....";
		_getch();
	}

	save_acc();
}

void search_acc() {
	system("cls");
	if (account_count == 0) {
		cout << "No account exist" << endl;
		return;
	}

	int acc;
	cout << "Enter account number to search: ";
	cin >> acc;

	int idx = findaccount(acc);

	if (idx == -1) {
		cout << "Account not found " << endl;
		return;
	}

	cout << "======= ACCOUNT DETAILS ======="<<endl;
	cout << "Name: " << acc_num[idx] << endl;
	cout << "Account Number: " << acc_num[idx] << endl;
	cout << "PIN: " << acc_pin[idx] << endl;
	cout << "Balance: " << acc_balances[idx] << endl;
	cout << "Status: " << acc_status[idx] << endl;
	cout << "Failed Attempts: " << failedAttempts[idx] << endl;
	cout << "==============================="<<endl;
		
}

void view_acc() {
	system("cls");
	if (account_count == 0) {
		cout << "No accounts exist in system." << endl;
		return;
	}

	cout << "=========== ALL ACCOUNTS ===========" << endl;
	cout << left << setw(20) << "Name" << setw(12) << "Account" << setw(8) << "PIN" << setw(12) << "Balance" << setw(10) << "Status" << setw(15) << "Failed Attempts" << endl;
	cout << "------------------------------------" << endl;

	for (int i = 0; i < account_count; i++) {
	cout << left << setw(20) << acc_name[i] << setw(12) << acc_num[i] << setw(8) << acc_pin[i] << setw(12) << acc_balances[i] << setw(10) << acc_status[i] << setw(15) << failedAttempts[i] << endl;
	}
	cout << "------------------------------------" << endl;
}

void change_acc_status() {
	system("cls");
	if (account_count == 0) {
		cout << "No accounts exist" << endl;
		return;
	}

	int acc;
	cout << "Enter account number to modify: ";
	cin >> acc;

	int idx = findaccount(acc);

	if (idx == -1) {
		cout << "account not found" << endl;
		return;
	}

	cout << "Current Status: " << acc_status[idx] << endl;
	cout << "Choose new status (Uppercase): "<<endl;
	cout << "A - Activate" << endl;
	cout << "D - Deactivate" << endl;
	cout << "C - Close" << endl;
	cout << "L - Lock" << endl;
	cout << "U - Unlock" << endl;

	char choice;
	cin >> choice;
	
	if (choice == 'A') {
		acc_status[idx] = 'A';
		failedAttempts[idx] = 0;
		cout << "Account Activated and failed attempts cleared." << endl;
	}
	else if (choice == 'D' || choice == 'C' || choice == 'L') {
		acc_status[idx] = choice;
		cout << "Status Updated successfully." << endl;
	}
	else if (choice == 'U') {
		acc_status[idx] = 'A';
		failedAttempts[idx] = 0;
		cout << "Account unlocked and activated" << endl;
	}
	else {
		cout << "Invalid status option." << endl;
		return;
	}

	save_acc();
}


void acc_sorted() {
	system("cls");
	if (account_count == 0) {
		cout << "No account exists in system." << endl;
		return;
	}

	int arr_acc[total_accounts];
	int arr_pin[total_accounts];
	int arr_bal[total_accounts];
	char arr_status[total_accounts];
	int arr_failed[total_accounts];

	for (int i = 0; i < account_count; i++) {
		arr_acc[i] = acc_num[i];
		arr_pin[i] = acc_pin[i];
		arr_bal[i] = acc_balances[i];
		arr_status[i] = acc_status[i];
		arr_failed[i] = failedAttempts[i];
	}

	cout << "======= SORT OPTIONS ========" << endl;
	cout << "1. Sort by Account Number (Ascending)"<<endl;
	cout << "2. Sort by Account Number (Descending)"<<endl;
	cout << "3. Sort by Balance (Ascending)"<<endl;
	cout << "4. Sort by Balance (Descending)"<<endl;
	cout << "Choose option: ";

	int choice;
	cin >> choice;

	for (int i = 0; i < account_count - 1; i++) {
		for (int j = i + 1; j < account_count; j++) {
			bool swap_flag = false;

			if (choice == 1 && arr_acc[i] > arr_acc[j]) {
				swap_flag = true;
			}
			else if (choice == 2 && arr_acc[i] < arr_acc[j]) {
				swap_flag = true;
			}
			else if (choice == 3 && arr_bal[i] > arr_bal[j]) {
				swap_flag = true;
			}
			else if (choice == 4 && arr_bal[i] < arr_bal[j]) {
				swap_flag = true;
			}

			if (swap_flag) {
				int temp;

				temp = arr_acc[i];
				arr_acc[i] = arr_acc[j];
				arr_acc[j] = temp;

				temp = arr_pin[i];
				arr_pin[i] = arr_pin[j];
				arr_pin[j] = temp;

				temp = arr_bal[i];
				arr_bal[i] = arr_bal[j];
				arr_bal[j] = temp;

				char ctemp = arr_status[i];
				arr_status[i] = arr_status[j];
				arr_status[j] = ctemp;

				temp = arr_failed[i];
				arr_failed[i] = arr_failed[j];
				arr_failed[j] = temp;
			}
		}
	}
	
	cout << "=========== SORTED ACCOUNTS ==========="<<endl<<endl;
	cout << left << setw(12) << "Account" << setw(8) << "PIN"
		<< setw(12) << "Balance" << setw(10) << "Status"
		<< setw(15) << "Failed Attempts" << endl;

	cout << "---------------------------------------"<<endl<<endl;
	for (int i = 0; i < account_count; i++) {
		cout << left << setw(12) << arr_acc[i]
			<< setw(8) << arr_pin[i]
			<< setw(12) << arr_bal[i]
			<< setw(10) << arr_status[i]
			<< setw(15) << arr_failed[i]
			<< endl;
	}
	cout << "---------------------------------------\n"<<endl<<endl;

	cout << "Press any key to return to the manager menu...";
	_getch();

}

void manager_summary() {
	system("cls");
	cout << "=========== MANAGER SUMMARY REPORT ============";

	int total_active = 0;
	int total_deactive = 0;
	int total_closed = 0;
	int total_locked = 0;
	int total_pending = 0;
	long long total_money = 0;

	if (account_count == 0) {
		cout << "No account exist in system." << endl;
		return;
	}

	int highest_idx = 0;
	int lowest_idx = 0;

	for (int i = 0; i < account_count; i++) {
		if (acc_status[i] == 'A') {
			total_active++;
		}
		else if (acc_status[i] == 'D') {
			total_deactive++;
		}
		else if (acc_status[i] == 'C') {
			total_closed++;
		}
		else if (acc_status[i] == 'L') {
			total_locked++;
		}
		else if (acc_status[i] == 'P') {
			total_pending++;
		}

		total_money = total_money + acc_balances[i];

		if (acc_balances[i] > acc_balances[highest_idx]) {
			highest_idx = i;
		}

		if (acc_balances[i] < acc_balances[lowest_idx]) {
			lowest_idx = i;
		}
	}
	cout << endl;

	cout << "Total Accounts: " << account_count << endl;
	cout << "Active Accounts: " << total_active << endl;
	cout << "Deactivated Accounts: " << total_deactive << endl;
	cout << "Closed Accounts: " << total_closed << endl;
	cout << "Locked Accounts: " << total_locked << endl;
	cout << "Pending Approval: " << total_pending << endl;
	cout << endl;
	cout << "Total money in bank: " << total_money << endl;
	cout << endl;
	cout << "Highest balance account: " << acc_num[highest_idx] << " | Balance: "<<acc_balances[highest_idx]<< endl;
	cout << "Lowest balance account: " << acc_num[lowest_idx] << " | Balance: " << acc_balances[lowest_idx] << endl;
	cout << endl;
	cout << "Total Transactions Recorded: " << total_txns << endl;

	cout << "===============================================";

	cout << "Press any key to continue...";
	_getch();
}





void menu_customer(int idx, int choice) {

	if (acc_status[idx] == 'P' && choice != 1 && choice != 0) {
		cout << "============================================="<<endl;
		cout << "   Your account is PENDING approval."<<endl;
		cout << "   You can LOGIN but cannot perform actions."<<endl;
		cout << "   Please wait for Manager approval."<<endl;
		cout << "============================================="<<endl<<endl;

		cout << "Press any key to return to menu...";
		_getch();
		return;
	}

	switch (choice) {
	case 1:
		display_balance(idx);
		break;
	case 2:
		do_deposit(idx);
		break;
	case 3:
		do_withdraw(idx);
		break;
	case 4:
		do_tranfer(idx);
		break;
	case 5:
		pin_change(idx);
		break;
	case 6:
		mini_statement(idx);
		break;
	case 0:
		cout << "logging out. Thank you for using our ATM service." << endl;
		break;
	default:
		cout << "Invalid choice. Please try again." << endl;
		break;
	}

	if (choice != 0 && choice >= 1 && choice <= 6) {

		cout << "Press any key to return to the menu...";
		_getch();
	}
}

int main_menu() {
	while (true) {
		system("cls");
		cout << "<><><><><><><> MAIN MENU <><><><><><><>" << endl;
		cout << "1. Customer login" << endl;
		cout << "2. Manager login (admin)" << endl;
		cout << "0. Exit" << endl << endl << endl;
		cout << "Enter choice: ";

		int main_choice;
		cin >> main_choice;

		switch (main_choice) {
		case 1: {
			int current_idx = -1;
			if (login_user(current_idx)) {
				int choice;
				do {
					choice = display_menu();
					menu_customer(current_idx, choice);
				} while (choice != 0);
			}
			break;
			}
		case 2: 
			if (manager_login()) {
				int manager_choice;
				do {
					manager_choice = manager_menu();
					if (manager_choice == 1) {
						open_acc();
					}
					else if (manager_choice == 2) {
						view_acc();
					}
					else if (manager_choice == 3) {
						search_acc();
					}
					else if (manager_choice == 4) {
						change_acc_status();
					}
					else if (manager_choice == 5) {
						approve_accounts();
					}
					else if (manager_choice == 6) {
						acc_sorted();
					}
					else if (manager_choice == 7) {
						manager_summary();
					}
					if (manager_choice >= 1 && manager_choice <= 4) {
						cout << "Press any key to return to the manager menu...";
						_getch();
					}
				} while (manager_choice != 0);
			}
			break;
		case 0: 
			cout << "Exiting. Goodbye" << endl;
			return 0;
		default: 
			cout << "Invalid option. Try again" << endl;
			break;
		}
	

	}
	return 0;
}


int main() {
	load_acc();
	load_manager_pass();
	load_txns();

	first_page();

	cout << "Press any key to continue to the main menu.....";
	_getch();

	main_menu();

	return 0;
}
