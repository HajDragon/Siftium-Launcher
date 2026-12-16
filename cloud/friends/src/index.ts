import { TOKEN_LIFETIME_SECONDS, isValidName, signToken, verifyToken } from "./token";

export { FriendsHub } from "./hub";

export interface Env {
  HUB: DurableObjectNamespace;
  SESSION_SECRET: string;
  /** Only for local tests: "1" enables POST /auth/dev, which skips Mojang. Never set it in production. */
  DEV_AUTH?: string;
}

const MOJANG_PROFILE = "https://api.minecraftservices.com/minecraft/profile";

function json(body: unknown, status = 200): Response {
  return new Response(JSON.stringify(body), {
    status,
    headers: { "Content-Type": "application/json", "Cache-Control": "no-store" },
  });
}

function secretOf(env: Env): string | null {
  return env.SESSION_SECRET && env.SESSION_SECRET.length >= 32 ? env.SESSION_SECRET : null;
}

async function issue(env: Env, uuid: string, name: string): Promise<Response> {
  const secret = secretOf(env);
  if (!secret) return json({ error: "server_not_configured" }, 500);
  const exp = Math.floor(Date.now() / 1000) + TOKEN_LIFETIME_SECONDS;
  const token = await signToken({ uuid, name, exp }, secret);
  return json({ token, uuid, name, exp });
}

/**
 * POST /auth {"accessToken": "<Minecraft access token>"}
 * Asks Mojang who owns the token, then returns our own session token.
 * The Minecraft token is not stored or logged.
 */
async function auth(request: Request, env: Env): Promise<Response> {
  let body: unknown;
  try {
    body = await request.json();
  } catch {
    return json({ error: "bad_request" }, 400);
  }
  const accessToken = (body as { accessToken?: unknown })?.accessToken;
  if (typeof accessToken !== "string" || accessToken.length < 16 || accessToken.length > 4096) {
    return json({ error: "bad_request" }, 400);
  }

  const res = await fetch(MOJANG_PROFILE, { headers: { Authorization: `Bearer ${accessToken}` } });
  if (res.status === 401 || res.status === 403) return json({ error: "invalid_minecraft_token" }, 401);
  if (res.status === 404) return json({ error: "no_minecraft_profile" }, 403);
  if (!res.ok) return json({ error: "mojang_unavailable" }, 502);

  const profile = (await res.json()) as { id?: unknown; name?: unknown };
  if (typeof profile.id !== "string" || !/^[0-9a-f]{32}$/.test(profile.id) || typeof profile.name !== "string" || !isValidName(profile.name)) {
    return json({ error: "mojang_unavailable" }, 502);
  }
  return issue(env, profile.id, profile.name);
}

/** GET /ws with "Authorization: Bearer <session token>": opens the friends socket. */
async function connect(request: Request, env: Env): Promise<Response> {
  if (request.headers.get("Upgrade") !== "websocket") return json({ error: "expected_websocket" }, 426);
  const secret = secretOf(env);
  if (!secret) return json({ error: "server_not_configured" }, 500);

  const header = request.headers.get("Authorization") ?? "";
  const token = header.startsWith("Bearer ") ? header.slice(7) : "";
  const claims = await verifyToken(token, secret, Math.floor(Date.now() / 1000));
  if (!claims) return json({ error: "invalid_session" }, 401);

  // A fresh request, so a client can never pass its own identity headers through.
  const headers = new Headers({
    Upgrade: "websocket",
    "X-Siftium-Uuid": claims.uuid,
    "X-Siftium-Name": claims.name,
  });
  const hub = env.HUB.get(env.HUB.idFromName("global"));
  return hub.fetch("https://hub/ws", { headers });
}

export default {
  async fetch(request: Request, env: Env): Promise<Response> {
    const url = new URL(request.url);
    if (url.pathname === "/auth" && request.method === "POST") return auth(request, env);
    if (url.pathname === "/ws" && request.method === "GET") return connect(request, env);
    if (url.pathname === "/auth/dev" && request.method === "POST" && env.DEV_AUTH === "1") {
      // Local testing only: sign in as any name with a made-up UUID.
      const name = new URL(request.url).searchParams.get("name") ?? "";
      if (!isValidName(name)) return json({ error: "bad_request" }, 400);
      const digest = new Uint8Array(await crypto.subtle.digest("SHA-256", new TextEncoder().encode(name.toLowerCase())));
      const uuid = Array.from(digest.slice(0, 16), (b) => b.toString(16).padStart(2, "0")).join("");
      return issue(env, uuid, name);
    }
    if (url.pathname === "/" && request.method === "GET") return json({ service: "siftium-friends", ok: true });
    return json({ error: "not_found" }, 404);
  },
} satisfies ExportedHandler<Env>;
