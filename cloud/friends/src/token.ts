// Session tokens: base64url(JSON claims) + "." + base64url(HMAC-SHA256).
// The Worker issues one after Xbox Live confirms who the player is, so the
// player's Xbox and Minecraft tokens are only sent once and never stored.

export interface Claims {
  id: string; // Xbox user id (XUID), decimal digits
  name: string; // shown to friends: the Java name if there is one, else the gamertag
  gamertag: string; // Xbox gamertag (modern form, with #suffix when it has one)
  classic: string; // classic gamertag, also accepted when adding a friend
  java: string; // Minecraft: Java Edition name, or "" when the account has none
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
    isXuid(c.id) &&
    isGamertag(c.gamertag) &&
    (c.classic === "" || isGamertag(c.classic)) &&
    (c.java === "" || (typeof c.java === "string" && isValidName(c.java))) &&
    c.name === (c.java || c.gamertag) &&
    typeof c.exp === "number"
  );
}

/** Xbox user ids are decimal numbers, up to 20 digits. */
export function isXuid(v: unknown): v is string {
  return typeof v === "string" && /^[0-9]{1,20}$/.test(v);
}

/**
 * Gamertags: letters (any script), digits and spaces, optionally with a
 * "#1234" suffix. Checked loosely: printable, no control characters.
 */
export function isGamertag(v: unknown): v is string {
  return typeof v === "string" && v.length >= 1 && v.length <= 32 && v.trim() === v && /^[^\u0000-\u001f\u007f]+$/.test(v);
}

/** Lower-cased form used to look players up by name. */
export function nameKey(name: string): string {
  return name.toLowerCase();
}

/** Minecraft Java usernames: 3 to 16 letters, digits or underscores. */
export function isValidName(name: string): boolean {
  return /^[A-Za-z0-9_]{3,16}$/.test(name);
}
