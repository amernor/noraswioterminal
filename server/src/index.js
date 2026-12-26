// Nora's desk display server, on Cloudflare Workers.
//
//   POST /text     from the iPhone Shortcut. JSON body: {"from": "...", "message": "..."}
//   GET  /latest   from the Wio, over plain http (its Wi-Fi chip can't handle workers.dev's https).
//                  So the answer is scrambled (AES-256-CTR + HMAC-SHA256, see scramble()) with
//                  DESK_KEY, which only the server and the Wio know. Unscrambled, one item per line:
//                    id (a timestamp), age in seconds, from, message
//                  or the plain word "none" if nothing has been sent yet.
//
// Every request needs the header  X-Code: <code>
//   DESK_CODE (the phone's code) can send and read. WIO_CODE (the Wio's code) can only read,
//   since it travels unencrypted.

import { DurableObject } from "cloudflare:workers";

// Keeps the newest text, and the Spotify login (see spotify.js)
export class Inbox extends DurableObject {
  async getValue(key) {
    return await this.ctx.storage.get(key);
  }
  async putValue(key, value) {
    await this.ctx.storage.put(key, value);
  }
  async save(text) {
    await this.ctx.storage.put("latest", text);
  }
  async latest() {
    return await this.ctx.storage.get("latest");
  }
}

import { forScreen, scramble, reply } from "./util.js";
import { handleSpotify } from "./spotify.js";

export default {
  async fetch(request, env) {
    const url = new URL(request.url);
    const inbox = env.INBOX.get(env.INBOX.idFromName("nora"));

    // Spotify sign-in pages and anything under /music
    const music = await handleSpotify(request, env, url, inbox);
    if (music) return music;

    const code = request.headers.get("X-Code");
    const canSend = !!env.DESK_CODE && code === env.DESK_CODE;
    const canRead = canSend || (!!env.WIO_CODE && code === env.WIO_CODE);
    if (!canRead) return reply("wrong code", 403);

    if (request.method === "POST" && url.pathname === "/text") {
      if (!canSend) return reply("this code can only read", 403);
      let data;
      try {
        data = await request.json();
      } catch {
        return reply("send JSON like {\"from\": \"...\", \"message\": \"...\"}", 400);
      }
      const from = String(data.from ?? "").trim().slice(0, 40);
      const message = String(data.message ?? "").trim().slice(0, 1000);
      if (!from) return reply("missing \"from\"", 400);
      await inbox.save({ id: Date.now(), from, message });
      return reply("ok");
    }

    if (request.method === "GET" && url.pathname === "/latest") {
      const text = await inbox.latest();
      if (!text) return reply("none");
      const age = Math.floor((Date.now() - text.id) / 1000);
      const plain = [text.id, age, forScreen(text.from), forScreen(text.message)].join("\n");
      return reply(await scramble(plain, env.DESK_KEY));
    }

    return reply("not found", 404);
  },
};
