# Nora's Wio Terminal desk display

One small desk device with several modes, running on a Seeed Wio Terminal.
**Goal: it works on its own over Wi-Fi, with no Mac connected.** Only power and uploads need a cable.

## Controls
- Home: joystick up/down/left/right moves between tiles, press opens one. Middle button: play/pause.
- Other modes: joystick left/right switches modes, press goes back to Home.
- Nora plans to redesign the whole UI herself. Keep looks in theme.h and one file per screen.

## Working with Nora
- New to Arduino. Knows some Terminal. On a MacBook Air, has Spotify Premium.
- Plan first. Don't start building a feature until she says so.
- Keep replies short, no fluff. Give commands that can be pasted as they are.
- She edits code herself, so read the current files before changing anything.

## The plan

### Modes
| Mode | What it does | Status |
|---|---|---|
| Music | Shows what Spotify is playing, with buttons to control it | Works over Wi-Fi, no Mac |
| Startup | ASCII cat walking above "loading..." while everything connects | Built |
| Home | 4 tiles: Time, Music, Texts, Settings. First screen after startup | Built (placeholder design) |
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

Step 5 is done (Wi-Fi only, decided 2026-12-26). `spotify/` stays in the repo as the old Mac version.

### Repo
```
noraswioterminal/
├── CLAUDE.md
├── server/                  Cloudflare Worker: https://nora-desk.amernor.workers.dev
│   ├── src/index.js           POST /text (from Shortcut), GET /latest (Wio polls every 5 s)
│   ├── src/spotify.js         Spotify sign-in and /music routes for the Wio
│   ├── src/util.js            scramble(), reply(), forScreen()
│   ├── wrangler.jsonc         deploy: cd server && npx wrangler deploy
│   └── send-test.sh           sends a pretend text: sh server/send-test.sh "hi"
├── spotify/                   the old Mac + USB version (no longer used by DeskDisplay)
│   ├── wiomusic/WioMusic.ino
│   └── helper/wio_spotify.py
└── deskdisplay/               (name not final)
    ├── WifiTest/              Wi-Fi check: connects, shows IP or nearby networks
    ├── SecureTest/            https check: works for www.cloudflare.com, hangs for workers.dev
    └── DeskDisplay/
        ├── DeskDisplay.ino    starts up, top bar, switches modes (mode list), joystick
        ├── common.h           screen, button pins
        ├── theme.h            all colors, fonts and spacing (for Nora's redesign)
        ├── boot.h             startup screen; a FreeRTOS task draws the cat while Wi-Fi blocks
        ├── bootart.h          picks the startup art (BOOT_ART: a name or "random"), list of all art
        ├── art_cat.h          the cat frames as plain text, one art_<name>.h per design
        ├── art_pigeon.h       the pigeon frames
        ├── home.h             Home: 4 tiles, each redraws only when its content changes
        ├── network.h          keeps Wi-Fi connected
        ├── clock.h            12-hour time + date from NTP, New York time zone
        ├── system.h           System mode: program space, memory, Wi-Fi, clock sync, helper
        ├── texts.h            polls the server, takes over the screen for a new text
        ├── deskcrypto.h       AES-256-CTR + HMAC-SHA256 for unscrambling texts
        ├── messages.h         planned
        ├── music.h            Spotify over Wi-Fi via the server, JPEG covers shrunk to 120x120
        ├── serverlink.h       shared http connection to the server, unscrambling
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
- The "Message Contains" row must be deleted entirely (the ⊖ button). Left with an empty box, it
  matched nothing, so his texts never triggered the automation. Fixed 2026-12-26: texts with words
  now arrive. Running the automation by hand sends an empty message (there's no text to read).
- An empty header row in Get Contents of URL makes Cloudflare refuse the request with a 400.
- iOS 27. The message value is the trigger's Message > Content (speech-bubble token).
- Still to test: phone locked, and group chats.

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

### Music over Wi-Fi (built)
- Spotify developer app on the Personal tier (owner needs Premium, up to 5 extra users). Redirect URI:
  `https://nora-desk.amernor.workers.dev/spotify/callback`. Cloudflare secrets `SPOTIFY_CLIENT_ID`,
  `SPOTIFY_CLIENT_SECRET`.
- Sign in: open `https://nora-desk.amernor.workers.dev/spotify/login?code=<DESK_CODE>` in a browser.
  Spotify logins last 6 months from sign-in (refreshing doesn't extend it). The System page shows the
  days left and turns yellow under 14 days.
- The server does all Spotify calls (the Wio can't do https to Spotify), caches now-playing for 2 s,
  and serves `/music` scrambled like texts. Covers come from `/music/art?id=` as plain JPEG with a
  Content-Length.
- The Wio checks every 3 s while Music is on screen, 15 s otherwise. The progress bar ignores
  corrections of 2 s or less, so it doesn't jump back.
- Covers: about 15 to 50 KB JPEGs at 300 px, decoded with TJpg_Decoder at half size and shrunk to
  120x120. The Music sprites (~49 KB) are freed while a cover decodes, or there isn't enough memory.
- Buttons keep the Mac version's behaviour: left (WIO_KEY_A, "back") = next track, right
  (WIO_KEY_C, "skip") = previous track, middle = play/pause. Don't "correct" this.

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
- Libraries: Seeed_Arduino_rpcWiFi (and what it pulls in), TJpg_Decoder, and Arduino's SD (TJpg_Decoder
  won't compile without SD.h, even though the card isn't used).
- Upload with arduino-cli using `compile --upload`: a separate `upload` once sent a stale build.
- Upload fails: slide the power switch down twice quickly, then pick the port again.
  This also rescues the Wio when a failed upload leaves it invisible on USB.
- The port name changes (usbmodem101, usbmodem1101...). Use `ls /dev/cu.usbmodem*`.

## Old Mac Spotify version (spotify/, kept for reference)
Run: `python3 ~/Desktop/noraswioterminal/spotify/helper/wio_spotify.py`
Stop it before uploading, because both use the same USB port.

The helper asks the Spotify desktop app for the song with AppleScript, shrinks the cover with `sips`,
and sends it over USB serial. Standard Python and macOS tools only.

- Mac to Wio, one per line: `HELLO` (answered with `wio-music`), `T:title`, `A:artist`, `S:status`,
  `P:position,length,playing`, `NOART`, or `ART` followed by 28,800 raw bytes (120x120, RGB565)
- Wio to Mac: `back`, `play`, `skip`

Nora has already fixed the button order and cover colors. They work, so don't "correct" them again.
