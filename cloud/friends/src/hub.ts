import { DurableObject } from "cloudflare:workers";
import type { Env } from "./index";
import { isGamertag, isValidName, isXuid, nameKey } from "./token";
import {
  type ClientMessage,
  type FriendEntry,
  type ServerMessage,
  INVITE_TTL_SECONDS,
  MAX_FRIENDS,
  parseClientMessage,
} from "./protocol";

/** Who a socket belongs to, as the Worker verified it. */
interface Identity {
  id: string;
  gamertag: string;
  classic: string;
  java: string;
}

/** What each open socket remembers; survives hibernation. */
interface Attachment {
  uuid: string;
  name: string;
  windowStart: number; // ms, start of the current rate-limit minute
  sent: number; // messages in this minute
  invites: number; // invites in this minute
  pending: { reqId: string; to: string; exp: number }[]; // mod-sync requests we sent
}

const MESSAGES_PER_MINUTE = 60;
const INVITES_PER_MINUTE = 10;
const MAX_PENDING_SYNCS = 5;
const SYNC_TIMEOUT_MS = 2 * 60 * 1000;
// Rate limits are per socket, so cap how many sockets one player can hold.
const MAX_SOCKETS_PER_USER = 3;

/**
 * The one Durable Object that holds every friends connection. It stores only
 * who exists and who is friends with whom. Online status comes from which
 * sockets are open, and invites and mod lists are relayed, never stored.
 */
export class FriendsHub extends DurableObject<Env> {
  private sql: SqlStorage;

  constructor(ctx: DurableObjectState, env: Env) {
    super(ctx, env);
    this.sql = ctx.storage.sql;
    this.sql.exec(`
      -- v1 keyed players by their Java UUID; v2 uses the Xbox user id so
      -- accounts without Java Edition work too. v1 data is dropped once.
      DROP TABLE IF EXISTS users;
      DROP TABLE IF EXISTS rel;
      CREATE TABLE IF NOT EXISTS players (
        id TEXT PRIMARY KEY,
        name TEXT NOT NULL,
        gamertag_lc TEXT NOT NULL,
        classic_lc TEXT NOT NULL,
        java_lc TEXT NOT NULL
      );
      CREATE INDEX IF NOT EXISTS players_gamertag_lc ON players (gamertag_lc);
      CREATE INDEX IF NOT EXISTS players_classic_lc ON players (classic_lc);
      CREATE INDEX IF NOT EXISTS players_java_lc ON players (java_lc);
      CREATE TABLE IF NOT EXISTS links (
        owner TEXT NOT NULL,
        other TEXT NOT NULL,
        state TEXT NOT NULL CHECK (state IN ('friend', 'incoming', 'outgoing')),
        PRIMARY KEY (owner, other)
      );
    `);
    // Keep-alive pings never wake the object.
    ctx.setWebSocketAutoResponse(new WebSocketRequestResponsePair("ping", "pong"));
  }

  /** Called by the Worker with an already-verified identity. */
  async fetch(request: Request): Promise<Response> {
    if (request.headers.get("Upgrade") !== "websocket") {
      return new Response("expected websocket", { status: 426 });
    }
    let who: Identity;
    try {
      who = JSON.parse(decodeURIComponent(request.headers.get("X-Siftium-Identity") ?? ""));
    } catch {
      return new Response("bad identity", { status: 400 });
    }
    if (
      !isXuid(who?.id) ||
      !isGamertag(who.gamertag) ||
      (who.classic !== "" && !isGamertag(who.classic)) ||
      (who.java !== "" && !isValidName(who.java))
    ) {
      return new Response("bad identity", { status: 400 });
    }
    const uuid = who.id;
    const name = who.java || who.gamertag;

    this.upsertUser(who);
    const existing = this.socketsOf(uuid);
    const wasOnline = existing.length > 0;
    // Rate limits are per socket: refuse extra sockets rather than kick old
    // ones, so two launchers can't knock each other off in a loop.
    if (existing.length >= MAX_SOCKETS_PER_USER) {
      return new Response("too many connections", { status: 429 });
    }

    const pair = new WebSocketPair();
    const [client, server] = [pair[0], pair[1]];
    this.ctx.acceptWebSocket(server, [uuid]);
    const att: Attachment = { uuid, name, windowStart: Date.now(), sent: 0, invites: 0, pending: [] };
    server.serializeAttachment(att);

    this.send(server, { t: "hello", uuid, name });
    this.send(server, { t: "friends", friends: this.friendsOf(uuid) });
    if (!wasOnline) this.broadcastPresence(uuid, true);

    return new Response(null, { status: 101, webSocket: client });
  }

  async webSocketMessage(ws: WebSocket, message: string | ArrayBuffer): Promise<void> {
    const att = ws.deserializeAttachment() as Attachment;
    if (typeof message !== "string") {
      return this.fail(ws, "bad_message", "Messages must be JSON text.");
    }

    const now = Date.now();
    if (now - att.windowStart >= 60_000) {
      att.windowStart = now;
      att.sent = 0;
      att.invites = 0;
    }
    att.sent++;
    if (att.sent > MESSAGES_PER_MINUTE) {
      ws.serializeAttachment(att);
      return this.fail(ws, "rate_limited", "Too many messages, wait a minute.");
    }

    const msg = parseClientMessage(message);
    if (!msg) {
      ws.serializeAttachment(att);
      return this.fail(ws, "bad_message", "That message was not understood.");
    }

    this.handle(ws, att, msg, now);
    ws.serializeAttachment(att);
  }

  async webSocketClose(ws: WebSocket, code: number): Promise<void> {
    this.closed(ws, code);
  }

  async webSocketError(ws: WebSocket): Promise<void> {
    this.closed(ws, 1011);
  }

  // ---------------------------------------------------------------------

  private handle(ws: WebSocket, att: Attachment, msg: ClientMessage, now: number) {
    const me = att.uuid;
    switch (msg.t) {
      case "friend.add":
        return this.addFriend(ws, me, msg.name);
      case "friend.accept":
        return this.acceptFriend(ws, me, msg.uuid);
      case "friend.remove":
        return this.removeFriend(me, msg.uuid);
      case "invite": {
        if (++att.invites > INVITES_PER_MINUTE) {
          return this.fail(ws, "rate_limited", "Too many invites, wait a minute.");
        }
        if (!this.areFriends(me, msg.to)) return this.fail(ws, "not_friends", "You can only invite friends.");
        const targets = this.socketsOf(msg.to);
        if (targets.length === 0) return this.fail(ws, "offline", "Your friend is offline.");
        const out: ServerMessage = {
          t: "invite",
          id: crypto.randomUUID(),
          from: me,
          fromName: att.name,
          address: msg.address,
          port: msg.port,
          serverName: msg.serverName,
          mcVersion: msg.mcVersion,
          loader: msg.loader,
          expires: Math.floor(now / 1000) + INVITE_TTL_SECONDS,
        };
        for (const s of targets) this.send(s, out);
        return;
      }
      case "modsync.request": {
        if (!this.areFriends(me, msg.to)) return this.fail(ws, "not_friends", "You can only sync with friends.", msg.reqId);
        const targets = this.socketsOf(msg.to);
        if (targets.length === 0) return this.fail(ws, "offline", "Your friend is offline.", msg.reqId);
        att.pending = att.pending.filter((p) => p.exp > now);
        if (att.pending.length >= MAX_PENDING_SYNCS) {
          return this.fail(ws, "rate_limited", "Wait for your other mod syncs to finish.", msg.reqId);
        }
        att.pending.push({ reqId: msg.reqId, to: msg.to, exp: now + SYNC_TIMEOUT_MS });
        // Ask only one of the friend's launchers, so only one answers.
        this.send(targets[0], { t: "modsync.request", from: me, fromName: att.name, reqId: msg.reqId });
        return;
      }
      case "modsync.reply": {
        if (!this.areFriends(me, msg.to)) return this.fail(ws, "not_friends", "You can only sync with friends.", msg.reqId);
        // Deliver only to the socket that asked for it.
        for (const s of this.socketsOf(msg.to)) {
          const other = s.deserializeAttachment() as Attachment;
          const i = other.pending.findIndex((p) => p.reqId === msg.reqId && p.to === me && p.exp > now);
          if (i < 0) continue;
          other.pending.splice(i, 1);
          s.serializeAttachment(other);
          this.send(s, {
            t: "modsync.reply",
            from: me,
            fromName: att.name,
            reqId: msg.reqId,
            ...(msg.error !== undefined ? { error: msg.error } : { manifest: msg.manifest }),
          });
          return;
        }
        return; // nobody is waiting any more; drop it quietly
      }
    }
  }

  private addFriend(ws: WebSocket, me: string, name: string) {
    // A Java name or a gamertag; Java names win if both match different players.
    const key = nameKey(name);
    const row = this.sql
      .exec<{ uuid: string; name: string }>(
        "SELECT id AS uuid, name FROM players WHERE java_lc = ? OR gamertag_lc = ? OR classic_lc = ? ORDER BY java_lc = ? DESC LIMIT 1",
        key,
        key,
        key,
        key,
      )
      .toArray()[0];
    if (!row) {
      return this.fail(ws, "unknown_player", `${name} has not used Siftium Friends yet.`);
    }
    if (row.uuid === me) return this.fail(ws, "self", "You can't add yourself.");

    const existing = this.stateOf(me, row.uuid);
    if (existing === "friend" || existing === "outgoing") {
      return this.sendFriends(me);
    }
    if (existing === "incoming") {
      // They already asked us: adding them back accepts.
      return this.acceptFriend(ws, me, row.uuid);
    }
    if (this.countRel(me) >= MAX_FRIENDS || this.countRel(row.uuid) >= MAX_FRIENDS) {
      return this.fail(ws, "too_many", `Friends lists are limited to ${MAX_FRIENDS} people.`);
    }
    this.sql.exec("INSERT INTO links (owner, other, state) VALUES (?, ?, 'outgoing')", me, row.uuid);
    this.sql.exec("INSERT INTO links (owner, other, state) VALUES (?, ?, 'incoming')", row.uuid, me);
    this.sendFriends(me);
    this.sendFriends(row.uuid);
  }

  private acceptFriend(ws: WebSocket, me: string, other: string) {
    if (this.stateOf(me, other) !== "incoming") {
      return this.fail(ws, "no_request", "There is no friend request to accept.");
    }
    this.sql.exec("UPDATE links SET state = 'friend' WHERE (owner = ? AND other = ?) OR (owner = ? AND other = ?)", me, other, other, me);
    this.sendFriends(me);
    this.sendFriends(other);
  }

  /** Removes a friend, declines a request or cancels one we sent. */
  private removeFriend(me: string, other: string) {
    this.sql.exec("DELETE FROM links WHERE (owner = ? AND other = ?) OR (owner = ? AND other = ?)", me, other, other, me);
    this.sendFriends(me);
    this.sendFriends(other);
  }

  private closed(ws: WebSocket, code: number) {
    const att = ws.deserializeAttachment() as Attachment | null;
    try {
      ws.close(code === 1005 || code === 1006 ? 1000 : code, "bye");
    } catch {
      // already closed
    }
    if (!att) return;
    const remaining = this.socketsOf(att.uuid).filter((s) => s !== ws);
    if (remaining.length === 0) this.broadcastPresence(att.uuid, false);
  }

  // ---------------------------------------------------------------------

  private upsertUser(who: Identity) {
    const name = who.java || who.gamertag;
    const gamertag = nameKey(who.gamertag);
    const classic = who.classic ? nameKey(who.classic) : "";
    const java = who.java ? nameKey(who.java) : "";
    const row = this.sql
      .exec<{ name: string; gamertag_lc: string; classic_lc: string; java_lc: string }>(
        "SELECT name, gamertag_lc, classic_lc, java_lc FROM players WHERE id = ?",
        who.id,
      )
      .toArray()[0];
    if (row && row.name === name && row.gamertag_lc === gamertag && row.classic_lc === classic && row.java_lc === java) {
      return; // no write needed
    }
    // Names can move to a new owner after a rename; the newest sign-in wins.
    if (java) this.sql.exec("UPDATE players SET java_lc = '' WHERE java_lc = ? AND id != ?", java, who.id);
    this.sql.exec("UPDATE players SET gamertag_lc = '' WHERE gamertag_lc = ? AND id != ?", gamertag, who.id);
    if (classic) this.sql.exec("UPDATE players SET classic_lc = '' WHERE classic_lc = ? AND id != ?", classic, who.id);
    this.sql.exec(
      "INSERT INTO players (id, name, gamertag_lc, classic_lc, java_lc) VALUES (?, ?, ?, ?, ?) ON CONFLICT (id) DO UPDATE SET name = excluded.name, gamertag_lc = excluded.gamertag_lc, classic_lc = excluded.classic_lc, java_lc = excluded.java_lc",
      who.id,
      name,
      gamertag,
      classic,
      java,
    );
  }

  private stateOf(owner: string, other: string): string | undefined {
    return this.sql
      .exec<{ state: string }>("SELECT state FROM links WHERE owner = ? AND other = ?", owner, other)
      .toArray()[0]?.state;
  }

  private areFriends(a: string, b: string): boolean {
    return this.stateOf(a, b) === "friend";
  }

  private countRel(owner: string): number {
    return this.sql.exec<{ n: number }>("SELECT COUNT(*) AS n FROM links WHERE owner = ?", owner).one().n;
  }

  private friendsOf(uuid: string): FriendEntry[] {
    return this.sql
      .exec<{ other: string; name: string; state: FriendEntry["state"] }>(
        "SELECT r.other AS other, u.name AS name, r.state AS state FROM links r JOIN players u ON u.id = r.other WHERE r.owner = ? ORDER BY lower(u.name)",
        uuid,
      )
      .toArray()
      .map((r) => ({
        uuid: r.other,
        name: r.name,
        state: r.state,
        online: r.state === "friend" && this.socketsOf(r.other).length > 0,
      }));
  }

  private sendFriends(uuid: string) {
    const sockets = this.socketsOf(uuid);
    if (sockets.length === 0) return;
    const msg: ServerMessage = { t: "friends", friends: this.friendsOf(uuid) };
    for (const s of sockets) this.send(s, msg);
  }

  private broadcastPresence(uuid: string, online: boolean) {
    const friends = this.sql
      .exec<{ other: string }>("SELECT other FROM links WHERE owner = ? AND state = 'friend'", uuid)
      .toArray();
    const msg: ServerMessage = { t: "presence", uuid, online };
    for (const f of friends) {
      for (const s of this.socketsOf(f.other)) this.send(s, msg);
    }
  }

  private socketsOf(uuid: string): WebSocket[] {
    return this.ctx.getWebSockets(uuid).filter((s) => s.readyState === WebSocket.OPEN);
  }

  private send(ws: WebSocket, msg: ServerMessage) {
    try {
      ws.send(JSON.stringify(msg));
    } catch {
      // the socket went away; its close handler cleans up
    }
  }

  private fail(ws: WebSocket, code: string, message: string, ref?: string) {
    this.send(ws, ref === undefined ? { t: "error", code, message } : { t: "error", code, message, ref });
  }
}
