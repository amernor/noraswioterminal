// Music: the server talks to Spotify for the Wio (the Wio can't do https to Spotify itself).
//
// Sign in once, in a browser:
//   /spotify/login?code=<DESK_CODE>   sends you to Spotify, which comes back to /spotify/callback.
//   Spotify logins last 6 months, then you sign in again.
//
// For the Wio (header X-Code: WIO_CODE or DESK_CODE):
//   GET  /music           scrambled like texts. Unscrambled, one item per line:
//                           state (playing, paused, idle, signin or error), position in seconds,
//                           length in seconds, title, artist, cover id, days until sign-in is needed
//   GET  /music/art?id=   the cover as a 300x300 JPEG (not scrambled: it's just the cover)
//   POST /music/play      play/pause
//   POST /music/next      next track
//   POST /music/previous  previous track
//
// Cloudflare secrets: SPOTIFY_CLIENT_ID, SPOTIFY_CLIENT_SECRET

import { forScreen, scramble, reply, hex } from "./util.js";

const SCOPES = "user-read-currently-playing user-read-playback-state user-modify-playback-state";
const LOGIN_DAYS = 180;                // Spotify refresh tokens last 6 months from sign-in
const CACHE_MS = 2000;                 // ask Spotify at most every 2 seconds, however often the Wio asks

function redirectUri(url) {
  return `${url.origin}/spotify/callback`;
}

function page(title, text, status = 200) {
  return new Response(
    `<!doctype html><meta name="viewport" content="width=device-width"><title>${title}</title>` +
      `<body style="font-family:system-ui;padding:2em"><h1>${title}</h1><p>${text}</p>`,
    { status, headers: { "content-type": "text/html; charset=utf-8" } },
  );
}

// Asks Spotify's account service for tokens
async function tokenRequest(env, form) {
  const response = await fetch("https://accounts.spotify.com/api/token", {
    method: "POST",
    headers: {
      "content-type": "application/x-www-form-urlencoded",
      authorization: "Basic " + btoa(`${env.SPOTIFY_CLIENT_ID}:${env.SPOTIFY_CLIENT_SECRET}`),
    },
    body: new URLSearchParams(form),
  });
  return { status: response.status, data: await response.json().catch(() => ({})) };
}

// A working access token, refreshed when needed. Returns null if Nora needs to sign in again.
async function accessToken(env, inbox) {
  const login = await inbox.getValue("spotifyLogin");
  if (!login) return null;
  if (Date.now() < login.expiresAt - 60_000) return login.access;

  const { status, data } = await tokenRequest(env, {
    grant_type: "refresh_token",
    refresh_token: login.refresh,
  });
  if (status === 400 && data.error === "invalid_grant") {
    await inbox.putValue("spotifyLogin", null);        // expired: sign in again
    return null;
  }
  if (status !== 200) throw new Error(`token refresh failed: ${status}`);
  login.access = data.access_token;
  login.expiresAt = Date.now() + data.expires_in * 1000;
  if (data.refresh_token) login.refresh = data.refresh_token;   // the old one stops working
  await inbox.putValue("spotifyLogin", login);
  return login.access;
}

async function spotifyApi(env, inbox, method, path) {
  const token = await accessToken(env, inbox);
  if (!token) return { status: "signin" };
  const response = await fetch("https://api.spotify.com/v1" + path, {
    method,
    headers: { authorization: `Bearer ${token}` },
  });
  return { status: response.status, response };
}

// What's playing now, kept for 2 seconds so the Wio can't use up Spotify's limits
async function nowPlaying(env, inbox) {
  const cached = await inbox.getValue("spotifyNow");
  if (cached && Date.now() - cached.fetchedAt < CACHE_MS) return cached;
  if (cached && cached.retryAfter && Date.now() < cached.retryAfter) return cached;

  const now = { fetchedAt: Date.now(), state: "idle", position: 0, length: 0, title: "", artist: "", art: "" };
  const { status, response } = await spotifyApi(env, inbox, "GET", "/me/player/currently-playing");
  if (status === "signin") {
    now.state = "signin";
  } else if (status === 200) {
    const data = await response.json();
    const item = data.item;
    if (item) {
      now.state = data.is_playing ? "playing" : "paused";
      now.position = Math.floor((data.progress_ms || 0) / 1000);
      now.length = Math.floor((item.duration_ms || 0) / 1000);
      now.title = item.name || "";
      now.artist = (item.artists || []).map((a) => a.name).join(", ");
      const images = (item.album && item.album.images) || [];
      const best = images.reduce((pick, img) =>
        !pick || Math.abs(img.width - 300) < Math.abs(pick.width - 300) ? img : pick, null);
      const match = best && best.url.match(/\/image\/([0-9a-f]+)$/);
      now.art = match ? match[1] : "";
    }
  } else if (status === 429) {
    const wait = Number(response.headers.get("retry-after") || 30);
    const keep = cached || now;
    keep.retryAfter = Date.now() + wait * 1000;
    await inbox.putValue("spotifyNow", keep);
    return keep;
  } else if (status !== 204) {
    now.state = "error";
  }
  await inbox.putValue("spotifyNow", now);
  return now;
}

async function daysLeft(inbox) {
  const login = await inbox.getValue("spotifyLogin");
  if (!login) return 0;
  return Math.max(0, Math.floor(LOGIN_DAYS - (Date.now() - login.signedInAt) / 86_400_000));
}

// Returns a Response for music routes, or null so index.js handles the rest
export async function handleSpotify(request, env, url, inbox) {
  const path = url.pathname;

  if (path === "/spotify/login") {
    if (!env.DESK_CODE || url.searchParams.get("code") !== env.DESK_CODE) {
      return page("Wrong code", "Open this page with ?code= and your DESK_CODE.", 403);
    }
    const state = hex(crypto.getRandomValues(new Uint8Array(16)));
    await inbox.putValue("spotifyState", { state, at: Date.now() });
    const authorize = new URL("https://accounts.spotify.com/authorize");
    authorize.search = new URLSearchParams({
      response_type: "code",
      client_id: env.SPOTIFY_CLIENT_ID,
      scope: SCOPES,
      redirect_uri: redirectUri(url),
      state,
    });
    return Response.redirect(authorize.toString(), 302);
  }

  if (path === "/spotify/callback") {
    const saved = await inbox.getValue("spotifyState");
    const state = url.searchParams.get("state");
    if (!saved || state !== saved.state || Date.now() - saved.at > 10 * 60_000) {
      return page("Sign-in expired", "Start again from the login link.", 400);
    }
    await inbox.putValue("spotifyState", null);
    if (url.searchParams.get("error")) {
      return page("Not signed in", "Spotify said: " + url.searchParams.get("error"), 400);
    }
    const { status, data } = await tokenRequest(env, {
      grant_type: "authorization_code",
      code: url.searchParams.get("code") || "",
      redirect_uri: redirectUri(url),
    });
    if (status !== 200) return page("Sign-in failed", "Spotify didn't give a login. Try again.", 400);
    await inbox.putValue("spotifyLogin", {
      access: data.access_token,
      refresh: data.refresh_token,
      expiresAt: Date.now() + data.expires_in * 1000,
      signedInAt: Date.now(),
    });
    await inbox.putValue("spotifyNow", null);
    return page("Signed in to Spotify", "The Wio will show your music within a few seconds. You can close this page.");
  }

  if (path !== "/music" && !path.startsWith("/music/")) return null;

  const code = request.headers.get("X-Code");
  const ok = (env.WIO_CODE && code === env.WIO_CODE) || (env.DESK_CODE && code === env.DESK_CODE);
  if (!ok) return reply("wrong code", 403);

  if (request.method === "GET" && path === "/music") {
    let now;
    try {
      now = await nowPlaying(env, inbox);
    } catch {
      now = { state: "error", position: 0, length: 0, title: "", artist: "", art: "" };
    }
    // A saved answer can be up to 2 seconds old: move the position on by that much
    let position = now.position;
    if (now.state === "playing" && now.fetchedAt) {
      position = Math.min(now.length, position + Math.floor((Date.now() - now.fetchedAt) / 1000));
    }
    const lines = [now.state, position, now.length, forScreen(now.title), forScreen(now.artist),
                   now.art, await daysLeft(inbox)];
    return reply(await scramble(lines.join("\n"), env.DESK_KEY));
  }

  if (request.method === "GET" && path === "/music/art") {
    const id = url.searchParams.get("id") || "";
    if (!/^[0-9a-f]{16,64}$/.test(id)) return reply("bad id", 400);
    const art = await fetch(`https://i.scdn.co/image/${id}`);
    if (!art.ok) return reply("no cover", 404);
    // Read it all first, so the answer says its exact size: the Wio needs that to save memory
    const jpeg = await art.arrayBuffer();
    return new Response(jpeg, {
      headers: { "content-type": "image/jpeg", "content-length": String(jpeg.byteLength) },
    });
  }

  if (request.method === "POST" && ["/music/play", "/music/next", "/music/previous"].includes(path)) {
    let method, apiPath;
    if (path === "/music/play") {
      const now = await nowPlaying(env, inbox);
      [method, apiPath] = now.state === "playing" ? ["PUT", "/me/player/pause"] : ["PUT", "/me/player/play"];
    } else {
      [method, apiPath] = ["POST", path === "/music/next" ? "/me/player/next" : "/me/player/previous"];
    }
    const { status } = await spotifyApi(env, inbox, method, apiPath);
    await inbox.putValue("spotifyNow", null);           // show the change on the next check
    if (status === "signin") return reply("Sign in again");
    if (status === 404) return reply("Open Spotify somewhere");
    if (status === 403) return reply("Needs Premium");
    return reply(status >= 200 && status < 300 ? "ok" : `Spotify said ${status}`);
  }

  return reply("not found", 404);
}
