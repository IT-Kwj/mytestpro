import assert from "node:assert/strict";
import { readFile } from "node:fs/promises";
import { DatabaseSync } from "node:sqlite";
import test from "node:test";
import { webcrypto } from "node:crypto";

import worker from "../src/index.js";

const root = new URL("../", import.meta.url);
const schema = await readFile(new URL("schema.sql", root), "utf8");
const { subtle } = webcrypto;
const encoder = new TextEncoder();
const RELEASE_ID = "lan-test-release-v1";

class BoundStatement {
  constructor(statement, values) {
    this.statement = statement;
    this.values = values;
  }

  bind(...values) {
    return new BoundStatement(this.statement, values);
  }

  async first() {
    return this.statement.get(...this.values) ?? null;
  }

  async all() {
    return { results: this.statement.all(...this.values), success: true };
  }

  async run() {
    return { success: true, meta: this.statement.run(...this.values) };
  }
}

class TestD1 {
  constructor() {
    this.db = new DatabaseSync(":memory:");
    this.db.exec(schema);
  }

  prepare(sql) {
    return new BoundStatement(this.db.prepare(sql), []);
  }

  async batch(statements) {
    this.db.exec("BEGIN");
    try {
      const results = [];
      for (const statement of statements) results.push(await statement.run());
      this.db.exec("COMMIT");
      return results;
    } catch (error) {
      this.db.exec("ROLLBACK");
      throw error;
    }
  }
}

function base64url(bytes) {
  return Buffer.from(bytes).toString("base64url");
}

async function sha256Hex(value) {
  const bytes = typeof value === "string" ? encoder.encode(value) : value;
  return Buffer.from(await subtle.digest("SHA-256", bytes)).toString("hex");
}

async function sha256Bytes(value) {
  return new Uint8Array(await subtle.digest("SHA-256", encoder.encode(value)));
}

async function sign(privateKey, canonical) {
  const signature = await subtle.sign(
    { name: "ECDSA", hash: "SHA-256" },
    privateKey,
    encoder.encode(JSON.stringify(canonical)),
  );
  return base64url(new Uint8Array(signature));
}

async function call(env, path, body, headers = {}) {
  const response = await worker.fetch(new Request(`https://auth.example.com${path}`, {
    method: body ? "POST" : "GET",
    headers: { "content-type": "application/json", ...headers },
    body: body ? JSON.stringify(body) : undefined,
  }), env);
  const value = await response.json();
  return { response, value };
}

async function testEnv() {
  const db = new TestD1();
  const signing = await subtle.generateKey(
    { name: "ECDSA", namedCurve: "P-256" },
    true,
    ["sign", "verify"],
  );
  return {
    DB: db,
    SIGNING_PRIVATE_JWK: JSON.stringify(await subtle.exportKey("jwk", signing.privateKey)),
    SIGNING_KEY_ID: "test-key",
    ADMIN_API_TOKEN: "test-admin",
    REGISTRATION_DIFFICULTY: "4",
  };
}

async function testDevice(name = "Test Mac") {
  const key = await subtle.generateKey(
    { name: "ECDSA", namedCurve: "P-256" },
    true,
    ["sign", "verify"],
  );
  const publicJwk = await subtle.exportKey("jwk", key.publicKey);
  const publicKey = JSON.stringify({
    kty: "EC",
    crv: "P-256",
    x: publicJwk.x,
    y: publicJwk.y,
  });
  const hash = await sha256Hex(publicKey);
  return {
    privateKey: key.privateKey,
    publicJwk,
    publicKey,
    hash,
    id: `dev_${hash}`,
    name,
  };
}

function leadingZeroBits(bytes, difficulty) {
  let remaining = difficulty;
  for (const byte of bytes) {
    if (remaining <= 0) return true;
    if (byte === 0) {
      remaining -= 8;
      continue;
    }
    const zeros = Math.clz32(byte) - 24;
    return remaining <= zeros;
  }
  return remaining <= 0;
}

async function solveChallenge(nonce, hash, difficulty) {
  for (let solution = 0; solution < 10_000_000; solution++) {
    const value = String(solution);
    if (leadingZeroBits(await sha256Bytes(`${nonce}:${hash}:${value}`), difficulty)) {
      return value;
    }
  }
  throw new Error("test challenge was not solved");
}

async function registrationCanonical(device, releaseId, nonce, challenge, solution) {
  return {
    op: "device.register.v1",
    device_id: device.id,
    release_id: releaseId,
    timestamp: Math.floor(Date.now() / 1000),
    nonce,
    display_name: device.name,
    public_key_hash: device.hash,
    challenge,
    solution,
  };
}

async function registrationCall(env, device, nonce, challenge = "", solution = "") {
  const canonical = await registrationCanonical(
    device, RELEASE_ID, nonce, challenge, solution,
  );
  return call(env, "/v1/device/register", {
    ...canonical,
    signature: await sign(device.privateKey, canonical),
    public_key_jwk: device.publicJwk,
  });
}

async function registerDevice(env, device, nonce = "register-nonce-0001") {
  let result = await registrationCall(env, device, nonce);
  assert.equal(result.response.status, 400);
  assert.equal(result.value.error, "registration challenge required");

  result = await call(env, "/v1/device/challenge", {
    release_id: RELEASE_ID,
    public_key_hash: device.hash,
  });
  assert.equal(result.response.status, 200);
  const solution = await solveChallenge(
    result.value.nonce, device.hash, result.value.difficulty,
  );
  result = await registrationCall(
    env, device, `${nonce}-proof`, result.value.challenge, solution,
  );
  assert.equal(result.response.status, 200);
  assert.equal(result.value.device_id, device.id);
  return result;
}

function gameRequestCanonical(device, gameId, buildFamily, nonce) {
  return {
    op: "game.request.v1",
    device_id: device.id,
    release_id: RELEASE_ID,
    timestamp: Math.floor(Date.now() / 1000),
    nonce,
    game_id: gameId,
    build_family: buildFamily,
  };
}

async function gameRequest(env, device, gameId, buildFamily, nonce) {
  const canonical = gameRequestCanonical(device, gameId, buildFamily, nonce);
  return call(env, "/v1/game/request", {
    ...canonical,
    signature: await sign(device.privateKey, canonical),
  });
}

function gameStatusCanonical(device, gameId, nonce) {
  return {
    op: "game.status.v1",
    device_id: device.id,
    release_id: RELEASE_ID,
    timestamp: Math.floor(Date.now() / 1000),
    nonce,
    game_id: gameId,
  };
}

async function gameStatus(env, device, gameId, nonce) {
  const canonical = gameStatusCanonical(device, gameId, nonce);
  return call(env, "/v1/game/status", {
    ...canonical,
    signature: await sign(device.privateKey, canonical),
  });
}

function sessionCanonical(device, gameId, buildFamily, capabilities, nonce) {
  return {
    op: "session.start.v1",
    device_id: device.id,
    release_id: RELEASE_ID,
    timestamp: Math.floor(Date.now() / 1000),
    nonce,
    game_id: gameId,
    build_family: buildFamily,
    capabilities,
  };
}

async function startSession(env, device, gameId, buildFamily, nonce,
                            capabilities = ["direct-lan"]) {
  const canonical = sessionCanonical(
    device, gameId, buildFamily, capabilities, nonce,
  );
  return call(env, "/v1/session/start", {
    ...canonical,
    signature: await sign(device.privateKey, canonical),
  });
}

function heartbeatCanonical(device, sessionId, gameId, nonce) {
  return {
    op: "session.heartbeat.v1",
    device_id: device.id,
    release_id: RELEASE_ID,
    timestamp: Math.floor(Date.now() / 1000),
    nonce,
    session_id: sessionId,
    game_id: gameId,
  };
}

async function heartbeat(env, device, sessionId, gameId, nonce) {
  const canonical = heartbeatCanonical(device, sessionId, gameId, nonce);
  return call(env, "/v1/session/heartbeat", {
    ...canonical,
    signature: await sign(device.privateKey, canonical),
  });
}

async function admin(env, path, body = {}) {
  return call(env, path, body, { "x-admin-token": "test-admin" });
}

async function approvedMarioDevice(env) {
  const device = await testDevice();
  await registerDevice(env, device);
  const request = await gameRequest(
    env, device, "0400C3F00006E000", "no-lag-kart-1.8.0-lan",
    "mkw-request-0001",
  );
  assert.equal(request.response.status, 200);
  const grantId = request.value.grant_id;
  const approval = await admin(env, `/admin/api/grants/${grantId}/approve`, {
    capabilities: ["direct-lan", "eglantine-room-v1", "nextendo-v1"],
  });
  assert.equal(approval.response.status, 200);
  return { device, grantId };
}

test("game grants stay independent and signed nonces cannot be replayed", async () => {
  const env = await testEnv();
  const device = await testDevice();
  await registerDevice(env, device);

  const duplicate = await registrationCall(
    env, device, "register-nonce-0001-proof",
  );
  assert.equal(duplicate.response.status, 409);
  assert.equal(duplicate.value.error, "signed request nonce already used");

  let result = await gameRequest(
    env, device, "0400C3F00006E000", "no-lag-kart-1.8.0-lan",
    "mkw-request-replay",
  );
  assert.equal(result.response.status, 200);
  const mkwGrant = result.value.grant_id;
  const replay = await gameRequest(
    env, device, "0400C3F00006E000", "no-lag-kart-1.8.0-lan",
    "mkw-request-replay",
  );
  assert.equal(replay.response.status, 409);
  assert.equal(replay.value.error, "signed request nonce already used");

  // Exercise an unenabled catalog entry explicitly; schema.sql now enables
  // Splatoon Raiders for its LAN build.
  env.DB.db.prepare("UPDATE game_catalog SET enabled = 0 WHERE game_id = ?")
    .run("0400380020056000");
  result = await gameRequest(
    env, device, "0400380020056000", "nxnative-v65536-lan",
    "splatoon-request-0001",
  );
  assert.equal(result.response.status, 400);
  assert.match(result.value.error, /enabled/);

  result = await admin(env, `/admin/api/grants/${mkwGrant}/approve`, {
    capabilities: ["direct-lan", "eglantine-room-v1", "nextendo-v1"],
  });
  assert.equal(result.response.status, 200);

  result = await startSession(
    env, device, "0400C3F00006E000", "no-lag-kart-1.8.0-lan",
    "mkw-session-0001",
  );
  assert.equal(result.response.status, 200);
  const sessionPayload = JSON.parse(
    Buffer.from(result.value.token.split(".")[1], "base64url").toString("utf8"),
  );
  assert.equal(sessionPayload.release_id, RELEASE_ID);
  const mkwSession = result.value.session_id;

  result = await startSession(
    env, device, "0400C3F00006E000", "no-lag-kart-1.8.0-lan",
    "mkw-session-nextendo-0001", ["nextendo-v1"],
  );
  assert.equal(result.response.status, 200);
  assert.deepEqual(result.value.capabilities, ["nextendo-v1"]);

  result = await startSession(
    env, device, "0400380020056000", "nxnative-v65536-lan",
    "splatoon-session-0001",
  );
  assert.equal(result.response.status, 403);
  assert.match(result.value.error, /grant/);

  env.DB.db.prepare("UPDATE game_catalog SET enabled = 1 WHERE game_id = ?")
    .run("0400380020056000");
  result = await gameRequest(
    env, device, "0400380020056000", "nxnative-v65536-lan",
    "splatoon-request-0002",
  );
  assert.equal(result.response.status, 200);
  const splatoonGrant = result.value.grant_id;

  result = await admin(env, `/admin/api/grants/${splatoonGrant}/approve`, {
    capabilities: ["direct-lan"],
  });
  assert.equal(result.response.status, 200);
  result = await startSession(
    env, device, "0400380020056000", "nxnative-v65536-lan",
    "splatoon-session-0003",
  );
  assert.equal(result.response.status, 200);

  result = await startSession(
    env, device, "0400380020056000", "nxnative-v65536-lan",
    "splatoon-session-nextendo-denied", ["nextendo-v1"],
  );
  assert.equal(result.response.status, 403);
  assert.equal(result.value.error, "capability not granted");

  result = await gameRequest(
    env, device, "01006A800016E000", "nxnative-v2031616-lan",
    "smash-request-0001",
  );
  assert.equal(result.response.status, 200);
  const smashGrant = result.value.grant_id;
  result = await admin(env, `/admin/api/grants/${smashGrant}/approve`, {
    capabilities: ["direct-lan", "eglantine-room-v1"],
  });
  assert.equal(result.response.status, 200);
  result = await startSession(
    env, device, "01006A800016E000", "nxnative-v2031616-lan",
    "smash-session-0001",
  );
  assert.equal(result.response.status, 200);
  const smashSession = result.value.session_id;
  result = await startSession(
    env, device, "01006A800016E000", "nxnative-v2031616-lan",
    "smash-session-nextendo-denied", ["nextendo-v1"],
  );
  assert.equal(result.response.status, 403);
  assert.equal(result.value.error, "capability not granted");

  result = await admin(env, `/admin/api/grants/${mkwGrant}/revoke`, {});
  assert.equal(result.response.status, 200);
  result = await heartbeat(
    env, device, mkwSession, "0400C3F00006E000", "mkw-heartbeat-0001",
  );
  assert.equal(result.response.status, 403);
  assert.match(result.value.error, /grant/);

  result = await heartbeat(
    env, device, smashSession, "01006A800016E000", "smash-heartbeat-0001",
  );
  assert.equal(result.response.status, 200);

  for (let i = 0; i < 40 && result.response.status !== 429; i++) {
    result = await startSession(
      env, device, "0400380020056000", "nxnative-v65536-lan",
      `splatoon-rate-limit-${i}`,
    );
  }
  assert.equal(result.response.status, 429);
  assert.match(result.value.error, /rate limit/);
});

test("registration proof blocks invalid solutions", async () => {
  const env = await testEnv();
  const device = await testDevice();

  let result = await registrationCall(env, device, "register-proof-invalid");
  assert.equal(result.response.status, 400);
  assert.equal(result.value.error, "registration challenge required");

  const challenge = await call(env, "/v1/device/challenge", {
    release_id: RELEASE_ID,
    public_key_hash: device.hash,
  });
  let invalidSolution = "0";
  for (let i = 0; i < 100; i++) {
    const value = String(i);
    const digest = await sha256Bytes(
      `${challenge.value.nonce}:${device.hash}:${value}`,
    );
    if (!leadingZeroBits(digest, challenge.value.difficulty)) {
      invalidSolution = value;
      break;
    }
  }
  result = await registrationCall(
    env, device, "register-proof-invalid-signature",
    challenge.value.challenge, invalidSolution,
  );
  assert.equal(result.response.status, 400);
  assert.equal(result.value.error, "registration proof invalid");
});

test("admin page contains parseable management script", async () => {
  const env = await testEnv();
  const response = await worker.fetch(new Request("https://auth.example.com/admin", {
    headers: { "x-admin-token": "test-admin" },
  }), env);
  assert.equal(response.status, 200);
  const html = await response.text();
  const script = html.match(/<script>([\s\S]*)<\/script>/)?.[1];
  assert.ok(script);
  assert.doesNotThrow(() => new Function(script));
  assert.match(html, /admin\/api\/devices/);
  assert.match(html, /admin\/api\/releases/);
  assert.match(html, /admin\/api\/audit/);
  assert.match(html, /grant\.deleted/);
  assert.match(html, /删除授权/);
});

test("audit viewer filters events and counts low-frequency security anomalies", async () => {
  const env = await testEnv();
  const device = await testDevice();
  await registerDevice(env, device);
  const wrongKey = await subtle.generateKey(
    { name: "ECDSA", namedCurve: "P-256" },
    true,
    ["sign", "verify"],
  );
  const canonical = gameStatusCanonical(
    device, "0400C3F00006E000", "audit-signature-rejected",
  );
  for (let i = 0; i < 2; i++) {
    const result = await call(env, "/v1/game/status", {
      ...canonical,
      signature: await sign(wrongKey.privateKey, canonical),
    });
    assert.equal(result.response.status, 403);
    assert.equal(result.value.error, "invalid device signature");
  }
  let result = await admin(env, `/admin/api/devices/${device.id}/block`);
  assert.equal(result.response.status, 200);

  const since = Math.floor(Date.now() / 1000) - 3600;
  result = await call(env,
    `/admin/api/audit?q=${encodeURIComponent(device.id)}&severity=warning` +
    `&since=${since}&limit=50`, null, { "x-admin-token": "test-admin" });
  assert.equal(result.response.status, 200);
  const actions = result.value.events.map((event) => event.action);
  assert.ok(actions.includes("device.blocked"));
  assert.equal(actions.filter((action) => action === "request.signature_rejected").length, 1);
  assert.ok(result.value.total >= 2);
  assert.ok(result.value.recent24h.warnings >= 2);
  const signatureCount = result.value.actions.find(
    (item) => item.action === "request.signature_rejected",
  );
  assert.equal(signatureCount.count, 1);

  result = await call(env,
    `/admin/api/audit?q=${encodeURIComponent(device.id)}` +
    "&action=request.signature_rejected&limit=1", null,
    { "x-admin-token": "test-admin" });
  assert.equal(result.response.status, 200);
  assert.equal(result.value.total, 1);
  assert.equal(result.value.events.length, 1);
  assert.equal(result.value.events[0].severity, "warning");
});

test("admins can block and unblock devices", async () => {
  const env = await testEnv();
  const device = await testDevice();
  await registerDevice(env, device);

  let result = await admin(env, `/admin/api/devices/${device.id}/block`);
  assert.equal(result.response.status, 200);
  assert.equal(result.value.status, "blocked");

  result = await gameStatus(
    env, device, "0400C3F00006E000", "device-blocked-status",
  );
  assert.equal(result.response.status, 403);
  assert.equal(result.value.error, "device blocked");

  result = await call(env, "/admin/api/devices", null,
    { "x-admin-token": "test-admin" });
  assert.equal(result.response.status, 200);
  assert.equal(result.value.devices[0].status, "blocked");
  assert.equal(result.value.devices[0].release_id, RELEASE_ID);

  result = await admin(env, `/admin/api/devices/${device.id}/unblock`);
  assert.equal(result.response.status, 200);
  result = await gameStatus(
    env, device, "0400C3F00006E000", "device-unblocked-status",
  );
  assert.equal(result.response.status, 200);
  assert.equal(result.value.status, "absent");
});

test("blocking a release rejects new requests and active heartbeats", async () => {
  const env = await testEnv();
  const { device } = await approvedMarioDevice(env);
  let result = await startSession(
    env, device, "0400C3F00006E000", "no-lag-kart-1.8.0-lan",
    "release-session-0001",
  );
  assert.equal(result.response.status, 200);
  const sessionId = result.value.session_id;

  result = await admin(env, `/admin/api/releases/${RELEASE_ID}/block`);
  assert.equal(result.response.status, 200);
  result = await heartbeat(
    env, device, sessionId, "0400C3F00006E000", "release-heartbeat-0001",
  );
  assert.equal(result.response.status, 403);
  assert.equal(result.value.error, "release blocked");

  result = await admin(env, `/admin/api/releases/${RELEASE_ID}/unblock`);
  assert.equal(result.response.status, 200);
  const now = Math.floor(Date.now() / 1000);
  env.DB.db.prepare("UPDATE devices SET last_seen_at = ? WHERE id = ?")
    .run(now, device.id);
  const nonceCount = env.DB.db.prepare(
    "SELECT COUNT(*) AS n FROM request_nonces WHERE device_id = ?",
  ).get(device.id).n;
  result = await heartbeat(
    env, device, sessionId, "0400C3F00006E000", "release-heartbeat-0002",
  );
  assert.equal(result.response.status, 200);
  assert.equal(env.DB.db.prepare(
    "SELECT COUNT(*) AS n FROM request_nonces WHERE device_id = ?",
  ).get(device.id).n, nonceCount);
  assert.equal(env.DB.db.prepare(
    "SELECT last_seen_at AS seen FROM devices WHERE id = ?",
  ).get(device.id).seen, now);
});

test("admins can delete a grant and free the device game slot", async () => {
  const env = await testEnv();
  const { device, grantId } = await approvedMarioDevice(env);
  const session = await startSession(
    env, device, "0400C3F00006E000", "no-lag-kart-1.8.0-lan",
    "delete-session-0001",
  );
  assert.equal(session.response.status, 200);

  let result = await admin(env, `/admin/api/grants/${grantId}/delete`);
  assert.equal(result.response.status, 200);
  assert.equal(env.DB.db.prepare(
    "SELECT COUNT(*) AS n FROM game_grants WHERE id = ?",
  ).get(grantId).n, 0);
  assert.equal(env.DB.db.prepare(
    "SELECT COUNT(*) AS n FROM sessions WHERE grant_id = ?",
  ).get(grantId).n, 0);
  assert.equal(env.DB.db.prepare(
    "SELECT COUNT(*) AS n FROM activation_requests WHERE grant_id = ?",
  ).get(grantId).n, 0);
  assert.equal(env.DB.db.prepare(
    "SELECT COUNT(*) AS n FROM devices WHERE id = ?",
  ).get(device.id).n, 1);

  result = await gameRequest(
    env, device, "0400C3F00006E000", "no-lag-kart-1.9.0-lan",
    "delete-request-new-build",
  );
  assert.equal(result.response.status, 200);
  assert.equal(result.value.status, "pending");
  assert.equal(env.DB.db.prepare(
    "SELECT build_family FROM game_grants WHERE id = ?",
  ).get(result.value.grant_id).build_family, "no-lag-kart-1.9.0-lan");

  result = await call(env,
    "/admin/api/audit?action=grant.deleted&limit=10", null,
    { "x-admin-token": "test-admin" });
  assert.equal(result.response.status, 200);
  assert.equal(result.value.total, 1);
});

test("scheduled cleanup removes stale data but keeps active records", async () => {
  const env = await testEnv();
  const { device, grantId } = await approvedMarioDevice(env);

  let result = await startSession(
    env, device, "0400C3F00006E000", "no-lag-kart-1.8.0-lan",
    "cleanup-session-old",
  );
  assert.equal(result.response.status, 200);
  const oldSession = result.value.session_id;
  result = await startSession(
    env, device, "0400C3F00006E000", "no-lag-kart-1.8.0-lan",
    "cleanup-session-live",
  );
  assert.equal(result.response.status, 200);
  const liveSession = result.value.session_id;
  const now = Math.floor(Date.now() / 1000);
  env.DB.db.prepare("UPDATE sessions SET expires_at = ? WHERE id = ?")
    .run(now - 8 * 86400, oldSession);
  env.DB.db.prepare(
    "UPDATE activation_requests SET status = 'approved', created_at = ? WHERE grant_id = ?",
  ).run(now - 31 * 86400, grantId);
  env.DB.db.prepare(
    "INSERT INTO request_nonces (nonce_hash, device_id, op, created_at, expires_at) " +
    "VALUES (?, ?, ?, ?, ?)",
  ).run("old-nonce", device.id, "test", now - 100, now - 1);
  env.DB.db.prepare(
    "INSERT INTO request_nonces (nonce_hash, device_id, op, created_at, expires_at) " +
    "VALUES (?, ?, ?, ?, ?)",
  ).run("live-nonce", device.id, "test", now, now + 600);
  for (const [id, action, age] of [
    ["audit-ordinary-old", "session.started", 100],
    ["audit-security-kept", "device.blocked", 100],
    ["audit-security-old", "device.blocked", 400],
    ["audit-request-kept", "request.signature_rejected", 100],
    ["audit-request-old", "request.signature_rejected", 400],
  ]) {
    env.DB.db.prepare(
      "INSERT INTO audit_log (id, device_id, game_id, action, detail, created_at) " +
      "VALUES (?, ?, NULL, ?, '', ?)",
    ).run(id, device.id, action, now - age * 86400);
  }

  await worker.scheduled({}, env, {});

  assert.equal(env.DB.db.prepare("SELECT COUNT(*) AS n FROM sessions WHERE id = ?")
    .get(oldSession).n, 0);
  assert.equal(env.DB.db.prepare("SELECT COUNT(*) AS n FROM sessions WHERE id = ?")
    .get(liveSession).n, 1);
  assert.equal(env.DB.db.prepare("SELECT COUNT(*) AS n FROM request_nonces WHERE nonce_hash = 'old-nonce'")
    .get().n, 0);
  assert.equal(env.DB.db.prepare("SELECT COUNT(*) AS n FROM request_nonces WHERE nonce_hash = 'live-nonce'")
    .get().n, 1);
  assert.equal(env.DB.db.prepare("SELECT COUNT(*) AS n FROM activation_requests WHERE grant_id = ?")
    .get(grantId).n, 0);
  assert.equal(env.DB.db.prepare("SELECT COUNT(*) AS n FROM game_grants WHERE id = ? AND status = 'active'")
    .get(grantId).n, 1);
  assert.equal(env.DB.db.prepare("SELECT COUNT(*) AS n FROM audit_log WHERE id = 'audit-ordinary-old'")
    .get().n, 0);
  assert.equal(env.DB.db.prepare("SELECT COUNT(*) AS n FROM audit_log WHERE id = 'audit-security-kept'")
    .get().n, 1);
  assert.equal(env.DB.db.prepare("SELECT COUNT(*) AS n FROM audit_log WHERE id = 'audit-security-old'")
    .get().n, 0);
  assert.equal(env.DB.db.prepare("SELECT COUNT(*) AS n FROM audit_log WHERE id = 'audit-request-kept'")
    .get().n, 1);
  assert.equal(env.DB.db.prepare("SELECT COUNT(*) AS n FROM audit_log WHERE id = 'audit-request-old'")
    .get().n, 0);
});
