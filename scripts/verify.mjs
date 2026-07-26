import { readFile, readdir, stat } from "node:fs/promises";
import path from "node:path";
import { fileURLToPath } from "node:url";

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..");
const canonicalName = "pf-2025-banking-management-system-coursework";
const forbiddenText = ["BSCS", "25040"].join("");
const required = [
  "package.json",
  "README.md",
  "public/index.html",
  "public/styles.css",
  "public/app.js",
  "public/banking.wasm",
  "public/source/project01.cpp",
  "src/banking_wasm.cpp",
  "source/original/project01.cpp",
  "scripts/smoke-test.mjs",
  "vercel.json",
];

for (const relative of required) {
  const info = await stat(path.join(root, relative));
  if (!info.isFile() || info.size === 0) throw new Error(`Missing or empty: ${relative}`);
}

const wasm = await readFile(path.join(root, "public/banking.wasm"));
if (wasm[0] !== 0x00 || wasm[1] !== 0x61 || wasm[2] !== 0x73 || wasm[3] !== 0x6d) {
  throw new Error("public/banking.wasm does not have a valid WebAssembly header.");
}

const { instance } = await WebAssembly.instantiate(wasm, {});
for (const name of [
  "bank_initialize",
  "bank_submit",
  "bank_input_ptr",
  "bank_output_ptr",
  "bank_persistent_ptr",
  "bank_account_file_ptr",
  "bank_transaction_file_ptr",
  "bank_admin_file_ptr",
]) {
  if (typeof instance.exports[name] !== "function") throw new Error(`Missing WASM export: ${name}`);
}

const packageJson = JSON.parse(await readFile(path.join(root, "package.json"), "utf8"));
if (packageJson.name !== canonicalName) throw new Error("package.json has the wrong package name");

const readme = await readFile(path.join(root, "README.md"), "utf8");
if (!readme.includes(canonicalName)) throw new Error("README.md is missing the canonical repository name");

const html = await readFile(path.join(root, "public/index.html"), "utf8");
for (const token of [
  "Banking Management System",
  "C++ Programming Fundamentals coursework running in the browser.",
  "account.txt",
  "transactions.txt",
  "admins.txt",
  "Clear Console",
  "Restart Program",
  "Reset Saved Data",
  "Download Source",
]) {
  if (!html.includes(token)) throw new Error(`index.html missing ${token}`);
}

async function findForbidden(directory) {
  const matches = [];
  for (const entry of await readdir(directory, { withFileTypes: true })) {
    if (entry.name === "node_modules" || entry.name === "dist" || entry.name === ".git") continue;
    const fullPath = path.join(directory, entry.name);
    if (entry.isDirectory()) {
      matches.push(...(await findForbidden(fullPath)));
    } else {
      const content = await readFile(fullPath);
      if (content.includes(Buffer.from(forbiddenText))) {
        matches.push(path.relative(root, fullPath));
      }
    }
  }
  return matches;
}

const forbiddenMatches = await findForbidden(root);
if (forbiddenMatches.length) {
  throw new Error(`${forbiddenText} remains in: ${forbiddenMatches.join(", ")}`);
}

console.log("Repository structure, identity, UI, WebAssembly exports, and forbidden-text scan passed.");
