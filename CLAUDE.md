# Nora's Wio Terminal desk display

One small desk device with several modes, running on a Seeed Wio Terminal.
**Goal: it works on its own over Wi-Fi, with no Mac connected.** Only power and uploads need a cable.

## Working with Nora
- New to Arduino. Knows some Terminal. On a MacBook Air, has Spotify Premium.
- Plan first. Don't start building a feature until she says so.
- Keep replies short, no fluff. Give commands that can be pasted as they are.
- She edits code herself, so read the current files before changing anything.

## The plan

### Modes
| Mode | What it does | Status |
|---|---|---|
| Music | Shows what Spotify is playing, with buttons to control it | Works, but needs the Mac |
| Clock | Time and date, set automatically over Wi-Fi | Built (12-hour, with date) |
| System | Program space, memory, uptime, Wi-Fi, clock sync, Mac helper | Built (replaced the Wi-Fi mode) |
| Texts | Shows iPhone texts from people Nora picks | Wio side built; iPhone Shortcut next |
| Message board | Shows things sent from a phone | Wanted, details still open |

Not wanted: buddy face, focus timer.

### Build order (suggested)
1. **Base:** one program with a mode switcher (joystick left/right) and a Wi-Fi connection
2. **Clock:** the simplest use of Wi-Fi, so it proves the connection works
3. **Texts:** the Wio receives messages over Wi-Fi from iPhone Shortcuts
4. **Message board:** reuses the same receiving code. Text first, then photos and doodles
5. **Music without the Mac:** Spotify Web API. The hardest part, so it goes last.

Until step 5 is done, `spotify/` stays as the working Mac version.

### Repo
```
noraswioterminal/
├── CLAUDE.md
├── server/                  Cloudflare Worker: https://nora-desk.amernor.workers.dev
│   ├── src/index.js           POST /text (from Shortcut), GET /latest (Wio polls every 5 s)
│   ├── wrangler.jsonc         deploy: cd server && npx wrangler deploy
│   └── send-test.sh           sends a pretend text: sh server/send-test.sh "hi"
├── spotify/                   works now, needs the Mac
│   ├── wiomusic/WioMusic.ino
│   └── helper/wio_spotify.py
└── deskdisplay/               (name not final)
    ├── WifiTest/              Wi-Fi check: connects, shows IP or nearby networks
    ├── SecureTest/            https check: works for www.cloudflare.com, hangs for workers.dev
    └── DeskDisplay/
        ├── DeskDisplay.ino    starts up, top bar, switches modes (mode list)
        ├── common.h           screen, colors, button pins
        ├── network.h          keeps Wi-Fi connected
        ├── clock.h            12-hour time + date from NTP, New York time zone
        ├── system.h           System mode: program space, memory, Wi-Fi, clock sync, helper
        ├── texts.h            polls the server, takes over the screen for a new text
        ├── deskcrypto.h       AES-256-CTR + HMAC-SHA256 for unscrambling texts
        ├── messages.h         planned
        ├── music.h            the USB/Mac music version, as a mode
        └── secrets.h          Wi-Fi and Spotify details, never committed
```
Create folders when they're needed. An Arduino sketch folder must match its `.ino` name.
Add `secrets.h` to `.gitignore` before putting anything in it.

### Texts from iPhone (decided: Apple Shortcuts + Cloudflare server)
- iPhone Shortcuts automation per person: when a message arrives from them, run immediately and use
  "Get Contents of URL" to POST JSON `{"from": "...", "message": "..."}` to `/text` on the server,
  with header `X-Code: <DESK_CODE>`.
- Server (Cloudflare Workers, free plan, Durable Object storage) keeps only the newest text. The secret
  code is stored as a Cloudflare secret (`DESK_CODE`) and in `DeskDisplay/secrets.h`.
- The Wio checks `/latest` every 5 seconds over plain http, one connection kept open (~100 ms a check).
  Works on any network with plain internet access, not just home Wi-Fi.
- Why http: the Wi-Fi chip hangs forever on https to workers.dev (its long Let's Encrypt chain).
  https to www.cloudflare.com (Google Trust Services chain) works. So:
  - The Wio uses its own read-only code (`WIO_CODE`); only the phone's `DESK_CODE` can send.
  - `/latest` answers are scrambled with AES-256-CTR + HMAC-SHA256 using `DESK_KEY` (64 bytes:
    AES key, then HMAC key). The Wio unscrambles with `deskcrypto.h`, which is self-written because the
    Wio's mbedtls has GCM off and its settings files don't match between library and sketch.
  - Always give connections a time limit (`connect(host, port, 3000)`): a hang freezes everything.
- Cloudflare secrets: `DESK_CODE`, `WIO_CODE`, `DESK_KEY` (all also in `DeskDisplay/secrets.h`).
- Decided: a text takes over the screen with one beep, showing "New text from <name>" only. Middle
  button shows/hides the message, left or right closes it. Only the newest text is kept.
- People: aborshawn (pink). The list is at the top of `texts.h`.
- The Wio's fonts are plain ASCII, so the server swaps curly quotes and drops emoji.
- iPhone Shortcut (set up 2026-12-26): Automation > Message > Sender: aborshawn, Run Immediately,
  Notify off. Action: Get Contents of URL, `https://nora-desk.amernor.workers.dev/text`, POST,
  header `X-Code: <DESK_CODE>`, JSON body `from` = "aborshawn", `message` = Shortcut Input > Content.
  - iOS wouldn't accept an empty "Message Contains" at first. Typing a space, then deleting it,
    left it empty and valid. If one-word texts are missed, the space may still be there: fall back to
    one automation per vowel, and have the server ignore repeats within a few seconds.
- Still to test on the real phone: one-word texts, phone locked, and group chats.

### Message board: to work out with Nora
Inspired by https://itsellagonzales.com/guides/digital-hair-clip/ (scrolling text, photos, drawings and
short video loops sent from a phone). Its ESP32 code won't run on this board.

Likely approach: the Wio hosts a small web page, and a phone on the same Wi-Fi opens it.

Open questions:
- Who sends messages: only Nora, or friends too? Friends elsewhere would need an online service.
- What gets sent: text, photos, doodles, quick presets?
- When one arrives: beep and take over the screen, or wait quietly?
- Does it keep one message or a history? Should they survive a power-off?
- Where will it be used? School and office Wi-Fi often block devices like this.

### Clock: to work out
- 12 or 24 hour, date, style, and whether it's the default screen when idle
- Alarm or weather later?

### Music without the Mac: known hurdles
- Needs a Spotify developer app and login tokens. Check the current rules, which changed in 2026.
- Covers arrive as JPEGs. The Mac shrinks them today, so the Wio would have to.

## Hardware
- ATSAMD51 at 120 MHz, 192 KB RAM, 512 KB program space
- 320x240 screen (not touch), 3 top buttons, 5-way joystick
- Accelerometer, light sensor, microphone, buzzer (beeps only), IR emitter
- Wi-Fi and Bluetooth LE through Arduino only. Wireless chip firmware updated with ambd_flash_tool, and
  Wi-Fi works (test sketch: `deskdisplay/WifiTest/`). Use the 2.4 GHz network: it failed to join the
  5 GHz one.
- microSD up to 16 GB. Nora has a card but not with her, so don't depend on it yet.
- No battery listed. Holds one program at a time, so modes must share one sketch.
- A full-screen 16-bit picture is 150 KB, most of the RAM. Draw pictures in strips.

## Arduino notes
- Debug log: the sketch prints lines starting with `#` over USB (the Mac helper ignores them).
- arduino-cli comes with Arduino IDE:
  `"/Applications/Arduino IDE.app/Contents/Resources/app/lib/backend/resources/arduino-cli"`
  (compile/upload with `--fqbn Seeeduino:samd:seeed_wio_terminal`)
- Board: Seeeduino Wio Terminal. Port: usbmodem.
- Boards URL: https://files.seeedstudio.com/arduino/package_seeeduino_boards_index.json
- Use the `TFT_eSPI` that comes with the board package, not one from the Library Manager.
- Upload fails: slide the power switch down twice quickly, then pick the port again.

## Current Spotify version
Run: `python3 ~/Desktop/noraswioterminal/spotify/helper/wio_spotify.py`
Stop it before uploading, because both use the same USB port.

The helper asks the Spotify desktop app for the song with AppleScript, shrinks the cover with `sips`,
and sends it over USB serial. Standard Python and macOS tools only.

- Mac to Wio, one per line: `HELLO` (answered with `wio-music`), `T:title`, `A:artist`, `S:status`,
  `P:position,length,playing`, `NOART`, or `ART` followed by 28,800 raw bytes (120x120, RGB565)
- Wio to Mac: `back`, `play`, `skip`

Nora has already fixed the button order and cover colors. They work, so don't "correct" them again.
