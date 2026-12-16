// Session tokens: base64url(JSON claims) + "." + base64url(HMAC-SHA256).
// The Worker issues one after Mojang confirms who the player is, so the
// player's Minecraft token is only ever sent once and never stored.

export interface Claims {
  uuid: string; // Minecraft UUID, 32 hex characters, no dashes
  name: string; // Minecraft username at sign-in time
  exp: number; // expiry, seconds since the epoch
}

export const TOKEN_LIFETIME_SECONDS = 30 * 24 * 60 * 60;

const encoder = new TextEncoder();

function toBase64Url(bytes: Uint8Array): string {
  let binary = "";
  for (const b of bytes) binary += String.fromCharCode(b);
  return btoa(binary).replace(/\+/g, "-").replace(/\//g, "_").replace(/=+$/, "");
}

function fromBase64Url(text: string): Uint8Array | null {
  if (!/^[A-Za-z0-9_-]*$/.test(text)) return null;
  const padded = text.replace(/-/g, "+").replace(/_/g, "/") + "===".slice((text.length + 3) % 4);
  try {
    const binary = atob(padded);
    const out = new Uint8Array(binary.length);
    for (let i = 0; i < binary.length; i++) out[i] = binary.charCodeAt(i);
    return out;
  } catch {
    return null;
  }
}

async function key(secret: string): Promise<CryptoKey> {
  return crypto.subtle.importKey("raw", encoder.encode(secret), { name: "HMAC", hash: "SHA-256" }, false, [
    "sign",
    "verify",
  ]);
}

export async function signToken(claims: Claims, secret: string): Promise<string> {
  const body = toBase64Url(encoder.encode(JSON.stringify(claims)));
  const sig = new Uint8Array(await crypto.subtle.sign("HMAC", await key(secret), encoder.encode(body)));
  return `${body}.${toBase64Url(sig)}`;
}

export async function verifyToken(token: string, secret: string, nowSeconds: number): Promise<Claims | null> {
  if (token.length > 1024) return null;
  const parts = token.split(".");
  if (parts.length !== 2) return null;
  const [body, sigText] = parts;
  const sig = fromBase64Url(sigText);
  if (!sig) return null;
  const ok = await crypto.subtle.verify("HMAC", await key(secret), sig, encoder.encode(body));
  if (!ok) return null;
  const raw = fromBase64Url(body);
  if (!raw) return null;
  let claims: unknown;
  try {
    claims = JSON.parse(new TextDecoder().decode(raw));
  } catch {
    return null;
  }
  if (!isClaims(claims)) return null;
  if (claims.exp <= nowSeconds) return null;
  return claims;
}

function isClaims(v: unknown): v is Claims {
  if (typeof v !== "object" || v === null) return false;
  const c = v as Record<string, unknown>;
  return (
    typeof c.uuid === "string" &&
    /^[0-9a-f]{32}$/.test(c.uuid) &&
    typeof c.name === "string" &&
    isValidName(c.name) &&
    typeof c.exp === "number"
  );
}

/** Minecraft Java usernames: 3 to 16 letters, digits or underscores. */
export function isValidName(name: string): boolean {
  return /^[A-Za-z0-9_]{3,16}$/.test(name);
}
