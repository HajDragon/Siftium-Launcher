import { type Claims, TOKEN_LIFETIME_SECONDS, isGamertag, isValidName, isXuid, signToken, verifyToken } from "./token";

export { FriendsHub } from "./hub";

export interface Env {
  HUB: DurableObjectNamespace;
  SESSION_SECRET: string;
  /** Only for local tests: "1" enables POST /auth/dev, which skips Xbox Live. Never set it in production. */
  DEV_AUTH?: string;
}

const XBOX_PROFILE =
  "https://profile.xboxlive.com/users/me/profile/settings?settings=Gamertag,UniqueModernGamertag";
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

async function issue(env: Env, who: Omit<Claims, "exp" | "name">): Promise<Response> {
  const secret = secretOf(env);
  if (!secret) return json({ error: "server_not_configured" }, 500);
  const exp = Math.floor(Date.now() / 1000) + TOKEN_LIFETIME_SECONDS;
  const claims: Claims = { ...who, name: who.java || who.gamertag, exp };
  const token = await signToken(claims, secret);
  return json({ token, uuid: claims.id, name: claims.name, exp });
}

function tokenText(v: unknown, max: number): v is string {
  return typeof v === "string" && v.length >= 16 && v.length <= max && /^[\x21-\x7e]+$/.test(v);
}

/** Reads the payload of a JWT without checking it; only used on tokens Mojang already accepted. */
function jwtPayload(token: string): Record<string, unknown> | null {
  const part = token.split(".")[1];
  if (!part) return null;
  try {
    const text = atob(part.replace(/-/g, "+").replace(/_/g, "/") + "===".slice((part.length + 3) % 4));
    const v = JSON.parse(text);
    return typeof v === "object" && v !== null ? v : null;
  } catch {
    return null;
  }
}

/**
 * POST /auth {"xboxToken": "<XSTS token for http://xboxlive.com>", "userHash": "<uhs>",
 *             "accessToken": "<Minecraft access token, optional>"}
 * Xbox Live says who the player is (XUID and gamertag), so accounts without
 * Minecraft: Java Edition can use Friends too. When the Minecraft token has a
 * Java profile, its name is shown instead of the gamertag. No token is stored
 * or logged.
 */
async function auth(request: Request, env: Env): Promise<Response> {
  let body: Record<string, unknown>;
  try {
    const v = await request.json();
    if (typeof v !== "object" || v === null) throw new Error();
    body = v as Record<string, unknown>;
  } catch {
    return json({ error: "bad_request" }, 400);
  }
  const { xboxToken, userHash, accessToken } = body;
  if (!tokenText(xboxToken, 8192) || typeof userHash !== "string" || !/^[0-9]{1,40}$/.test(userHash)) {
    return json({ error: "bad_request" }, 400);
  }
  if (accessToken !== undefined && accessToken !== "" && !tokenText(accessToken, 8192)) {
    return json({ error: "bad_request" }, 400);
  }

  // 1. Who is this? Xbox Live answers only for a genuine, unexpired token.
  const xres = await fetch(XBOX_PROFILE, {
    headers: {
      Authorization: `XBL3.0 x=${userHash};${xboxToken}`,
      "x-xbl-contract-version": "3",
      Accept: "application/json",
    },
  });
  if (xres.status === 401 || xres.status === 403) return json({ error: "invalid_xbox_token" }, 401);
  if (!xres.ok) return json({ error: "xbox_unavailable" }, 502);
  let xuid: unknown;
  const settings: Record<string, string> = {};
  try {
    const xprofile = (await xres.json()) as { profileUsers?: { id?: unknown; settings?: { id?: unknown; value?: unknown }[] }[] };
    const user = xprofile.profileUsers?.[0];
    xuid = user?.id;
    for (const s of user?.settings ?? []) {
      if (typeof s.id === "string" && typeof s.value === "string") settings[s.id] = s.value.trim();
    }
  } catch {
    return json({ error: "xbox_unavailable" }, 502);
  }
  const classic = settings["Gamertag"] ?? "";
  const gamertag = settings["UniqueModernGamertag"] || classic;
  if (!isXuid(xuid) || !isGamertag(gamertag) || (classic !== "" && !isGamertag(classic))) {
    return json({ error: "xbox_unavailable" }, 502);
  }

  // 2. Optional: the Java Edition name, from the same account.
  let java = "";
  if (typeof accessToken === "string" && accessToken !== "") {
    const res = await fetch(MOJANG_PROFILE, { headers: { Authorization: `Bearer ${accessToken}` } });
    if (res.status === 401 || res.status === 403) return json({ error: "invalid_minecraft_token" }, 401);
    if (res.ok) {
      // Mojang accepted the token, so its payload is genuine: it must be the same Xbox account.
      const owner = jwtPayload(accessToken)?.xuid;
      if (owner !== undefined && owner !== xuid) return json({ error: "account_mismatch" }, 403);
      const profile = (await res.json().catch(() => ({}))) as { name?: unknown };
      if (typeof profile.name === "string" && isValidName(profile.name)) java = profile.name;
    }
    // 404 means no Java profile, which is fine. Any other answer: carry on without the name.
  }

  return issue(env, { id: xuid, gamertag, classic: classic === gamertag ? "" : classic, java });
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

  // A fresh request, so a client can never pass its own identity headers
  // through. Gamertags can hold any script, so the identity travels as JSON.
  const headers = new Headers({
    Upgrade: "websocket",
    "X-Siftium-Identity": encodeURIComponent(
      JSON.stringify({ id: claims.id, gamertag: claims.gamertag, classic: claims.classic, java: claims.java }),
    ),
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
      // Local testing only: sign in as any gamertag with a made-up XUID.
      // ?java=1 also gives the player that name as a Java name.
      const name = url.searchParams.get("name") ?? "";
      if (!isGamertag(name)) return json({ error: "bad_request" }, 400);
      const digest = new Uint8Array(await crypto.subtle.digest("SHA-256", new TextEncoder().encode(name.toLowerCase())));
      const xuid = "25" + Array.from(digest.slice(0, 6), (b) => String(b).padStart(3, "0")).join("").slice(0, 14);
      const java = url.searchParams.get("java") === "1" && isValidName(name) ? name : "";
      return issue(env, { id: xuid, gamertag: name, classic: "", java });
    }
    if (url.pathname === "/" && request.method === "GET") return json({ service: "siftium-friends", ok: true });
    return json({ error: "not_found" }, 404);
  },
} satisfies ExportedHandler<Env>;
