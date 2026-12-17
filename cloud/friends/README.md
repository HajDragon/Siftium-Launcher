# Siftium friends service

The backend for the launcher's Friends page: friends with online status,
server invites and mod sync. It is one Cloudflare Worker plus one
SQLite-backed Durable Object (`FriendsHub`) and fits the Workers Free plan.

- `POST /auth` takes `{"xboxToken": "<XSTS token for http://xboxlive.com>",
  "userHash": "<uhs>", "accessToken": "<Minecraft token, optional>"}`. Xbox
  Live says who the player is (Xbox user id and gamertag), so accounts
  without Minecraft: Java Edition can use Friends too. When the Minecraft
  token has a Java profile, that name is shown instead of the gamertag. It
  returns a 30-day session token signed with `SESSION_SECRET`. No token is
  stored.
- Friends are added by Java name or gamertag.
- `GET /ws` with `Authorization: Bearer <session token>` opens the WebSocket.
  Messages are JSON with a `t` field (see `src/protocol.ts`); a plain `ping`
  is answered with `pong` by Cloudflare without waking the hub.
- The hub stores only users and friendships. Online status comes from open
  sockets; invites and mod lists are relayed, never stored. Mod files are
  never sent through Cloudflare: each launcher downloads them from Modrinth
  or CurseForge.

## Deploy (once)

1. Create a free Cloudflare account.
2. In this folder:

   ```sh
   npm install
   npx wrangler login
   npx wrangler secret put SESSION_SECRET   # paste a random string of 32+ characters
   npx wrangler deploy
   ```

   `openssl rand -hex 32` makes a good secret. Deploy prints the address,
   like `https://siftium-friends.<your-subdomain>.workers.dev`.
3. Point the launcher at it, either:
   - in GitHub, add a repository variable `FRIENDS_URL` with that address
     (Settings → Secrets and variables → Actions → Variables); CI builds
     then pass it as `-DLauncher_FRIENDS_URL`, or
   - for a local build, configure CMake with
     `-DLauncher_FRIENDS_URL=https://...`, or
   - for a quick test without rebuilding, set `FriendsServerUrl=https://...`
     in the launcher's `siftium.cfg`.

Changing `SESSION_SECRET` later signs everyone out of Friends (they sign in
again automatically).

## Develop

```sh
npm test            # unit tests (tokens, message validation)
npm run check       # type check
npx wrangler dev --var DEV_AUTH:1 --var SESSION_SECRET:0123456789abcdef0123456789abcdef
npm run smoke       # end-to-end test against the local server
```

`DEV_AUTH=1` enables `POST /auth/dev?name=...[&java=1]`, which signs in
without Xbox Live. Never set it on the deployed Worker.

## Free-tier budget

Daily limits reset at 00:00 UTC; going over makes requests fail until then,
it never costs money. Durable Object requests (100,000 a day, incoming
WebSocket messages counted 20:1) run out first, at roughly 6,000 daily
players. One hub object awake all day uses 11,059 of the 13,000 GB-s
allowed, so duration can't run out.
