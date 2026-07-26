const STORAGE_KEY = "pf-2025-banking-management-system-coursework-state-v1";
const textDecoder = new TextDecoder("utf-8");
const textEncoder = new TextEncoder();

const elements = {
  terminal: document.querySelector("#terminal"),
  form: document.querySelector("#terminal-form"),
  input: document.querySelector("#terminal-input"),
  submit: document.querySelector("#submit-button"),
  accountFile: document.querySelector("#account-file"),
  transactionFile: document.querySelector("#transaction-file"),
  adminFile: document.querySelector("#admin-file"),
  programStatus: document.querySelector("#program-status"),
  restartButton: document.querySelector("#restart-button"),
  resetButton: document.querySelector("#reset-button"),
  clearButton: document.querySelector("#clear-button"),
  resetDialog: document.querySelector("#reset-dialog"),
  confirmReset: document.querySelector("#confirm-reset"),
};

let wasm;
let exports;
let memory;
let isSubmitting = false;
let lastSubmissionAt = 0;
let terminalOutputOffset = 0;
let previousProgramOutput = "";
let currentFiles = {
  account: "",
  transactions: "",
  admins: "",
};

function bytesToBase64(bytes) {
  let binary = "";
  const chunkSize = 0x8000;
  for (let i = 0; i < bytes.length; i += chunkSize) {
    binary += String.fromCharCode(...bytes.subarray(i, i + chunkSize));
  }
  return btoa(binary);
}

function base64ToBytes(base64) {
  const binary = atob(base64);
  const bytes = new Uint8Array(binary.length);
  for (let i = 0; i < binary.length; i += 1) bytes[i] = binary.charCodeAt(i);
  return bytes;
}

function readString(pointer, length) {
  if (!length) return "";
  return textDecoder.decode(new Uint8Array(memory.buffer, pointer, length));
}

function writeInput(value) {
  const encoded = textEncoder.encode(value);
  const capacity = exports.bank_input_capacity();
  const length = Math.min(encoded.length, capacity - 1);
  const pointer = exports.bank_input_ptr();
  const target = new Uint8Array(memory.buffer, pointer, capacity);
  target.fill(0);
  target.set(encoded.subarray(0, length));
  return length;
}

function savePersistentState() {
  const pointer = exports.bank_persistent_ptr();
  const size = exports.bank_persistent_size();
  const snapshot = new Uint8Array(memory.buffer, pointer, size).slice();
  localStorage.setItem(STORAGE_KEY, bytesToBase64(snapshot));
}

function loadPersistentState() {
  const saved = localStorage.getItem(STORAGE_KEY);
  if (!saved) return false;

  try {
    const bytes = base64ToBytes(saved);
    const size = exports.bank_persistent_size();
    if (bytes.length !== size) {
      localStorage.removeItem(STORAGE_KEY);
      return false;
    }
    const pointer = exports.bank_persistent_ptr();
    new Uint8Array(memory.buffer, pointer, size).set(bytes);
    return true;
  } catch (error) {
    console.warn("Stored banking state could not be restored.", error);
    localStorage.removeItem(STORAGE_KEY);
    return false;
  }
}

function renderFile(element, content, emptyMessage) {
  const shown = content.length ? content : emptyMessage;
  element.textContent = shown;
  element.classList.toggle("empty", !content.length);
  element.scrollTop = element.scrollHeight;
}

function render() {
  const output = readString(exports.bank_output_ptr(), exports.bank_output_length());
  const status = readString(exports.bank_status_ptr(), exports.bank_status_length());
  const account = readString(exports.bank_account_file_ptr(), exports.bank_account_file_length());
  const transactions = readString(
    exports.bank_transaction_file_ptr(),
    exports.bank_transaction_file_length(),
  );
  const admins = readString(exports.bank_admin_file_ptr(), exports.bank_admin_file_length());

  currentFiles = { account, transactions, admins };

  if (terminalOutputOffset && !output.startsWith(previousProgramOutput)) {
    terminalOutputOffset = 0;
  }
  elements.terminal.textContent = output.slice(terminalOutputOffset);
  previousProgramOutput = output;
  elements.programStatus.textContent = status || "C++ program ready";
  renderFile(elements.accountFile, account, "0\n\nNo accounts have been created yet.");
  renderFile(elements.transactionFile, transactions, "No transactions have been recorded yet.");
  renderFile(elements.adminFile, admins, "File not created yet. Set the manager password from the console.");

  const mode = exports.bank_input_mode();
  const disabled = mode === 3;
  elements.input.disabled = disabled;
  elements.submit.disabled = disabled;
  elements.input.type = mode === 1 ? "password" : "text";

  if (mode === 1) elements.input.placeholder = "Enter 4-digit PIN…";
  else if (mode === 2) elements.input.placeholder = "Press Enter to continue…";
  else if (mode === 3) elements.input.placeholder = "Program exited — restart to continue";
  else elements.input.placeholder = "Type input and press Enter…";

  elements.terminal.scrollTop = elements.terminal.scrollHeight;
  if (!disabled) elements.input.focus({ preventScroll: true });
}

function submitInput(event) {
  event.preventDefault();
  if (!exports || isSubmitting) return;
  const now = performance.now();
  if (now - lastSubmissionAt < 100) return;
  const mode = exports.bank_input_mode();
  const value = mode === 2 ? "" : elements.input.value;
  if (mode !== 2 && value.trim().length === 0) return;

  lastSubmissionAt = now;
  isSubmitting = true;
  elements.submit.disabled = true;
  try {
    const length = writeInput(value);
    exports.bank_submit(length);
    savePersistentState();
    elements.input.value = "";
    render();
  } finally {
    isSubmitting = false;
  }
}

function restartProgram() {
  loadPersistentState();
  exports.bank_initialize();
  render();
}

function clearConsole() {
  terminalOutputOffset = previousProgramOutput.length;
  elements.terminal.textContent = "";
  elements.input.focus({ preventScroll: true });
}

function resetAllData() {
  localStorage.removeItem(STORAGE_KEY);
  exports.bank_reset_all();
  savePersistentState();
  elements.resetDialog.close();
  render();
}

function downloadTextFile(name, content) {
  const blob = new Blob([content], { type: "text/plain;charset=utf-8" });
  const url = URL.createObjectURL(blob);
  const anchor = document.createElement("a");
  anchor.href = url;
  anchor.download = name;
  document.body.append(anchor);
  anchor.click();
  anchor.remove();
  window.setTimeout(() => URL.revokeObjectURL(url), 0);
}

async function start() {
  try {
    const response = await fetch("./banking.wasm");
    if (!response.ok) throw new Error(`Unable to load banking.wasm (${response.status})`);
    const module = await WebAssembly.instantiateStreaming(response, {});
    wasm = module.instance;
    exports = wasm.exports;
    memory = exports.memory;

    loadPersistentState();
    exports.bank_initialize();
    savePersistentState();

    render();
  } catch (error) {
    console.error(error);
    elements.programStatus.textContent = "Runtime failed to load";
    elements.terminal.textContent =
      "The C++ WebAssembly runtime could not be loaded. Serve this folder through a local web server instead of opening index.html directly.\n\n" +
      String(error);
    elements.input.disabled = true;
    elements.submit.disabled = true;
  }
}

elements.form.addEventListener("submit", submitInput);
elements.restartButton.addEventListener("click", restartProgram);
elements.resetButton.addEventListener("click", () => elements.resetDialog.showModal());
elements.clearButton.addEventListener("click", clearConsole);
elements.terminal.addEventListener("click", () => {
  if (!elements.input.disabled) elements.input.focus({ preventScroll: true });
});
elements.confirmReset.addEventListener("click", (event) => {
  event.preventDefault();
  resetAllData();
});

document.querySelectorAll("[data-file]").forEach((button) => {
  button.addEventListener("click", () => {
    const key = button.dataset.file;
    const names = {
      account: "account.txt",
      transactions: "transactions.txt",
      admins: "admins.txt",
    };
    downloadTextFile(names[key], currentFiles[key]);
  });
});

start();
