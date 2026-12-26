// Nora's desk display server, on Cloudflare Workers.
//
//   POST /text     from the iPhone Shortcut. JSON body: {"from": "...", "message": "..."}
//   GET  /latest   from the Wio. Plain text, one item per line:
//                    id (a timestamp), age in seconds, from, message
//                  or "none" if nothing has been sent yet.
//
// Every request needs the header  X-Code: <the secret code>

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

function reply(text, status = 200) {
  return new Response(text + "\n", {
    status,
    headers: { "content-type": "text/plain; charset=utf-8" },
  });
}

export default {
  async fetch(request, env) {
    if (!env.DESK_CODE || request.headers.get("X-Code") !== env.DESK_CODE) {
      return reply("wrong code", 403);
    }
    const url = new URL(request.url);
    const inbox = env.INBOX.get(env.INBOX.idFromName("nora"));

    if (request.method === "POST" && url.pathname === "/text") {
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
      return reply([text.id, age, forScreen(text.from), forScreen(text.message)].join("\n"));
    }

    return reply("not found", 404);
  },
};
