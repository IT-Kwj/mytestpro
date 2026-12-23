#!/usr/bin/env node

import { webcrypto } from "node:crypto";
import { writeFile } from "node:fs/promises";

const { subtle } = webcrypto;
const pair = await subtle.generateKey(
  { name: "ECDSA", namedCurve: "P-256" },
  true,
  ["sign", "verify"],
);
const privateJwk = await subtle.exportKey("jwk", pair.privateKey);
const publicJwk = await subtle.exportKey("jwk", pair.publicKey);
const args = process.argv.slice(2);
const privateOut = args.includes("--private-out") ? args[args.indexOf("--private-out") + 1] : null;
const publicOut = args.includes("--public-out") ? args[args.indexOf("--public-out") + 1] : null;

if (privateOut) {
  await writeFile(privateOut, JSON.stringify(privateJwk) + "\n", { mode: 0o600 });
  console.log(`private JWK written to ${privateOut}`);
} else {
  console.log("SIGNING_PRIVATE_JWK (wrangler secret; never commit):");
  console.log(JSON.stringify(privateJwk));
}
if (publicOut) {
  await writeFile(publicOut, JSON.stringify(publicJwk) + "\n", { mode: 0o644 });
  console.log(`public JWK written to ${publicOut}`);
} else {
  console.log("\nPUBLIC JWK (compile into clients):");
  console.log(JSON.stringify(publicJwk));
}
