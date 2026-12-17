// Messages exchanged over the WebSocket, as JSON objects with a "t" field.
// The launcher sends ClientMessage and receives ServerMessage. Plain "ping"
// strings are answered with "pong" by Cloudflare without waking the hub.

export const MAX_MESSAGE_BYTES = 1024 * 1024; // mod lists included
export const MAX_FRIENDS = 200;
export const INVITE_TTL_SECONDS = 10 * 60;

export type ClientMessage =
  | { t: "friend.add"; name: string }
  | { t: "friend.accept"; uuid: string }
  | { t: "friend.remove"; uuid: string }
  | {
      t: "invite";
      to: string;
      address: string;
      port: number;
      serverName: string;
      mcVersion: string;
      loader: string;
    }
  | { t: "modsync.request"; to: string; reqId: string }
  | { t: "modsync.reply"; to: string; reqId: string; manifest?: unknown; error?: string };

export interface FriendEntry {
  uuid: string;
  name: string;
  state: "friend" | "incoming" | "outgoing";
  online: boolean;
}

export type ServerMessage =
  | { t: "hello"; uuid: string; name: string }
  | { t: "friends"; friends: FriendEntry[] }
  | { t: "presence"; uuid: string; online: boolean }
  | {
      t: "invite";
      id: string;
      from: string;
      fromName: string;
      address: string;
      port: number;
      serverName: string;
      mcVersion: string;
      loader: string;
      expires: number;
    }
  | { t: "modsync.request"; from: string; fromName: string; reqId: string }
  | { t: "modsync.reply"; from: string; fromName: string; reqId: string; manifest?: unknown; error?: string }
  | { t: "error"; code: string; message: string; ref?: string };

// Player ids are Xbox user ids (XUIDs). The field keeps its old name "uuid".
const UUID = /^[0-9]{1,20}$/;
const REQ_ID = /^[A-Za-z0-9_-]{1,64}$/;
// A host name, an IPv4 address or a bracketed IPv6 address. No spaces,
// no schemes, no paths: the launcher puts this straight into servers.dat.
const HOST = /^(?:[A-Za-z0-9](?:[A-Za-z0-9-]{0,61}[A-Za-z0-9])?(?:\.[A-Za-z0-9](?:[A-Za-z0-9-]{0,61}[A-Za-z0-9])?)*|\[[0-9A-Fa-f:.]{2,45}\])$/;
const SHORT_TEXT = /^[^\u0000-\u001f\u007f]{0,64}$/;
const VERSION = /^[A-Za-z0-9._+ -]{0,32}$/;
const LOADER = /^(|vanilla|fabric|quilt|forge|neoforge)$/;
const ERROR_CODE = /^[a-z_]{1,32}$/;

export function isUuid(v: unknown): v is string {
  return typeof v === "string" && UUID.test(v);
}

export function isHost(v: unknown): v is string {
  return typeof v === "string" && v.length <= 253 && HOST.test(v);
}

/** Parses and validates a message from a launcher; null when it is malformed. */
export function parseClientMessage(text: string): ClientMessage | null {
  if (text.length > MAX_MESSAGE_BYTES) return null;
  let v: unknown;
  try {
    v = JSON.parse(text);
  } catch {
    return null;
  }
  if (typeof v !== "object" || v === null || Array.isArray(v)) return null;
  const m = v as Record<string, unknown>;
  switch (m.t) {
    case "friend.add":
      // A Java name or an Xbox gamertag (any script, spaces, optional #1234).
      return typeof m.name === "string" && m.name.trim() === m.name && /^[^\u0000-\u001f\u007f]{1,32}$/.test(m.name)
        ? { t: m.t, name: m.name }
        : null;
    case "friend.accept":
    case "friend.remove":
      return isUuid(m.uuid) ? { t: m.t, uuid: m.uuid } : null;
    case "invite": {
      const port = m.port;
      if (
        !isUuid(m.to) ||
        !isHost(m.address) ||
        typeof port !== "number" ||
        !Number.isInteger(port) ||
        port < 1 ||
        port > 65535 ||
        typeof m.serverName !== "string" ||
        !SHORT_TEXT.test(m.serverName) ||
        typeof m.mcVersion !== "string" ||
        !VERSION.test(m.mcVersion) ||
        typeof m.loader !== "string" ||
        !LOADER.test(m.loader)
      )
        return null;
      return {
        t: "invite",
        to: m.to,
        address: m.address,
        port,
        serverName: m.serverName,
        mcVersion: m.mcVersion,
        loader: m.loader,
      };
    }
    case "modsync.request":
      return isUuid(m.to) && typeof m.reqId === "string" && REQ_ID.test(m.reqId)
        ? { t: m.t, to: m.to, reqId: m.reqId }
        : null;
    case "modsync.reply": {
      if (!isUuid(m.to) || typeof m.reqId !== "string" || !REQ_ID.test(m.reqId)) return null;
      if (typeof m.error === "string") {
        return ERROR_CODE.test(m.error) ? { t: m.t, to: m.to, reqId: m.reqId, error: m.error } : null;
      }
      if (typeof m.manifest !== "object" || m.manifest === null || Array.isArray(m.manifest)) return null;
      return { t: m.t, to: m.to, reqId: m.reqId, manifest: m.manifest };
    }
    default:
      return null;
  }
}
