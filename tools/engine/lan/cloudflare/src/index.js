const UPSTREAM = "https://api.ynet-fun.xyz/lobby";
const CACHE_SECONDS = 25;

const cors = {
  "access-control-allow-origin": "*",
  "access-control-allow-methods": "GET, HEAD, OPTIONS",
  "access-control-allow-headers": "api-version",
};

export default {
  async fetch(request) {
    if (request.method === "OPTIONS") {
      return new Response(null, { status: 204, headers: cors });
    }
    if (request.method !== "GET" && request.method !== "HEAD") {
      return new Response("method not allowed\n", {
        status: 405,
        headers: { ...cors, allow: "GET, HEAD, OPTIONS" },
      });
    }

    const url = new URL(request.url);
    const key = new Request(`${url.origin}/lobby`, { method: "GET" });
    const cache = caches.default;
    let response = await cache.match(key);
    if (!response) {
      const upstream = await fetch(UPSTREAM, {
        headers: { "api-version": "1" },
        cf: { cacheTtl: CACHE_SECONDS, cacheEverything: true },
      });
      if (!upstream.ok) {
        return new Response("lobby temporarily unavailable\n", {
          status: 502,
          headers: { ...cors, "cache-control": "no-store" },
        });
      }
      const headers = new Headers(upstream.headers);
      headers.set("cache-control", `public, max-age=${CACHE_SECONDS}`);
      headers.set("content-type", "application/json; charset=utf-8");
      headers.set("x-lobby-cache", "miss");
      for (const [name, value] of Object.entries(cors)) headers.set(name, value);
      response = new Response(upstream.body, {
        status: upstream.status,
        statusText: upstream.statusText,
        headers,
      });
      await cache.put(key, response.clone());
    } else {
      response = new Response(response.body, response);
      response.headers.set("x-lobby-cache", "hit");
      for (const [name, value] of Object.entries(cors)) response.headers.set(name, value);
    }
    if (request.method === "HEAD") {
      return new Response(null, { status: response.status, headers: response.headers });
    }
    return response;
  },
};
