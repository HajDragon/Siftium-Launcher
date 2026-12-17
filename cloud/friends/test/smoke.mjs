// End-to-end check against a local `wrangler dev` started with DEV_AUTH=1:
//   npx wrangler dev --var DEV_AUTH:1 --var SESSION_SECRET:<32+ chars>
//   node test/smoke.mjs [http://127.0.0.1:8787]
import WebSocket from "ws";
import assert from "node:assert/strict";

const base = process.argv[2] ?? "http://127.0.0.1:8787";

async function signIn(name, java = false) {
  const res = await fetch(`${base}/auth/dev?name=${encodeURIComponent(name)}${java ? "&java=1" : ""}`, { method: "POST" });
  assert.equal(res.status, 200, `sign-in for ${name}`);
  return res.json();
}

function connect(token) {
  const ws = new WebSocket(base.replace(/^http/, "ws") + "/ws", { headers: { Authorization: `Bearer ${token}` } });
  const queue = [];
  const waiters = [];
  ws.on("message", (data) => {
    const text = data.toString();
    const msg = text === "pong" ? { t: "pong" } : JSON.parse(text);
    const i = waiters.findIndex((w) => w.match(msg));
    if (i >= 0) waiters.splice(i, 1)[0].resolve(msg);
    else queue.push(msg);
  });
  return new Promise((resolve, reject) => {
    ws.on("error", reject);
    ws.on("open", () =>
      resolve({
        ws,
        send: (m) => ws.send(typeof m === "string" ? m : JSON.stringify(m)),
        next(match, ms = 3000) {
          const i = queue.findIndex(match);
          if (i >= 0) return Promise.resolve(queue.splice(i, 1)[0]);
          return new Promise((res, rej) => {
            const timer = setTimeout(() => rej(new Error("timed out waiting for message")), ms);
            waiters.push({ match, resolve: (m) => (clearTimeout(timer), res(m)) });
          });
        },
      }),
    );
  });
}

const t = (type, extra = () => true) => (m) => m.t === type && extra(m);

// Alice has Java Edition; Bob only has an Xbox gamertag.
const alice = await signIn("Alice_" + Date.now() % 100000, true);
const bob = await signIn("Bob Gamer#" + Date.now() % 10000);
const a = await connect(alice.token);
const b = await connect(bob.token);
assert.equal((await a.next(t("hello"))).uuid, alice.uuid);
await a.next(t("friends"));
await b.next(t("friends"));

// Invites need friendship first.
a.send({ t: "invite", to: bob.uuid, address: "play.example.net", port: 25565, serverName: "S", mcVersion: "1.21.4", loader: "fabric" });
assert.equal((await a.next(t("error"))).code, "not_friends");

a.send({ t: "friend.add", name: bob.name.toLowerCase() });
const req = await b.next(t("friends", (m) => m.friends.some((f) => f.state === "incoming")));
assert.equal(req.friends[0].uuid, alice.uuid);
b.send({ t: "friend.accept", uuid: alice.uuid });
const now = await a.next(t("friends", (m) => m.friends.some((f) => f.state === "friend")));
assert.equal(now.friends[0].online, true, "bob shows online");

a.send("ping");
await a.next(t("pong"));

a.send({ t: "invite", to: bob.uuid, address: "play.example.net", port: 25565, serverName: "Survival", mcVersion: "1.21.4", loader: "fabric" });
const inv = await b.next(t("invite"));
assert.equal(inv.address, "play.example.net");
assert.equal(inv.fromName, alice.name);

a.send({ t: "modsync.request", to: bob.uuid, reqId: "r1" });
const sreq = await b.next(t("modsync.request"));
assert.equal(sreq.from, alice.uuid);
b.send({ t: "modsync.reply", to: alice.uuid, reqId: "r1", manifest: { format: 1, mods: [{ name: "Sodium" }] } });
const srep = await a.next(t("modsync.reply"));
assert.equal(srep.manifest.mods[0].name, "Sodium");

// A reply nobody asked for is dropped.
b.send({ t: "modsync.reply", to: alice.uuid, reqId: "r1", manifest: { format: 1, mods: [] } });

b.ws.close();
const off = await a.next(t("presence"));
assert.deepEqual([off.uuid, off.online], [bob.uuid, false]);

a.send({ t: "friend.remove", uuid: bob.uuid });
await a.next(t("friends", (m) => m.friends.length === 0));
a.ws.close();
console.log("smoke test passed");
