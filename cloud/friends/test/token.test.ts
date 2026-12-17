import { describe, expect, it } from "vitest";
import { signToken, verifyToken } from "../src/token";

const secret = "x".repeat(40);
const claims = { id: "2535412345678901", name: "Steve_1", gamertag: "Steve One#1234", classic: "Steve One1234", java: "Steve_1", exp: 2_000_000_000 };

describe("session tokens", () => {
  it("round-trips valid claims", async () => {
    const token = await signToken(claims, secret);
    expect(await verifyToken(token, secret, 1_900_000_000)).toEqual(claims);
  });

  it("rejects expired tokens", async () => {
    const token = await signToken(claims, secret);
    expect(await verifyToken(token, secret, 2_000_000_000)).toBeNull();
  });

  it("rejects a different secret", async () => {
    const token = await signToken(claims, secret);
    expect(await verifyToken(token, "y".repeat(40), 1)).toBeNull();
  });

  it("rejects tampered claims", async () => {
    const token = await signToken(claims, secret);
    const [, sig] = token.split(".");
    const forged = btoa(JSON.stringify({ ...claims, name: "Alex" })).replace(/=+$/, "");
    expect(await verifyToken(`${forged}.${sig}`, secret, 1)).toBeNull();
  });

  it("accepts players without Java Edition", async () => {
    const noJava = { ...claims, java: "", name: "Steve One#1234" };
    const token = await signToken(noJava, secret);
    expect(await verifyToken(token, secret, 1)).toEqual(noJava);
  });

  it("rejects a name that isn't the Java name or gamertag", async () => {
    const token = await signToken({ ...claims, name: "Someone" }, secret);
    expect(await verifyToken(token, secret, 1)).toBeNull();
  });

  it("rejects garbage", async () => {
    expect(await verifyToken("", secret, 1)).toBeNull();
    expect(await verifyToken("a.b.c", secret, 1)).toBeNull();
    expect(await verifyToken("!!!.???", secret, 1)).toBeNull();
  });
});
