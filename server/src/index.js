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

// Keeps only the newest text
export class Inbox extends DurableObject {
  async save(text) {
    await this.ctx.storage.put("latest", text);
  }
  async latest() {
    return await this.ctx.storage.get("latest");
  }
}

// The Wio's fonts only have plain English letters, so swap or drop the rest
function forScreen(text) {
  return text
    .replace(/[\u2018\u2019]/g, "'")
    .replace(/[\u201C\u201D]/g, '"')
    .replace(/\u2026/g, "...")
    .replace(/[\u2013\u2014]/g, "-")
    .replace(/[^\x20-\x7E]+/g, " ")
    .replace(/\s+/g, " ")
    .trim();
}

const hex = (bytes) => [...new Uint8Array(bytes)].map((b) => b.toString(16).padStart(2, "0")).join("");
const fromHex = (text) => new Uint8Array(text.match(/../g).map((h) => parseInt(h, 16)));

// AES-256-CTR to scramble, then HMAC-SHA256 so the Wio can tell it wasn't changed on the way.
// (The Wio's library has these two built in, but not AES-GCM.)
// DESK_KEY is 64 bytes in hex: the first 32 for AES, the last 32 for HMAC.
// Returns three hex lines: IV, scrambled text, HMAC of (IV + scrambled text).
async function scramble(plain, keyHex) {
  const keyBytes = fromHex(keyHex);
  const aesKey = await crypto.subtle.importKey("raw", keyBytes.slice(0, 32), "AES-CTR", false, ["encrypt"]);
  const macKey = await crypto.subtle.importKey("raw", keyBytes.slice(32, 64),
    { name: "HMAC", hash: "SHA-256" }, false, ["sign"]);
  const iv = crypto.getRandomValues(new Uint8Array(16));
  iv.fill(0, 8);                       // low 8 bytes count blocks, start at 0
  const scrambled = new Uint8Array(await crypto.subtle.encrypt(
    { name: "AES-CTR", counter: iv, length: 64 }, aesKey, new TextEncoder().encode(plain)));
  const signed = new Uint8Array(16 + scrambled.length);
  signed.set(iv);
  signed.set(scrambled, 16);
  const mac = await crypto.subtle.sign("HMAC", macKey, signed);
  return hex(iv) + "\n" + hex(scrambled) + "\n" + hex(mac);
}

function reply(text, status = 200) {
  return new Response(text + "\n", {
    status,
    headers: { "content-type": "text/plain; charset=utf-8" },
  });
}

export default {
  async fetch(request, env) {
    const code = request.headers.get("X-Code");
    const canSend = !!env.DESK_CODE && code === env.DESK_CODE;
    const canRead = canSend || (!!env.WIO_CODE && code === env.WIO_CODE);
    if (!canRead) return reply("wrong code", 403);
    const url = new URL(request.url);
    const inbox = env.INBOX.get(env.INBOX.idFromName("nora"));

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
