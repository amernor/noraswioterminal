// Helpers shared by texts (index.js) and music (spotify.js)

// The Wio's fonts only have plain English letters, so swap or drop the rest
export function forScreen(text) {
  return text
    .replace(/[\u2018\u2019]/g, "'")
    .replace(/[\u201C\u201D]/g, '"')
    .replace(/\u2026/g, "...")
    .replace(/[\u2013\u2014]/g, "-")
    .replace(/[^\x20-\x7E]+/g, " ")
    .replace(/\s+/g, " ")
    .trim();
}

export const hex = (bytes) => [...new Uint8Array(bytes)].map((b) => b.toString(16).padStart(2, "0")).join("");
export const fromHex = (text) => new Uint8Array(text.match(/../g).map((h) => parseInt(h, 16)));

// AES-256-CTR to scramble, then HMAC-SHA256 so the Wio can tell it wasn't changed on the way.
// (The Wio's library has these two built in, but not AES-GCM.)
// DESK_KEY is 64 bytes in hex: the first 32 for AES, the last 32 for HMAC.
// Returns three hex lines: IV, scrambled text, HMAC of (IV + scrambled text).
export async function scramble(plain, keyHex) {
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

export function reply(text, status = 200) {
  return new Response(text + "\n", {
    status,
    headers: { "content-type": "text/plain; charset=utf-8" },
  });
}
