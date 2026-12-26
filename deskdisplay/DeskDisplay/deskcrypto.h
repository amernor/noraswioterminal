// Small, self-contained AES-256 (CTR mode) and HMAC-SHA256, for unscrambling texts.
// Written out here instead of using the Wio's mbedtls library, whose settings files
// don't match between the library and sketches. Tested on the Mac against the server.
#pragma once
#include <stdint.h>
#include <string.h>
#include <stddef.h>

// ---------- AES-256 (encrypt direction only: that's all CTR mode needs) ----------
static const uint8_t AES_SBOX[256] = {
  0x63,0x7c,0x77,0x7b,0xf2,0x6b,0x6f,0xc5,0x30,0x01,0x67,0x2b,0xfe,0xd7,0xab,0x76,
  0xca,0x82,0xc9,0x7d,0xfa,0x59,0x47,0xf0,0xad,0xd4,0xa2,0xaf,0x9c,0xa4,0x72,0xc0,
  0xb7,0xfd,0x93,0x26,0x36,0x3f,0xf7,0xcc,0x34,0xa5,0xe5,0xf1,0x71,0xd8,0x31,0x15,
  0x04,0xc7,0x23,0xc3,0x18,0x96,0x05,0x9a,0x07,0x12,0x80,0xe2,0xeb,0x27,0xb2,0x75,
  0x09,0x83,0x2c,0x1a,0x1b,0x6e,0x5a,0xa0,0x52,0x3b,0xd6,0xb3,0x29,0xe3,0x2f,0x84,
  0x53,0xd1,0x00,0xed,0x20,0xfc,0xb1,0x5b,0x6a,0xcb,0xbe,0x39,0x4a,0x4c,0x58,0xcf,
  0xd0,0xef,0xaa,0xfb,0x43,0x4d,0x33,0x85,0x45,0xf9,0x02,0x7f,0x50,0x3c,0x9f,0xa8,
  0x51,0xa3,0x40,0x8f,0x92,0x9d,0x38,0xf5,0xbc,0xb6,0xda,0x21,0x10,0xff,0xf3,0xd2,
  0xcd,0x0c,0x13,0xec,0x5f,0x97,0x44,0x17,0xc4,0xa7,0x7e,0x3d,0x64,0x5d,0x19,0x73,
  0x60,0x81,0x4f,0xdc,0x22,0x2a,0x90,0x88,0x46,0xee,0xb8,0x14,0xde,0x5e,0x0b,0xdb,
  0xe0,0x32,0x3a,0x0a,0x49,0x06,0x24,0x5c,0xc2,0xd3,0xac,0x62,0x91,0x95,0xe4,0x79,
  0xe7,0xc8,0x37,0x6d,0x8d,0xd5,0x4e,0xa9,0x6c,0x56,0xf4,0xea,0x65,0x7a,0xae,0x08,
  0xba,0x78,0x25,0x2e,0x1c,0xa6,0xb4,0xc6,0xe8,0xdd,0x74,0x1f,0x4b,0xbd,0x8b,0x8a,
  0x70,0x3e,0xb5,0x66,0x48,0x03,0xf6,0x0e,0x61,0x35,0x57,0xb9,0x86,0xc1,0x1d,0x9e,
  0xe1,0xf8,0x98,0x11,0x69,0xd9,0x8e,0x94,0x9b,0x1e,0x87,0xe9,0xce,0x55,0x28,0xdf,
  0x8c,0xa1,0x89,0x0d,0xbf,0xe6,0x42,0x68,0x41,0x99,0x2d,0x0f,0xb0,0x54,0xbb,0x16 };

static uint8_t aesXtime(uint8_t x) { return (uint8_t)((x << 1) ^ ((x & 0x80) ? 0x1b : 0)); }

// Expands a 32-byte key into 15 round keys (240 bytes)
static void aes256KeyExpand(const uint8_t key[32], uint8_t roundKeys[240]) {
  memcpy(roundKeys, key, 32);
  uint8_t rcon = 1;
  for (int i = 8; i < 60; i++) {
    uint8_t t[4];
    memcpy(t, roundKeys + (i - 1) * 4, 4);
    if (i % 8 == 0) {
      uint8_t first = t[0];
      t[0] = AES_SBOX[t[1]] ^ rcon; t[1] = AES_SBOX[t[2]];
      t[2] = AES_SBOX[t[3]];        t[3] = AES_SBOX[first];
      rcon = aesXtime(rcon);
    } else if (i % 8 == 4) {
      for (int j = 0; j < 4; j++) t[j] = AES_SBOX[t[j]];
    }
    for (int j = 0; j < 4; j++) roundKeys[i * 4 + j] = roundKeys[(i - 8) * 4 + j] ^ t[j];
  }
}

static void aes256EncryptBlock(const uint8_t roundKeys[240], const uint8_t in[16], uint8_t out[16]) {
  uint8_t s[16];
  for (int i = 0; i < 16; i++) s[i] = in[i] ^ roundKeys[i];
  for (int round = 1; round <= 14; round++) {
    uint8_t t[16];
    // SubBytes + ShiftRows (state is column by column: s[col*4 + row])
    for (int c = 0; c < 4; c++)
      for (int r = 0; r < 4; r++) t[c * 4 + r] = AES_SBOX[s[((c + r) % 4) * 4 + r]];
    // MixColumns (not in the last round)
    if (round < 14) {
      for (int c = 0; c < 4; c++) {
        uint8_t *col = t + c * 4;
        uint8_t a0 = col[0], a1 = col[1], a2 = col[2], a3 = col[3], all = a0 ^ a1 ^ a2 ^ a3;
        col[0] ^= all ^ aesXtime(a0 ^ a1);
        col[1] ^= all ^ aesXtime(a1 ^ a2);
        col[2] ^= all ^ aesXtime(a2 ^ a3);
        col[3] ^= all ^ aesXtime(a3 ^ a0);
      }
    }
    for (int i = 0; i < 16; i++) s[i] = t[i] ^ roundKeys[round * 16 + i];
  }
  memcpy(out, s, 16);
}

// CTR mode: the counter is a 16-byte big-endian number that goes up by one per block
static void aes256Ctr(const uint8_t key[32], const uint8_t iv[16], const uint8_t *in, uint8_t *out, size_t length) {
  uint8_t roundKeys[240], counter[16], stream[16];
  aes256KeyExpand(key, roundKeys);
  memcpy(counter, iv, 16);
  for (size_t done = 0; done < length; done += 16) {
    aes256EncryptBlock(roundKeys, counter, stream);
    for (size_t i = 0; i < 16 && done + i < length; i++) out[done + i] = in[done + i] ^ stream[i];
    for (int i = 15; i >= 0 && ++counter[i] == 0; i--) {}
  }
}

// ---------- SHA-256 and HMAC ----------
struct Sha256 {
  uint32_t h[8];
  uint8_t block[64];
  size_t used;
  uint64_t total;
};

static const uint32_t SHA_K[64] = {
  0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
  0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
  0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
  0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
  0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
  0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
  0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
  0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2 };

static uint32_t shaRotr(uint32_t x, int n) { return (x >> n) | (x << (32 - n)); }

static void sha256Block(Sha256 &s) {
  uint32_t w[64];
  for (int i = 0; i < 16; i++)
    w[i] = (uint32_t)s.block[i * 4] << 24 | (uint32_t)s.block[i * 4 + 1] << 16 |
           (uint32_t)s.block[i * 4 + 2] << 8 | s.block[i * 4 + 3];
  for (int i = 16; i < 64; i++) {
    uint32_t s0 = shaRotr(w[i - 15], 7) ^ shaRotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
    uint32_t s1 = shaRotr(w[i - 2], 17) ^ shaRotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
    w[i] = w[i - 16] + s0 + w[i - 7] + s1;
  }
  uint32_t a = s.h[0], b = s.h[1], c = s.h[2], d = s.h[3], e = s.h[4], f = s.h[5], g = s.h[6], h = s.h[7];
  for (int i = 0; i < 64; i++) {
    uint32_t t1 = h + (shaRotr(e, 6) ^ shaRotr(e, 11) ^ shaRotr(e, 25)) + ((e & f) ^ (~e & g)) + SHA_K[i] + w[i];
    uint32_t t2 = (shaRotr(a, 2) ^ shaRotr(a, 13) ^ shaRotr(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
    h = g; g = f; f = e; e = d + t1; d = c; c = b; b = a; a = t1 + t2;
  }
  s.h[0] += a; s.h[1] += b; s.h[2] += c; s.h[3] += d; s.h[4] += e; s.h[5] += f; s.h[6] += g; s.h[7] += h;
}

static void sha256Start(Sha256 &s) {
  static const uint32_t start[8] = { 0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,
                                     0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19 };
  memcpy(s.h, start, sizeof(start));
  s.used = 0;
  s.total = 0;
}

static void sha256Add(Sha256 &s, const uint8_t *data, size_t length) {
  for (size_t i = 0; i < length; i++) {
    s.block[s.used++] = data[i];
    if (s.used == 64) { sha256Block(s); s.used = 0; }
  }
  s.total += length;
}

static void sha256Finish(Sha256 &s, uint8_t out[32]) {
  uint64_t bits = s.total * 8;
  uint8_t pad = 0x80, zero = 0;
  sha256Add(s, &pad, 1);
  while (s.used != 56) sha256Add(s, &zero, 1);
  uint8_t len[8];
  for (int i = 0; i < 8; i++) len[i] = (uint8_t)(bits >> (56 - 8 * i));
  sha256Add(s, len, 8);
  for (int i = 0; i < 8; i++) {
    out[i * 4] = s.h[i] >> 24; out[i * 4 + 1] = s.h[i] >> 16;
    out[i * 4 + 2] = s.h[i] >> 8; out[i * 4 + 3] = s.h[i];
  }
}

// HMAC-SHA256 with a 32-byte key
static void hmacSha256(const uint8_t key[32], const uint8_t *data, size_t length, uint8_t out[32]) {
  uint8_t pad[64], inner[32];
  Sha256 s;
  memset(pad, 0x36, 64);
  for (int i = 0; i < 32; i++) pad[i] ^= key[i];
  sha256Start(s); sha256Add(s, pad, 64); sha256Add(s, data, length); sha256Finish(s, inner);
  memset(pad, 0x5c, 64);
  for (int i = 0; i < 32; i++) pad[i] ^= key[i];
  sha256Start(s); sha256Add(s, pad, 64); sha256Add(s, inner, 32); sha256Finish(s, out);
}
