const encoder = new TextEncoder();
const decoder = new TextDecoder();

const SESSION_TTL_SECONDS = 45 * 60;
const SESSION_RECORD_TTL_SECONDS = 24 * 60 * 60;
const LICENSE_TTL_SECONDS = 24 * 60 * 60;
const SIGNATURE_WINDOW_SECONDS = 5 * 60;
const REQUEST_NONCE_TTL_SECONDS = 10 * 60;
const REGISTRATION_CHALLENGE_TTL_SECONDS = 10 * 60;
const REGISTRATION_DIFFICULTY_DEFAULT = 18;
const ANOMALY_AUDIT_WINDOW_SECONDS = 10 * 60;
const MAX_BODY_BYTES = 16 * 1024;
const CAPABILITIES = new Set(["direct-lan", "eglantine-room-v1", "nextendo-v1"]);
const RELEASE_ID_PATTERN = /^[A-Za-z0-9._-]{8,80}$/;

let accessCerts = null;
let accessCertsExpiresAt = 0;
const anomalyAuditWindows = new Map();

function corsHeaders() {
  return {
    "access-control-allow-origin": "*",
    "access-control-allow-methods": "GET, POST, OPTIONS",
    "access-control-allow-headers": "content-type",
  };
}

function responseJson(value, status = 200, headers = {}) {
  return new Response(JSON.stringify(value), {
    status,
    headers: {
      "content-type": "application/json; charset=utf-8",
      "cache-control": "no-store",
      ...corsHeaders(),
      ...headers,
    },
  });
}

function responseError(error, status = 400, extra = {}) {
  return responseJson({ error, ...extra }, status);
}

function base64url(bytes) {
  let value = "";
  for (const byte of new Uint8Array(bytes)) value += String.fromCharCode(byte);
  return btoa(value).replaceAll("+", "-").replaceAll("/", "_").replace(/=+$/, "");
}

function fromBase64url(value) {
  if (typeof value !== "string" || !/^[A-Za-z0-9_-]+$/.test(value)) {
    throw new Error("invalid base64url");
  }
  const padded = value.replaceAll("-", "+").replaceAll("_", "/")
    .padEnd(Math.ceil(value.length / 4) * 4, "=");
  const raw = atob(padded);
  return Uint8Array.from(raw, (character) => character.charCodeAt(0));
}

async function sha256Hex(value) {
  const bytes = typeof value === "string" ? encoder.encode(value) : value;
  const digest = new Uint8Array(await crypto.subtle.digest("SHA-256", bytes));
  return [...digest].map((byte) => byte.toString(16).padStart(2, "0")).join("");
}

function randomToken(prefix, bytes = 18) {
  const data = new Uint8Array(bytes);
  crypto.getRandomValues(data);
  return `${prefix}${base64url(data)}`;
}

function requestCode() {
  const alphabet = "23456789ABCDEFGHJKLMNPQRSTUVWXYZ";
  const data = new Uint8Array(6);
  crypto.getRandomValues(data);
  return [...data].map((byte) => alphabet[byte % alphabet.length]).join("");
}

function publicJwk(jwk) {
  if (!jwk || jwk.kty !== "EC" || jwk.crv !== "P-256" ||
      typeof jwk.x !== "string" || typeof jwk.y !== "string" ||
      jwk.d) {
    throw new Error("public_key_jwk must be an EC P-256 public JWK");
  }
  return { kty: "EC", crv: "P-256", x: jwk.x, y: jwk.y, ext: true, key_ops: ["verify"] };
}

function canonicalPublicKey(jwk) {
  return JSON.stringify({ kty: jwk.kty, crv: jwk.crv, x: jwk.x, y: jwk.y });
}

async function readJson(request) {
  const declared = Number(request.headers.get("content-length") || 0);
  if (declared > MAX_BODY_BYTES) throw new Error("request body too large");
  const text = await request.text();
  if (encoder.encode(text).byteLength > MAX_BODY_BYTES) throw new Error("request body too large");
  const value = JSON.parse(text);
  if (!value || typeof value !== "object" || Array.isArray(value)) throw new Error("JSON object required");
  return value;
}

function timestampNow() {
  return Math.floor(Date.now() / 1000);
}

function validSignedEnvelope(body) {
  return Number.isInteger(body.timestamp) &&
    Math.abs(timestampNow() - body.timestamp) <= SIGNATURE_WINDOW_SECONDS &&
    typeof body.nonce === "string" && body.nonce.length >= 16 && body.nonce.length <= 96 &&
    typeof body.release_id === "string" && RELEASE_ID_PATTERN.test(body.release_id) &&
    typeof body.signature === "string";
}

async function verifyDeviceSignature(device, signature, canonical) {
  const jwk = publicJwk(JSON.parse(device.public_key));
  const key = await crypto.subtle.importKey(
    "jwk", jwk, { name: "ECDSA", namedCurve: "P-256" }, false, ["verify"],
  );
  return crypto.subtle.verify(
    { name: "ECDSA", hash: "SHA-256" },
    key,
    fromBase64url(signature),
    encoder.encode(JSON.stringify(canonical)),
  );
}

async function authenticateDevice(env, body, canonical) {
  if (!validSignedEnvelope(body) || typeof body.device_id !== "string") {
    throw new Error("invalid signed request envelope");
  }
  await releaseRecord(env, body.release_id);
  const device = await env.DB.prepare(
    "SELECT id, display_name, public_key, public_key_hash, status, release_id " +
    "FROM devices WHERE id = ?",
  ).bind(body.device_id).first();
  if (!device) throw new Error("unknown device");
  if (device.status !== "active") throw new Error("device blocked");
  if (!await verifyDeviceSignature(device, body.signature, canonical)) {
    throw new Error("invalid device signature");
  }
  return device;
}

function validateReleaseId(value) {
  if (typeof value !== "string" || !RELEASE_ID_PATTERN.test(value)) {
    throw new Error("invalid release_id");
  }
  return value;
}

async function releaseRecord(env, releaseId, options = {}) {
  validateReleaseId(releaseId);
  let release = await env.DB.prepare(
    "SELECT id, status, created_at, last_seen_at FROM releases WHERE id = ?",
  ).bind(releaseId).first();
  if (!release && options.autoCreate) {
    const now = timestampNow();
    const inserted = await env.DB.prepare(
      "INSERT OR IGNORE INTO releases (id, status, created_at, last_seen_at) " +
      "VALUES (?, 'active', ?, ?)",
    ).bind(releaseId, now, now).run();
    if (Number(inserted.meta?.changes || 0) > 0) {
      await audit(env, null, null, "release.registered", releaseId);
    }
    release = await env.DB.prepare(
      "SELECT id, status, created_at, last_seen_at FROM releases WHERE id = ?",
    ).bind(releaseId).first();
  }
  if (!release) {
    if (options.allowMissing) return null;
    throw new Error("release not registered");
  }
  if (release.status !== "active") throw new Error("release blocked");
  return release;
}

async function consumeRequestNonce(env, deviceId, op, nonce) {
  const now = timestampNow();
  const nonceHash = await sha256Hex(`${deviceId}:${op}:${nonce}`);
  try {
    await env.DB.prepare(
      "INSERT INTO request_nonces (nonce_hash, device_id, op, created_at, expires_at) " +
      "VALUES (?, ?, ?, ?, ?)",
    ).bind(nonceHash, deviceId, op, now, now + REQUEST_NONCE_TTL_SECONDS).run();
  } catch (error) {
    if (/unique|constraint/i.test(error instanceof Error ? error.message : String(error))) {
      throw new Error("signed request nonce already used");
    }
    throw error;
  }
}

async function touchDevice(env, deviceId) {
  const now = timestampNow();
  await env.DB.prepare(
    "UPDATE devices SET last_seen_at = ? " +
    "WHERE id = ? AND (last_seen_at IS NULL OR last_seen_at < ?)",
  ).bind(now, deviceId, now - 3600).run();
}

async function touchRelease(env, releaseId) {
  const now = timestampNow();
  await env.DB.prepare(
    "UPDATE releases SET last_seen_at = ? " +
    "WHERE id = ? AND (last_seen_at IS NULL OR last_seen_at < ?)",
  ).bind(now, releaseId, now - 3600).run();
}

async function audit(env, deviceId, gameId, action, detail = "") {
  await env.DB.prepare(
    "INSERT INTO audit_log (id, device_id, game_id, action, detail, created_at) " +
    "VALUES (?, ?, ?, ?, ?, ?)",
  ).bind(randomToken("aud_", 16), deviceId || null, gameId || null, action, detail,
    timestampNow()).run();
}

function rejectedRequestAction(message) {
  if (/rate limit/.test(message)) return "request.rate_limited";
  if (/nonce already used/.test(message)) return "request.nonce_replayed";
  if (/invalid device signature/.test(message)) return "request.signature_rejected";
  if (/device blocked/.test(message)) return "request.device_blocked";
  if (/release blocked/.test(message)) return "request.release_blocked";
  return null;
}

function allowAnomalyAudit(request, path, action, deviceId) {
  const client = request.headers.get("cf-connecting-ip") || "local";
  const key = `${client}|${path}|${action}|${deviceId || ""}`;
  const now = Date.now();
  const cutoff = now - ANOMALY_AUDIT_WINDOW_SECONDS * 1000;
  if (anomalyAuditWindows.size > 2000) {
    for (const [item, seen] of anomalyAuditWindows) {
      if (seen < cutoff) anomalyAuditWindows.delete(item);
    }
    if (anomalyAuditWindows.size > 2000) anomalyAuditWindows.clear();
  }
  const previous = anomalyAuditWindows.get(key);
  if (previous && previous >= cutoff) return false;
  anomalyAuditWindows.set(key, now);
  return true;
}

async function auditRejectedRequest(env, request, url, body, message) {
  if (!url.pathname.startsWith("/v1/")) return;
  const action = rejectedRequestAction(message);
  if (!action) return;
  const deviceId = typeof body?.device_id === "string"
    ? body.device_id.slice(0, 100) : null;
  if (!allowAnomalyAudit(request, url.pathname, action, deviceId)) return;
  const gameId = typeof body?.game_id === "string"
    ? body.game_id.slice(0, 80) : null;
  try {
    await audit(env, deviceId, gameId, action, url.pathname);
  } catch (auditError) {
    console.log(JSON.stringify({
      event: "anomaly_audit_error",
      path: url.pathname,
      message: auditError instanceof Error ? auditError.message : String(auditError),
    }));
  }
}

async function recentAuditCount(env, deviceId, actions, seconds) {
  const placeholders = actions.map(() => "?").join(",");
  const row = await env.DB.prepare(
    "SELECT COUNT(*) AS count FROM audit_log WHERE device_id = ? " +
    `AND action IN (${placeholders}) AND created_at >= ?`,
  ).bind(deviceId, ...actions, timestampNow() - seconds).first();
  return Number(row?.count || 0);
}

function normalizeCapabilities(value, allowed = null) {
  if (!Array.isArray(value)) throw new Error("capabilities must be an array");
  const unique = [...new Set(value)];
  if (unique.length !== value.length) throw new Error("duplicate capability");
  for (const item of unique) {
    if (!CAPABILITIES.has(item)) throw new Error(`unknown capability: ${item}`);
    if (allowed && !allowed.includes(item)) throw new Error(`capability not allowed for this game: ${item}`);
  }
  return unique;
}

function parseCapabilities(value) {
  try {
    return normalizeCapabilities(JSON.parse(value));
  } catch {
    return [];
  }
}

async function signingKey(env) {
  if (!env.SIGNING_PRIVATE_JWK) throw new Error("SIGNING_PRIVATE_JWK is not configured");
  return crypto.subtle.importKey(
    "jwk",
    JSON.parse(env.SIGNING_PRIVATE_JWK),
    { name: "ECDSA", namedCurve: "P-256" },
    false,
    ["sign"],
  );
}

async function signJwt(env, payload) {
  const header = {
    alg: "ES256",
    typ: "JWT",
    kid: env.SIGNING_KEY_ID || "lan-auth",
  };
  const encodedHeader = base64url(encoder.encode(JSON.stringify(header)));
  const encodedPayload = base64url(encoder.encode(JSON.stringify(payload)));
  const unsigned = `${encodedHeader}.${encodedPayload}`;
  const key = await signingKey(env);
  const signature = await crypto.subtle.sign(
    { name: "ECDSA", hash: "SHA-256" },
    key,
    encoder.encode(unsigned),
  );
  return `${unsigned}.${base64url(signature)}`;
}

async function verifyOwnJwt(env, token) {
  if (!env.SIGNING_PRIVATE_JWK) throw new Error("SIGNING_PRIVATE_JWK is not configured");
  if (typeof token !== "string") throw new Error("invalid challenge");
  const parts = token.split(".");
  if (parts.length !== 3) throw new Error("invalid challenge");
  const header = JSON.parse(decoder.decode(fromBase64url(parts[0])));
  if (header.alg !== "ES256") throw new Error("invalid challenge");
  const source = JSON.parse(env.SIGNING_PRIVATE_JWK);
  const publicKey = await crypto.subtle.importKey(
    "jwk",
    { kty: "EC", crv: "P-256", x: source.x, y: source.y, ext: true, key_ops: ["verify"] },
    { name: "ECDSA", namedCurve: "P-256" },
    false,
    ["verify"],
  );
  const valid = await crypto.subtle.verify(
    { name: "ECDSA", hash: "SHA-256" },
    publicKey,
    fromBase64url(parts[2]),
    encoder.encode(`${parts[0]}.${parts[1]}`),
  );
  if (!valid) throw new Error("invalid challenge");
  const payload = JSON.parse(decoder.decode(fromBase64url(parts[1])));
  if (!payload || typeof payload !== "object") throw new Error("invalid challenge");
  return payload;
}

function registrationDifficulty(env) {
  const configured = Number(env.REGISTRATION_DIFFICULTY);
  return Number.isInteger(configured) && configured >= 1 && configured <= 24
    ? configured : REGISTRATION_DIFFICULTY_DEFAULT;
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

async function deviceChallenge(env, body) {
  const releaseId = validateReleaseId(body.release_id);
  if (typeof body.public_key_hash !== "string" ||
      !/^[a-f0-9]{64}$/.test(body.public_key_hash)) {
    throw new Error("public_key_hash required");
  }
  await releaseRecord(env, releaseId, { allowMissing: true });
  const now = timestampNow();
  const nonce = randomToken("", 18);
  const difficulty = registrationDifficulty(env);
  const challenge = await signJwt(env, {
    ver: 1,
    typ: "device-register-challenge",
    release_id: releaseId,
    public_key_hash: body.public_key_hash,
    nonce,
    difficulty,
    iat: now,
    exp: now + REGISTRATION_CHALLENGE_TTL_SECONDS,
  });
  return {
    challenge,
    nonce,
    difficulty,
    expires_at: now + REGISTRATION_CHALLENGE_TTL_SECONDS,
  };
}

async function verifyRegistrationProof(env, challenge, solution, releaseId,
                                       publicKeyHash) {
  if (typeof solution !== "string" || !/^\d{1,20}$/.test(solution)) {
    throw new Error("registration proof required");
  }
  const payload = await verifyOwnJwt(env, challenge);
  if (payload.typ !== "device-register-challenge" ||
      payload.release_id !== releaseId ||
      payload.public_key_hash !== publicKeyHash ||
      !Number.isInteger(payload.difficulty) ||
      typeof payload.nonce !== "string" ||
      !Number.isInteger(payload.exp) ||
      payload.exp < timestampNow()) {
    throw new Error("invalid registration challenge");
  }
  const digest = new Uint8Array(await crypto.subtle.digest(
    "SHA-256",
    encoder.encode(`${payload.nonce}:${publicKeyHash}:${solution}`),
  ));
  if (!leadingZeroBits(digest, payload.difficulty)) {
    throw new Error("registration proof invalid");
  }
}

async function issueLicense(env, grant, capabilities, releaseId) {
  const now = timestampNow();
  return signJwt(env, {
    ver: 1,
    typ: "lan-grant",
    sub: grant.device_id,
    grant_id: grant.id,
    game_id: grant.game_id,
    game_name: grant.game_name,
    edition: grant.edition,
    build_family: grant.build_family,
    capabilities,
    release_id: releaseId,
    iat: now,
    exp: now + LICENSE_TTL_SECONDS,
    nonce: randomToken("", 18),
  });
}

async function issueSession(env, grant, sessionId, capabilities, releaseId) {
  const now = timestampNow();
  return signJwt(env, {
    ver: 1,
    typ: "lan-session",
    sub: grant.device_id,
    grant_id: grant.id,
    session_id: sessionId,
    game_id: grant.game_id,
    game_name: grant.game_name,
    edition: grant.edition,
    build_family: grant.build_family,
    capabilities,
    release_id: releaseId,
    iat: now,
    exp: now + SESSION_TTL_SECONDS,
    nonce: randomToken("", 18),
  });
}

async function registerDevice(env, body) {
  const jwk = publicJwk(body.public_key_jwk);
  const publicKey = canonicalPublicKey(jwk);
  const publicKeyHash = await sha256Hex(publicKey);
  if (body.public_key_hash !== publicKeyHash) throw new Error("public_key_hash mismatch");
  const deviceId = `dev_${publicKeyHash}`;
  const displayName = typeof body.display_name === "string"
    ? body.display_name.trim().slice(0, 80) : "";
  if (!displayName) throw new Error("display_name required");
  const releaseId = validateReleaseId(body.release_id);
  const challenge = typeof body.challenge === "string" ? body.challenge : "";
  const solution = typeof body.solution === "string" ? body.solution : "";
  const canonical = {
    op: "device.register.v1",
    device_id: deviceId,
    release_id: releaseId,
    timestamp: body.timestamp,
    nonce: body.nonce,
    display_name: displayName,
    public_key_hash: publicKeyHash,
    challenge,
    solution,
  };
  if (!validSignedEnvelope(body) ||
      !await verifyDeviceSignature({ public_key: publicKey }, body.signature, canonical)) {
    throw new Error("invalid registration signature");
  }
  await releaseRecord(env, releaseId, { autoCreate: true });
  await touchRelease(env, releaseId);
  const now = timestampNow();
  const existing = await env.DB.prepare(
    "SELECT status, release_id FROM devices WHERE id = ?",
  )
    .bind(deviceId).first();
  if (existing) {
    if (existing.status !== "active") throw new Error("device blocked");
    await consumeRequestNonce(env, deviceId, "device.register.v1", body.nonce);
    await env.DB.prepare(
      "UPDATE devices SET display_name = ?, release_id = ? " +
      "WHERE id = ? AND (display_name <> ? OR release_id IS NOT ?)",
    ).bind(displayName, releaseId, deviceId, displayName, releaseId).run();
    return { device_id: deviceId, public_key_hash: publicKeyHash, status: "active" };
  }
  if (!challenge || !solution) throw new Error("registration challenge required");
  await verifyRegistrationProof(env, challenge, solution, releaseId, publicKeyHash);
  await consumeRequestNonce(env, deviceId, "device.register.v1", body.nonce);
  await env.DB.batch([
    env.DB.prepare(
      "INSERT INTO devices " +
      "(id, display_name, public_key, public_key_hash, status, created_at, " +
      "last_seen_at, release_id) VALUES (?, ?, ?, ?, 'active', ?, ?, ?)",
    ).bind(deviceId, displayName, publicKey, publicKeyHash, now, now, releaseId),
    env.DB.prepare(
      "INSERT INTO audit_log (id, device_id, game_id, action, detail, created_at) " +
      "VALUES (?, ?, NULL, 'device.registered', ?, ?)",
    ).bind(randomToken("aud_", 16), deviceId, displayName, now),
  ]);
  return { device_id: deviceId, public_key_hash: publicKeyHash, status: "active" };
}

async function requestGame(env, body) {
  if (typeof body.game_id !== "string" || typeof body.build_family !== "string") {
    throw new Error("game_id and build_family required");
  }
  const game = await env.DB.prepare(
    "SELECT game_id, game_name, edition, default_capabilities, enabled FROM game_catalog WHERE game_id = ?",
  ).bind(body.game_id).first();
  if (!game || !game.enabled) throw new Error("game has no enabled LAN authorization");
  const buildFamily = body.build_family.trim().slice(0, 120);
  if (!buildFamily) throw new Error("build_family required");
  const canonical = {
    op: "game.request.v1",
    device_id: body.device_id,
    release_id: body.release_id,
    timestamp: body.timestamp,
    nonce: body.nonce,
    game_id: body.game_id,
    build_family: buildFamily,
  };
  const device = await authenticateDevice(env, body, canonical);
  await consumeRequestNonce(env, device.id, "game.request.v1", body.nonce);
  if (await recentAuditCount(env, device.id,
      ["game.requested", "game.request-renewed"], 86400) >= 20) {
    throw new Error("game request rate limit exceeded");
  }
  const capabilities = parseCapabilities(game.default_capabilities);
  let grant = await env.DB.prepare(
    "SELECT * FROM game_grants WHERE device_id = ? AND game_id = ? AND edition = ?",
  ).bind(device.id, game.game_id, game.edition).first();
  if (!grant) {
    const now = timestampNow();
    const grantId = randomToken("grant_", 16);
    const requestId = randomToken("req_", 16);
    const code = requestCode();
    await env.DB.batch([
      env.DB.prepare(
        "INSERT INTO game_grants " +
        "(id, device_id, game_id, game_name, edition, build_family, capabilities, status, requested_at) " +
        "VALUES (?, ?, ?, ?, ?, ?, ?, 'pending', ?)",
      ).bind(grantId, device.id, game.game_id, game.game_name, game.edition,
        buildFamily, JSON.stringify(capabilities), now),
      env.DB.prepare(
        "INSERT INTO activation_requests " +
        "(id, grant_id, device_id, game_id, game_name, edition, build_family, capabilities, " +
        "request_code, signature, created_at, expires_at, status) " +
        "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, 'pending')",
      ).bind(requestId, grantId, device.id, game.game_id, game.game_name, game.edition,
        buildFamily, JSON.stringify(capabilities), code, body.signature, now, now + 7 * 86400),
    ]);
    await audit(env, device.id, game.game_id, "game.requested", `${game.game_name}: ${code}`);
    grant = await env.DB.prepare("SELECT * FROM game_grants WHERE id = ?")
      .bind(grantId).first();
  }
  let pending = await env.DB.prepare(
    "SELECT request_code, status, expires_at FROM activation_requests " +
    "WHERE grant_id = ? ORDER BY created_at DESC LIMIT 1",
  ).bind(grant.id).first();
  if (grant.status === "pending" && (!pending || pending.status !== "pending" || pending.expires_at < timestampNow())) {
    const now = timestampNow();
    const code = requestCode();
    await env.DB.prepare(
      "INSERT INTO activation_requests " +
      "(id, grant_id, device_id, game_id, game_name, edition, build_family, capabilities, " +
      "request_code, signature, created_at, expires_at, status) " +
      "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, 'pending')",
    ).bind(randomToken("req_", 16), grant.id, device.id, grant.game_id, grant.game_name,
      grant.edition, grant.build_family, grant.capabilities, code, body.signature, now,
      now + 7 * 86400).run();
    pending = { request_code: code, status: "pending", expires_at: now + 7 * 86400 };
    await audit(env, device.id, grant.game_id, "game.request-renewed", code);
  }
  await touchDevice(env, device.id);
  return {
    device_id: device.id,
    game_id: grant.game_id,
    game_name: grant.game_name,
    grant_id: grant.id,
    status: grant.status,
    request_code: pending ? pending.request_code : null,
  };
}

async function gameStatus(env, body) {
  const canonical = {
    op: "game.status.v1",
    device_id: body.device_id,
    release_id: body.release_id,
    timestamp: body.timestamp,
    nonce: body.nonce,
    game_id: body.game_id,
  };
  const device = await authenticateDevice(env, body, canonical);
  const grant = await env.DB.prepare(
    "SELECT * FROM game_grants WHERE device_id = ? AND game_id = ? ORDER BY requested_at DESC LIMIT 1",
  ).bind(device.id, body.game_id).first();
  if (!grant) {
    await touchDevice(env, device.id);
    return { game_id: body.game_id, status: "absent" };
  }
  const request = await env.DB.prepare(
    "SELECT request_code, status, expires_at FROM activation_requests " +
    "WHERE grant_id = ? ORDER BY created_at DESC LIMIT 1",
  ).bind(grant.id).first();
  const capabilities = parseCapabilities(grant.capabilities);
  const result = {
    device_id: device.id,
    grant_id: grant.id,
    game_id: grant.game_id,
    game_name: grant.game_name,
    edition: grant.edition,
    build_family: grant.build_family,
    capabilities,
    status: grant.status,
    request_code: request ? request.request_code : null,
  };
  if (grant.status === "active") {
    result.license = await issueLicense(env, grant, capabilities, body.release_id);
  }
  await touchDevice(env, device.id);
  return result;
}

async function startSession(env, body) {
  if (typeof body.game_id !== "string") throw new Error("game_id required");
  const requested = body.capabilities == null
    ? null : normalizeCapabilities(body.capabilities);
  const canonical = {
    op: "session.start.v1",
    device_id: body.device_id,
    release_id: body.release_id,
    timestamp: body.timestamp,
    nonce: body.nonce,
    game_id: body.game_id,
    build_family: body.build_family,
    capabilities: requested || [],
  };
  const device = await authenticateDevice(env, body, canonical);
  await consumeRequestNonce(env, device.id, "session.start.v1", body.nonce);
  if (await recentAuditCount(env, device.id, ["session.started"], 3600) >= 30 ||
      await recentAuditCount(env, device.id, ["session.started"], 86400) >= 240) {
    throw new Error("session rate limit exceeded");
  }
  const grant = await env.DB.prepare(
    "SELECT * FROM game_grants WHERE device_id = ? AND game_id = ? AND status = 'active' " +
    "ORDER BY approved_at DESC LIMIT 1",
  ).bind(device.id, body.game_id).first();
  if (!grant) throw new Error("no active grant for this game");
  if (body.build_family !== grant.build_family) throw new Error("build_family mismatch");
  const allowed = parseCapabilities(grant.capabilities);
  const capabilities = requested || allowed;
  for (const capability of capabilities) {
    if (!allowed.includes(capability)) throw new Error("capability not granted");
  }
  const now = timestampNow();
  const sessionId = randomToken("ses_", 18);
  const sessionNonce = randomToken("", 18);
  await env.DB.prepare(
    "INSERT INTO sessions " +
    "(id, grant_id, device_id, game_id, nonce, issued_at, expires_at, release_id) " +
    "VALUES (?, ?, ?, ?, ?, ?, ?, ?)",
  ).bind(sessionId, grant.id, device.id, grant.game_id, sessionNonce, now,
    now + SESSION_RECORD_TTL_SECONDS, body.release_id).run();
  const token = await issueSession(env, grant, sessionId, capabilities, body.release_id);
  await touchDevice(env, device.id);
  await audit(env, device.id, grant.game_id, "session.started", sessionId);
  return {
    session_id: sessionId,
    game_id: grant.game_id,
    capabilities,
    expires_at: now + SESSION_TTL_SECONDS,
    token,
  };
}

async function heartbeat(env, body) {
  if (typeof body.session_id !== "string" || typeof body.game_id !== "string") {
    throw new Error("session_id and game_id required");
  }
  const canonical = {
    op: "session.heartbeat.v1",
    device_id: body.device_id,
    release_id: body.release_id,
    timestamp: body.timestamp,
    nonce: body.nonce,
    session_id: body.session_id,
    game_id: body.game_id,
  };
  const device = await authenticateDevice(env, body, canonical);
  const session = await env.DB.prepare(
    "SELECT s.id, s.device_id, s.game_id, s.expires_at, s.revoked_at, s.release_id, " +
    "g.id AS grant_id, g.game_name, g.edition, g.build_family, g.capabilities, g.status " +
    "FROM sessions s JOIN game_grants g ON g.id = s.grant_id " +
    "WHERE s.id = ? AND s.device_id = ? AND s.game_id = ?",
  ).bind(body.session_id, device.id, body.game_id).first();
  if (!session || session.revoked_at || session.expires_at < timestampNow()) {
    throw new Error("session expired");
  }
  if (session.release_id && session.release_id !== body.release_id) {
    throw new Error("release mismatch");
  }
  if (session.status !== "active") throw new Error("game grant is not active");
  const capabilities = parseCapabilities(session.capabilities);
  const grant = {
    id: session.grant_id,
    device_id: session.device_id,
    game_id: session.game_id,
    game_name: session.game_name,
    edition: session.edition,
    build_family: session.build_family,
  };
  const token = await issueSession(env, grant, session.id, capabilities, body.release_id);
  await touchDevice(env, device.id);
  return {
    session_id: session.id,
    game_id: session.game_id,
    capabilities,
    expires_at: timestampNow() + SESSION_TTL_SECONDS,
    token,
  };
}

async function accessCertificates(env) {
  const now = Date.now();
  if (accessCerts && accessCertsExpiresAt > now) return accessCerts;
  const base = env.ACCESS_TEAM_DOMAIN || "";
  if (!/^https:\/\/[^/]+$/.test(base)) throw new Error("ACCESS_TEAM_DOMAIN is not configured");
  const response = await fetch(`${base}/cdn-cgi/access/certs`, {
    cf: { cacheTtl: 3600, cacheEverything: true },
  });
  if (!response.ok) throw new Error("cannot load Cloudflare Access certificates");
  const value = await response.json();
  accessCerts = value.keys || [];
  accessCertsExpiresAt = now + 60 * 60 * 1000;
  return accessCerts;
}

async function verifyAccessJwt(request, env) {
  const assertion = request.headers.get("cf-access-jwt-assertion");
  if (!assertion) throw new Error("Cloudflare Access required");
  const parts = assertion.split(".");
  if (parts.length !== 3) throw new Error("invalid Access JWT");
  const header = JSON.parse(decoder.decode(fromBase64url(parts[0])));
  const payload = JSON.parse(decoder.decode(fromBase64url(parts[1])));
  if (header.alg !== "RS256") throw new Error("unsupported Access JWT algorithm");
  const certs = await accessCertificates(env);
  const cert = certs.find((item) => item.kid === header.kid);
  if (!cert) throw new Error("Access signing key not found");
  const key = await crypto.subtle.importKey(
    "jwk",
    cert,
    { name: "RSASSA-PKCS1-v1_5", hash: "SHA-256" },
    false,
    ["verify"],
  );
  const valid = await crypto.subtle.verify(
    "RSASSA-PKCS1-v1_5",
    key,
    fromBase64url(parts[2]),
    encoder.encode(`${parts[0]}.${parts[1]}`),
  );
  if (!valid) throw new Error("invalid Access JWT signature");
  if (payload.exp && payload.exp < timestampNow()) throw new Error("Access JWT expired");
  if (payload.iss !== env.ACCESS_TEAM_DOMAIN) throw new Error("Access issuer mismatch");
  const audience = Array.isArray(payload.aud) ? payload.aud : [payload.aud];
  if (!env.ACCESS_AUD || !audience.includes(env.ACCESS_AUD)) {
    throw new Error("Access audience mismatch");
  }
  return payload;
}

async function assertAdmin(request, env) {
  if (env.ADMIN_API_TOKEN &&
      request.headers.get("x-admin-token") === env.ADMIN_API_TOKEN) return;
  await verifyAccessJwt(request, env);
  if (request.method === "POST" &&
      request.headers.get("origin") &&
      request.headers.get("origin") !== new URL(request.url).origin) {
    throw new Error("admin origin mismatch");
  }
}

async function adminGames(env) {
  const rows = await env.DB.prepare(
    "SELECT game_id, game_name, edition, default_capabilities, enabled, created_at " +
    "FROM game_catalog ORDER BY game_name",
  ).all();
  return { games: rows.results || [] };
}

async function adminGrants(env, url) {
  const gameId = url.searchParams.get("game_id");
  const status = url.searchParams.get("status");
  const where = [];
  const values = [];
  if (gameId) { where.push("g.game_id = ?"); values.push(gameId); }
  if (status) { where.push("g.status = ?"); values.push(status); }
  const sql = "SELECT g.id, g.device_id, d.display_name, d.status AS device_status, " +
    "d.release_id, g.game_id, g.game_name, " +
    "g.edition, g.build_family, g.capabilities, g.status, g.requested_at, " +
    "g.approved_at, g.rejected_at, g.revoked_at, " +
    "(SELECT r.request_code FROM activation_requests r WHERE r.grant_id = g.id " +
    " ORDER BY r.created_at DESC LIMIT 1) AS request_code " +
    "FROM game_grants g JOIN devices d ON d.id = g.device_id" +
    (where.length ? ` WHERE ${where.join(" AND ")}` : "") +
    " ORDER BY g.requested_at DESC LIMIT 100";
  const statement = env.DB.prepare(sql);
  const rows = await (values.length ? statement.bind(...values) : statement).all();
  return { grants: rows.results || [] };
}

async function adminDevices(env, url) {
  const status = url.searchParams.get("status");
  const where = [];
  const values = [];
  if (status) { where.push("d.status = ?"); values.push(status); }
  const sql = "SELECT d.id, d.display_name, d.status, d.release_id, d.created_at, " +
    "d.last_seen_at, (SELECT COUNT(*) FROM game_grants g WHERE g.device_id = d.id) " +
    "AS grant_count, (SELECT COUNT(*) FROM game_grants g WHERE g.device_id = d.id " +
    "AND g.status = 'active') AS active_grant_count FROM devices d" +
    (where.length ? ` WHERE ${where.join(" AND ")}` : "") +
    " ORDER BY d.created_at DESC LIMIT 100";
  const statement = env.DB.prepare(sql);
  const rows = await (values.length ? statement.bind(...values) : statement).all();
  return { devices: rows.results || [] };
}

async function adminReleases(env, url) {
  const status = url.searchParams.get("status");
  const where = [];
  const values = [];
  if (status) { where.push("r.status = ?"); values.push(status); }
  const sql = "SELECT r.id, r.status, r.created_at, r.last_seen_at, " +
    "(SELECT COUNT(*) FROM devices d WHERE d.release_id = r.id) AS device_count " +
    "FROM releases r" + (where.length ? ` WHERE ${where.join(" AND ")}` : "") +
    " ORDER BY r.created_at DESC LIMIT 100";
  const statement = env.DB.prepare(sql);
  const rows = await (values.length ? statement.bind(...values) : statement).all();
  return { releases: rows.results || [] };
}

function optionalInteger(value, min, max) {
  if (value == null || value === "") return null;
  const parsed = Number(value);
  return Number.isInteger(parsed) && parsed >= min && parsed <= max
    ? parsed : null;
}

async function adminAudit(env, url) {
  const query = (url.searchParams.get("q") || "").trim().slice(0, 120);
  const action = (url.searchParams.get("action") || "").trim().slice(0, 80);
  const severity = url.searchParams.get("severity") || "";
  const since = optionalInteger(url.searchParams.get("since"), 0, 4102444800);
  const until = optionalInteger(url.searchParams.get("until"), 0, 4102444800);
  const limit = optionalInteger(url.searchParams.get("limit"), 1, 200) || 100;
  const offset = optionalInteger(url.searchParams.get("offset"), 0, 100000) || 0;
  if (severity && severity !== "warning" && severity !== "info") {
    throw new Error("invalid audit severity");
  }

  const severitySql = "CASE WHEN (" +
    "a.action LIKE 'request.%' OR a.action IN (" +
    "'device.blocked','release.blocked','grant.revoked','grant.rejected','grant.deleted')" +
    ") THEN 'warning' ELSE 'info' END";
  const where = [];
  const values = [];
  if (query) {
    where.push("(a.device_id LIKE ? OR a.detail LIKE ? OR a.action LIKE ? " +
      "OR d.display_name LIKE ?)");
    const pattern = `%${query}%`;
    values.push(pattern, pattern, pattern, pattern);
  }
  if (action) { where.push("a.action = ?"); values.push(action); }
  if (severity) { where.push(`${severitySql} = ?`); values.push(severity); }
  if (since != null) { where.push("a.created_at >= ?"); values.push(since); }
  if (until != null) { where.push("a.created_at <= ?"); values.push(until); }
  const whereSql = where.length ? ` WHERE ${where.join(" AND ")}` : "";
  const fromSql = " FROM audit_log a LEFT JOIN devices d ON d.id = a.device_id";

  const countStatement = env.DB.prepare(
    `SELECT COUNT(*) AS count${fromSql}${whereSql}`,
  );
  const rowsStatement = env.DB.prepare(
    `SELECT a.id, a.device_id, d.display_name, a.game_id, a.action, ` +
    `a.detail, a.created_at, ${severitySql} AS severity${fromSql}${whereSql} ` +
    "ORDER BY a.created_at DESC LIMIT ? OFFSET ?",
  );
  const actionsStatement = env.DB.prepare(
    `SELECT a.action, COUNT(*) AS count${fromSql}${whereSql} ` +
    "GROUP BY a.action ORDER BY count DESC, a.action LIMIT 12",
  );
  const severitiesStatement = env.DB.prepare(
    `SELECT ${severitySql} AS severity, COUNT(*) AS count${fromSql}${whereSql} ` +
    "GROUP BY severity ORDER BY severity",
  );
  const bindValues = (values) => values.length ? values : [];
  const [countRows, eventRows, actionRows, severityRows, recent] = await Promise.all([
    countStatement.bind(...bindValues(values)).first(),
    rowsStatement.bind(...values, limit, offset).all(),
    actionsStatement.bind(...bindValues(values)).all(),
    severitiesStatement.bind(...bindValues(values)).all(),
    env.DB.prepare(
      "SELECT COUNT(*) AS total, " +
      "SUM(CASE WHEN action LIKE 'request.%' OR action IN (" +
      "'device.blocked','release.blocked','grant.revoked','grant.rejected','grant.deleted') " +
      "THEN 1 ELSE 0 END) AS warnings " +
      "FROM audit_log WHERE created_at >= ?",
    ).bind(timestampNow() - 86400).first(),
  ]);
  return {
    events: eventRows.results || [],
    total: Number(countRows?.count || 0),
    limit,
    offset,
    actions: actionRows.results || [],
    severities: severityRows.results || [],
    recent24h: {
      total: Number(recent?.total || 0),
      warnings: Number(recent?.warnings || 0),
    },
  };
}

async function adminDeviceAction(env, id, action) {
  if (action !== "block" && action !== "unblock") throw new Error("unknown admin action");
  const device = await env.DB.prepare(
    "SELECT id, display_name, status FROM devices WHERE id = ?",
  ).bind(id).first();
  if (!device) throw new Error("device not found");
  const status = action === "block" ? "blocked" : "active";
  if (device.status !== status) {
    await env.DB.prepare("UPDATE devices SET status = ? WHERE id = ?")
      .bind(status, id).run();
    await audit(env, id, null, `device.${action}ed`, device.display_name);
  }
  return { ok: true, status };
}

async function adminReleaseAction(env, id, action) {
  if (action !== "block" && action !== "unblock") throw new Error("unknown admin action");
  const release = await env.DB.prepare(
    "SELECT id, status FROM releases WHERE id = ?",
  ).bind(id).first();
  if (!release) throw new Error("release not found");
  const status = action === "block" ? "blocked" : "active";
  if (release.status !== status) {
    await env.DB.prepare("UPDATE releases SET status = ? WHERE id = ?")
      .bind(status, id).run();
    await audit(env, null, null, `release.${action}ed`, id);
  }
  return { ok: true, status };
}

async function adminGrantAction(env, id, action, body) {
  const grant = await env.DB.prepare(
    "SELECT g.*, d.display_name FROM game_grants g JOIN devices d ON d.id = g.device_id WHERE g.id = ?",
  ).bind(id).first();
  if (!grant) throw new Error("grant not found");
  const now = timestampNow();
  if (action === "approve") {
    const capabilities = normalizeCapabilities(body.capabilities,
      parseCapabilities((await env.DB.prepare(
        "SELECT default_capabilities FROM game_catalog WHERE game_id = ?",
      ).bind(grant.game_id).first())?.default_capabilities || "[]"));
    if (!capabilities.length) throw new Error("at least one capability required");
    await env.DB.batch([
      env.DB.prepare(
        "UPDATE game_grants SET status = 'active', capabilities = ?, approved_at = ?, " +
        "rejected_at = NULL, revoked_at = NULL WHERE id = ?",
      ).bind(JSON.stringify(capabilities), now, id),
      env.DB.prepare(
        "UPDATE activation_requests SET status = 'approved' " +
        "WHERE grant_id = ? AND status = 'pending'",
      ).bind(id),
    ]);
    await audit(env, grant.device_id, grant.game_id, "grant.approved",
      capabilities.join(","));
  } else if (action === "reject") {
    await env.DB.batch([
      env.DB.prepare(
        "UPDATE game_grants SET status = 'rejected', rejected_at = ? WHERE id = ?",
      ).bind(now, id),
      env.DB.prepare(
        "UPDATE activation_requests SET status = 'rejected' " +
        "WHERE grant_id = ? AND status = 'pending'",
      ).bind(id),
    ]);
    await audit(env, grant.device_id, grant.game_id, "grant.rejected");
  } else if (action === "revoke") {
    // Heartbeats read the grant status directly. Avoid a multi-row session
    // update here: D1 free-plan writes are charged per affected row.
    await env.DB.prepare(
      "UPDATE game_grants SET status = 'revoked', revoked_at = ? WHERE id = ?",
    ).bind(now, id).run();
    await audit(env, grant.device_id, grant.game_id, "grant.revoked");
  } else if (action === "delete") {
    // A revoked grant still occupies the per-device/game unique slot. Deleting
    // frees it for another build family while keeping the device and releases.
    await env.DB.batch([
      env.DB.prepare("DELETE FROM sessions WHERE grant_id = ?").bind(id),
      env.DB.prepare("DELETE FROM activation_requests WHERE grant_id = ?").bind(id),
      env.DB.prepare("DELETE FROM game_grants WHERE id = ?").bind(id),
    ]);
    await audit(env, grant.device_id, grant.game_id, "grant.deleted",
      `${grant.build_family} · ${grant.id}`);
  } else {
    throw new Error("unknown admin action");
  }
  return { ok: true };
}

function adminHtml() {
  return `<!doctype html>
<html lang="zh-Hans">
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Hermit LAN 授权</title>
<style>
:root{color-scheme:light dark;font:15px/1.45 -apple-system,BlinkMacSystemFont,"Segoe UI",sans-serif}
body{margin:0;background:#f4f5f7;color:#1c1e21}
header{background:#20252b;color:#fff;padding:18px 24px}
main{max-width:1280px;margin:24px auto;padding:0 20px}
h2{font-size:17px;margin:28px 0 10px}
.toolbar{display:flex;gap:10px;flex-wrap:wrap;margin-bottom:18px}
select,button,input{font:inherit;padding:7px 10px;border:1px solid #b8bec7;border-radius:6px;background:canvas;color:canvastext}
button{cursor:pointer}button.primary{background:#1769aa;color:#fff;border-color:#1769aa}
button.danger{color:#b42318;border-color:#d92d20}
table{width:100%;border-collapse:collapse;background:canvas}
th,td{text-align:left;padding:10px;border-bottom:1px solid #d9dde3;vertical-align:top}
th{font-size:12px;text-transform:uppercase;letter-spacing:.04em;color:#667085}
.status{font-weight:600}.pending{color:#9a6700}.active{color:#147d3f}.revoked,.rejected,.blocked{color:#b42318}
.mono{font-family:ui-monospace,SFMono-Regular,Menlo,monospace;font-size:12px;word-break:break-all}
.actions{display:flex;gap:6px;flex-wrap:wrap}.caps{display:flex;gap:10px;flex-wrap:wrap;font-size:13px}
.muted{color:#667085;font-size:12px}
.warning{color:#b54708}.info{color:#175cd3}
#auditSummary{margin:10px 0;min-height:20px}
@media(prefers-color-scheme:dark){body{background:#16181c}header{background:#0e1013}th,td{border-color:#343943}}
</style>
<header><strong>Hermit LAN 授权</strong> · 按设备 × 游戏独立审批</header>
<main>
<div class="toolbar">
  <select id="game"><option value="">全部游戏</option></select>
  <select id="status"><option value="pending">待审批</option><option value="active">已授权</option><option value="rejected">已拒绝</option><option value="revoked">已撤销</option><option value="">全部状态</option></select>
  <button id="refresh">刷新</button>
</div>
<h2>游戏授权</h2>
<table><thead><tr><th>申请码 / 设备</th><th>游戏</th><th>构建</th><th>状态</th><th>能力</th><th>操作</th></tr></thead><tbody id="rows"><tr><td colspan="6">加载中…</td></tr></tbody></table>
<h2>设备</h2>
<table><thead><tr><th>设备</th><th>发布版本</th><th>授权数</th><th>状态</th><th>最近出现</th><th>操作</th></tr></thead><tbody id="devices"><tr><td colspan="6">加载中…</td></tr></tbody></table>
<h2>发布版本</h2>
<table><thead><tr><th>Release ID</th><th>设备数</th><th>登记时间</th><th>最近出现</th><th>状态</th><th>操作</th></tr></thead><tbody id="releases"><tr><td colspan="6">加载中…</td></tr></tbody></table>
<h2>审计日志</h2>
<div class="toolbar">
  <input id="auditQuery" placeholder="设备码、设备名、动作或详情" style="min-width:260px">
  <select id="auditAction">
    <option value="">全部动作</option>
    <option value="request.signature_rejected">签名失败</option>
    <option value="request.rate_limited">请求限流</option>
    <option value="request.nonce_replayed">nonce 重放</option>
    <option value="request.device_blocked">已封锁设备请求</option>
    <option value="request.release_blocked">已封锁 Release 请求</option>
    <option value="grant.approved">批准授权</option>
    <option value="grant.rejected">拒绝授权</option>
    <option value="grant.revoked">撤销授权</option>
    <option value="grant.deleted">删除授权</option>
    <option value="device.registered">设备注册</option>
    <option value="device.blocked">封锁设备</option>
    <option value="device.unblocked">解除设备封锁</option>
    <option value="release.blocked">封锁 Release</option>
    <option value="release.unblocked">解除 Release 封锁</option>
    <option value="session.started">创建 Session</option>
  </select>
  <select id="auditSeverity"><option value="">全部级别</option><option value="warning">安全事件</option><option value="info">普通记录</option></select>
  <select id="auditRange"><option value="86400">最近 24 小时</option><option value="604800" selected>最近 7 天</option><option value="2592000">最近 30 天</option><option value="7776000">最近 90 天</option><option value="">全部时间</option></select>
  <button id="auditSearch">查询</button>
  <button id="auditPrev">上一页</button>
  <button id="auditNext">下一页</button>
</div>
<div id="auditSummary" class="muted">加载中…</div>
<table><thead><tr><th>时间</th><th>级别</th><th>动作</th><th>设备 / 游戏</th><th>详情</th></tr></thead><tbody id="auditRows"><tr><td colspan="5">加载中…</td></tr></tbody></table>
</main>
<script>
const games=document.querySelector("#game"),status=document.querySelector("#status"),rows=document.querySelector("#rows"),devices=document.querySelector("#devices"),releases=document.querySelector("#releases"),auditRows=document.querySelector("#auditRows"),auditSummary=document.querySelector("#auditSummary"),auditQuery=document.querySelector("#auditQuery"),auditAction=document.querySelector("#auditAction"),auditSeverity=document.querySelector("#auditSeverity"),auditRange=document.querySelector("#auditRange"),auditPrev=document.querySelector("#auditPrev"),auditNext=document.querySelector("#auditNext");
const esc=s=>String(s??"").replace(/[&<>"']/g,c=>({"&":"&amp;","<":"&lt;",">":"&gt;",'"':"&quot;","'":"&#39;"}[c]));
const capabilityNames={"direct-lan":"局域网","eglantine-room-v1":"公共房间 / 直接连接","nextendo-v1":"Nextendo 联机"};
const stateNames={pending:"待审批",active:"已授权",rejected:"已拒绝",revoked:"已撤销",blocked:"已封锁"};
const actionNames={"request.signature_rejected":"签名验证失败","request.rate_limited":"请求限流","request.nonce_replayed":"nonce 重放","request.device_blocked":"已封锁设备请求","request.release_blocked":"已封锁 Release 请求","grant.approved":"批准授权","grant.rejected":"拒绝授权","grant.revoked":"撤销授权","grant.deleted":"删除授权","device.registered":"设备注册","device.blocked":"封锁设备","device.unblocked":"解除设备封锁","release.registered":"登记 Release","release.blocked":"封锁 Release","release.unblocked":"解除 Release 封锁","session.started":"创建 Session","game.requested":"提交授权申请","game.request-renewed":"续签授权申请"};
const timeText=v=>v?new Date(Number(v)*1000).toLocaleString():"—";
const stateText=v=>stateNames[v]||v;
const actionText=v=>actionNames[v]||v;
let auditOffset=0,auditLimit=100,auditTotal=0;
async function api(path,options={}){const r=await fetch(path,{credentials:"same-origin",...options,headers:{"content-type":"application/json",...(options.headers||{})}});const j=await r.json();if(!r.ok)throw new Error(j.error||r.status);return j}
async function loadGames(){const j=await api("/admin/api/games");for(const g of j.games){const o=document.createElement("option");o.value=g.game_id;o.textContent=g.game_name+(g.enabled?"":"（未启用）");games.append(o)}}
function caps(row){let a=[];try{a=JSON.parse(row.capabilities)}catch{};return a}
async function loadGrants(){rows.innerHTML='<tr><td colspan="6">加载中…</td></tr>';try{const q=new URLSearchParams();if(games.value)q.set("game_id",games.value);if(status.value)q.set("status",status.value);const j=await api("/admin/api/grants?"+q);if(!j.grants.length){rows.innerHTML='<tr><td colspan="6">没有记录</td></tr>';return}rows.innerHTML=j.grants.map(g=>{const c=caps(g);const checks=Object.entries(capabilityNames).map(([x,label])=>'<label><input type="checkbox" data-cap="'+x+'" '+(c.includes(x)?"checked":"")+'> '+label+'</label>').join("");const deviceState='<span class="status '+esc(g.device_status)+'">'+esc(stateText(g.device_status))+'</span>';return '<tr><td><span class="mono">'+esc(g.request_code||g.id)+'</span><br>'+esc(g.display_name)+' '+deviceState+'<br><span class="mono">'+esc(g.device_id)+'</span></td><td>'+esc(g.game_name)+'<br><span class="mono">'+esc(g.game_id)+'</span></td><td><span class="mono">'+esc(g.build_family)+'</span></td><td><span class="status '+esc(g.status)+'">'+esc(stateText(g.status))+'</span></td><td><div class="caps">'+checks+'</div></td><td><div class="actions"><button class="primary" data-action="approve" data-id="'+esc(g.id)+'">允许</button><button class="danger" data-action="reject" data-id="'+esc(g.id)+'">拒绝</button><button class="danger" data-action="revoke" data-id="'+esc(g.id)+'">撤销</button><button class="danger" data-action="delete" data-id="'+esc(g.id)+'">删除授权</button></div></td></tr>'}).join("")}catch(e){rows.innerHTML='<tr><td colspan="6">'+esc(e.message)+'</td></tr>'}}
async function loadDevices(){devices.innerHTML='<tr><td colspan="6">加载中…</td></tr>';try{const j=await api("/admin/api/devices");if(!j.devices.length){devices.innerHTML='<tr><td colspan="6">没有设备</td></tr>';return}devices.innerHTML=j.devices.map(d=>'<tr><td>'+esc(d.display_name)+'<br><span class="mono">'+esc(d.id)+'</span></td><td><span class="mono">'+esc(d.release_id||"—")+'</span></td><td>'+esc(d.active_grant_count)+' / '+esc(d.grant_count)+'</td><td><span class="status '+esc(d.status)+'">'+esc(stateText(d.status))+'</span></td><td>'+esc(timeText(d.last_seen_at))+'</td><td><div class="actions"><button class="'+(d.status==="active"?"danger":"primary")+'" data-device-action="'+(d.status==="active"?"block":"unblock")+'" data-id="'+esc(d.id)+'">'+(d.status==="active"?"封锁":"解除封锁")+'</button></div></td></tr>').join("")}catch(e){devices.innerHTML='<tr><td colspan="6">'+esc(e.message)+'</td></tr>'}}
async function loadReleases(){releases.innerHTML='<tr><td colspan="6">加载中…</td></tr>';try{const j=await api("/admin/api/releases");if(!j.releases.length){releases.innerHTML='<tr><td colspan="6">没有发布版本</td></tr>';return}releases.innerHTML=j.releases.map(r=>'<tr><td><span class="mono">'+esc(r.id)+'</span></td><td>'+esc(r.device_count)+'</td><td>'+esc(timeText(r.created_at))+'</td><td>'+esc(timeText(r.last_seen_at))+'</td><td><span class="status '+esc(r.status)+'">'+esc(stateText(r.status))+'</span></td><td><div class="actions"><button class="'+(r.status==="active"?"danger":"primary")+'" data-release-action="'+(r.status==="active"?"block":"unblock")+'" data-id="'+esc(r.id)+'">'+(r.status==="active"?"封锁":"解除封锁")+'</button></div></td></tr>').join("")}catch(e){releases.innerHTML='<tr><td colspan="6">'+esc(e.message)+'</td></tr>'}}
async function loadAudit(offset=0){auditRows.innerHTML='<tr><td colspan="5">加载中…</td></tr>';try{const q=new URLSearchParams();if(auditQuery.value.trim())q.set("q",auditQuery.value.trim());if(auditAction.value)q.set("action",auditAction.value);if(auditSeverity.value)q.set("severity",auditSeverity.value);if(auditRange.value)q.set("since",String(Math.floor(Date.now()/1000)-Number(auditRange.value)));q.set("limit",String(auditLimit));q.set("offset",String(offset));const j=await api("/admin/api/audit?"+q);auditOffset=offset;auditTotal=j.total;const top=(j.actions||[]).slice(0,5).map(a=>actionText(a.action)+" "+a.count).join(" · ");auditSummary.textContent="筛选结果 "+j.total+" 条 · 近 24 小时安全事件 "+j.recent24h.warnings+" / "+j.recent24h.total+(top?" · "+top:"");if(!j.events.length){auditRows.innerHTML='<tr><td colspan="5">没有记录</td></tr>'}else{auditRows.innerHTML=j.events.map(e=>'<tr><td>'+esc(timeText(e.created_at))+'</td><td><span class="status '+esc(e.severity)+'">'+(e.severity==="warning"?"安全事件":"普通")+'</span></td><td>'+esc(actionText(e.action))+'<br><span class="mono">'+esc(e.action)+'</span></td><td>'+esc(e.display_name||"—")+'<br><span class="mono">'+esc(e.device_id||"—")+'</span><br><span class="mono">'+esc(e.game_id||"")+'</span></td><td>'+esc(e.detail||"")+'</td></tr>').join("")}auditPrev.disabled=offset<=0;auditNext.disabled=offset+auditLimit>=auditTotal}catch(e){auditSummary.textContent=e.message;auditRows.innerHTML='<tr><td colspan="5">'+esc(e.message)+'</td></tr>'}}
async function loadAll(){await Promise.all([loadGrants(),loadDevices(),loadReleases(),loadAudit(0)])}
rows.addEventListener("click",async e=>{const b=e.target.closest("button[data-action]");if(!b)return;const tr=b.closest("tr");const selected=[...tr.querySelectorAll("input[data-cap]:checked")].map(x=>x.dataset.cap);if(b.dataset.action==="approve"&&!selected.length){alert("至少选择一项能力");return}const game=tr.children[1].innerText.split("\\n")[0];const warning=b.dataset.action==="delete"?"删除这台设备的 "+game+" 授权？会同时删除该授权的所有会话和申请记录，但保留设备身份。":" "+b.textContent+"这台设备的 "+game+"？";if(!confirm(warning))return;b.disabled=true;try{await api("/admin/api/grants/"+encodeURIComponent(b.dataset.id)+"/"+b.dataset.action,{method:"POST",body:JSON.stringify({capabilities:selected})});await loadAll()}catch(err){alert(err.message);b.disabled=false}});
devices.addEventListener("click",async e=>{const b=e.target.closest("button[data-device-action]");if(!b)return;if(!confirm(b.textContent+"此设备？封锁后会立即拒绝新请求，并最迟在下一轮心跳断开联机。"))return;b.disabled=true;try{await api("/admin/api/devices/"+encodeURIComponent(b.dataset.id)+"/"+b.dataset.deviceAction,{method:"POST"});await loadAll()}catch(err){alert(err.message);b.disabled=false}});
releases.addEventListener("click",async e=>{const b=e.target.closest("button[data-release-action]");if(!b)return;if(!confirm(b.textContent+"此发布版本？该版本的新请求和心跳都会被拒绝。"))return;b.disabled=true;try{await api("/admin/api/releases/"+encodeURIComponent(b.dataset.id)+"/"+b.dataset.releaseAction,{method:"POST"});await loadAll()}catch(err){alert(err.message);b.disabled=false}});
document.querySelector("#auditSearch").onclick=()=>loadAudit(0);auditPrev.onclick=()=>loadAudit(Math.max(0,auditOffset-auditLimit));auditNext.onclick=()=>loadAudit(auditOffset+auditLimit);auditQuery.addEventListener("keydown",e=>{if(e.key==="Enter")loadAudit(0)});auditAction.onchange=()=>loadAudit(0);auditSeverity.onchange=()=>loadAudit(0);auditRange.onchange=()=>loadAudit(0);
document.querySelector("#refresh").onclick=loadAll;games.onchange=loadGrants;status.onchange=loadGrants;loadGames().then(loadAll).catch(e=>rows.innerHTML='<tr><td colspan="6">'+esc(e.message)+'</td></tr>');
</script>`;
}

async function handleAdmin(request, env, url) {
  await assertAdmin(request, env);
  if (url.pathname === "/admin" || url.pathname === "/admin/") {
    return new Response(adminHtml(), {
      headers: { "content-type": "text/html; charset=utf-8", "cache-control": "no-store" },
    });
  }
  if (request.method === "GET" && url.pathname === "/admin/api/games") {
    return responseJson(await adminGames(env));
  }
  if (request.method === "GET" && url.pathname === "/admin/api/grants") {
    return responseJson(await adminGrants(env, url));
  }
  if (request.method === "GET" && url.pathname === "/admin/api/devices") {
    return responseJson(await adminDevices(env, url));
  }
  if (request.method === "GET" && url.pathname === "/admin/api/releases") {
    return responseJson(await adminReleases(env, url));
  }
  if (request.method === "GET" && url.pathname === "/admin/api/audit") {
    return responseJson(await adminAudit(env, url));
  }
  const deviceMatch = url.pathname.match(/^\/admin\/api\/devices\/([^/]+)\/(block|unblock)$/);
  if (request.method === "POST" && deviceMatch) {
    return responseJson(await adminDeviceAction(
      env, decodeURIComponent(deviceMatch[1]), deviceMatch[2],
    ));
  }
  const releaseMatch = url.pathname.match(/^\/admin\/api\/releases\/([^/]+)\/(block|unblock)$/);
  if (request.method === "POST" && releaseMatch) {
    return responseJson(await adminReleaseAction(
      env, decodeURIComponent(releaseMatch[1]), releaseMatch[2],
    ));
  }
  const match = url.pathname.match(/^\/admin\/api\/grants\/([^/]+)\/(approve|reject|revoke|delete)$/);
  if (request.method === "POST" && match) {
    const body = await readJson(request);
    return responseJson(await adminGrantAction(env, decodeURIComponent(match[1]), match[2], body));
  }
  return responseError("not found", 404);
}

async function cleanupExpiredData(env) {
  const now = timestampNow();
  const deleted = {};
  const statements = [
    ["sessions", env.DB.prepare(
      "DELETE FROM sessions WHERE id IN (" +
      "SELECT id FROM sessions WHERE expires_at < ? LIMIT 500)",
    ).bind(now - 7 * 86400)],
    ["nonces", env.DB.prepare(
      "DELETE FROM request_nonces WHERE nonce_hash IN (" +
      "SELECT nonce_hash FROM request_nonces WHERE expires_at < ? LIMIT 2000)",
    ).bind(now)],
    ["requests", env.DB.prepare(
      "DELETE FROM activation_requests WHERE id IN (" +
      "SELECT id FROM activation_requests WHERE " +
      "(status <> 'pending' AND created_at < ?) OR " +
      "(status = 'pending' AND expires_at < ?) LIMIT 500)",
    ).bind(now - 30 * 86400, now - 30 * 86400)],
    ["audit", env.DB.prepare(
      "DELETE FROM audit_log WHERE id IN (" +
      "SELECT id FROM audit_log WHERE created_at < ? " +
      "AND action NOT LIKE 'request.%' AND action NOT IN (" +
      "'device.registered','device.blocked','device.unblocked'," +
      "'release.registered','release.blocked','release.unblocked','grant.revoked','grant.deleted') LIMIT 500)",
    ).bind(now - 90 * 86400)],
    ["securityAudit", env.DB.prepare(
      "DELETE FROM audit_log WHERE id IN (" +
      "SELECT id FROM audit_log WHERE created_at < ? AND (action LIKE 'request.%' OR action IN (" +
      "'device.registered','device.blocked','device.unblocked'," +
      "'release.registered','release.blocked','release.unblocked','grant.revoked','grant.deleted')) LIMIT 500)",
    ).bind(now - 365 * 86400)],
  ];
  for (const [name, statement] of statements) {
    const result = await statement.run();
    deleted[name] = Number(result.meta?.changes || 0);
  }
  console.log(JSON.stringify({ event: "scheduled_cleanup", ...deleted }));
  return deleted;
}

export default {
  async fetch(request, env) {
    if (request.method === "OPTIONS") return new Response(null, { status: 204, headers: corsHeaders() });
    const url = new URL(request.url);
    let body = null;
    try {
      if (url.pathname.startsWith("/admin")) return await handleAdmin(request, env, url);
      if (request.method !== "POST") return responseError("method not allowed", 405);
      body = await readJson(request);
      if (url.pathname === "/v1/device/challenge") {
        return responseJson(await deviceChallenge(env, body));
      }
      if (url.pathname === "/v1/device/register") return responseJson(await registerDevice(env, body));
      if (url.pathname === "/v1/game/request") return responseJson(await requestGame(env, body));
      if (url.pathname === "/v1/game/status") return responseJson(await gameStatus(env, body));
      if (url.pathname === "/v1/session/start") return responseJson(await startSession(env, body));
      if (url.pathname === "/v1/session/heartbeat") return responseJson(await heartbeat(env, body));
      return responseError("not found", 404);
    } catch (error) {
      console.log(JSON.stringify({ event: "request_error", path: url.pathname,
        message: error instanceof Error ? error.message : String(error) }));
      const known = error instanceof SyntaxError ? "invalid JSON" :
        error instanceof Error ? error.message : "request failed";
      const status = /rate limit/.test(known) ? 429 :
        /nonce already used/.test(known) ? 409 :
        /Access|signature|blocked|grant|mismatch/.test(known) ? 403 : 400;
      await auditRejectedRequest(env, request, url, body, known);
      return responseError(known, status);
    }
  },
  async scheduled(_controller, env, _ctx) {
    await cleanupExpiredData(env);
  },
};
