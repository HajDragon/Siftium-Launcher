import { describe, expect, it } from "vitest";
import { isHost, parseClientMessage } from "../src/protocol";

const friend = "2535412345678901";

describe("parseClientMessage", () => {
  it("accepts friend actions", () => {
    expect(parseClientMessage(JSON.stringify({ t: "friend.add", name: "Notch" }))).toEqual({ t: "friend.add", name: "Notch" });
    // Gamertags: spaces and a #suffix are fine.
    expect(parseClientMessage(JSON.stringify({ t: "friend.add", name: "Cool Name#1234" }))?.t).toBe("friend.add");
    expect(parseClientMessage(JSON.stringify({ t: "friend.accept", uuid: friend }))?.t).toBe("friend.accept");
    expect(parseClientMessage(JSON.stringify({ t: "friend.remove", uuid: friend }))?.t).toBe("friend.remove");
  });

  it("rejects bad names and uuids", () => {
    expect(parseClientMessage(JSON.stringify({ t: "friend.add", name: "" }))).toBeNull();
    expect(parseClientMessage(JSON.stringify({ t: "friend.add", name: " padded" }))).toBeNull();
    expect(parseClientMessage(JSON.stringify({ t: "friend.add", name: "a\nb" }))).toBeNull();
    expect(parseClientMessage(JSON.stringify({ t: "friend.add", name: "x".repeat(33) }))).toBeNull();
    expect(parseClientMessage(JSON.stringify({ t: "friend.accept", uuid: "nope" }))).toBeNull();
    expect(parseClientMessage(JSON.stringify({ t: "friend.accept", uuid: "0123456789abcdef0123456789abcdef" }))).toBeNull();
  });

  const invite = { t: "invite", to: friend, address: "play.example.net", port: 25565, serverName: "Survival", mcVersion: "1.21.4", loader: "fabric" };

  it("accepts a valid invite and drops extra fields", () => {
    expect(parseClientMessage(JSON.stringify({ ...invite, extra: 1 }))).toEqual(invite);
  });

  it("rejects invites with bad addresses or ports", () => {
    for (const address of ["", "http://x.com", "a b", "x.com/path", "x.com:25565", "-bad.com"]) {
      expect(parseClientMessage(JSON.stringify({ ...invite, address }))).toBeNull();
    }
    for (const port of [0, 65536, 1.5, "25565"]) {
      expect(parseClientMessage(JSON.stringify({ ...invite, port }))).toBeNull();
    }
    expect(parseClientMessage(JSON.stringify({ ...invite, loader: "rift" }))).toBeNull();
    expect(parseClientMessage(JSON.stringify({ ...invite, serverName: "a\nb" }))).toBeNull();
  });

  it("accepts IPv4 and bracketed IPv6", () => {
    expect(isHost("192.168.1.20")).toBe(true);
    expect(isHost("[2001:db8::1]")).toBe(true);
    expect(isHost("2001:db8::1")).toBe(false);
  });

  it("handles mod sync messages", () => {
    expect(parseClientMessage(JSON.stringify({ t: "modsync.request", to: friend, reqId: "abc-1" }))?.t).toBe("modsync.request");
    expect(parseClientMessage(JSON.stringify({ t: "modsync.reply", to: friend, reqId: "abc-1", manifest: { mods: [] } }))?.t).toBe("modsync.reply");
    expect(parseClientMessage(JSON.stringify({ t: "modsync.reply", to: friend, reqId: "abc-1", error: "disabled" }))).toEqual({ t: "modsync.reply", to: friend, reqId: "abc-1", error: "disabled" });
    expect(parseClientMessage(JSON.stringify({ t: "modsync.reply", to: friend, reqId: "abc-1", manifest: [] }))).toBeNull();
    expect(parseClientMessage(JSON.stringify({ t: "modsync.request", to: friend, reqId: "x".repeat(65) }))).toBeNull();
  });

  it("rejects unknown and malformed messages", () => {
    expect(parseClientMessage("not json")).toBeNull();
    expect(parseClientMessage("[]")).toBeNull();
    expect(parseClientMessage(JSON.stringify({ t: "chat", text: "hi" }))).toBeNull();
  });
});
