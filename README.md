# noraswioterminal

A desk display for the Seeed Wio Terminal with several modes. It runs on its own over Wi-Fi: it only needs a
cable for power and uploads.

Nora's IoT debut.....

![hippo] (https://media.giphy.com/media/v1.Y2lkPTc5MGI3NjExeXlnMTk2MXNxYjN1ODJ1bHlwc3ZpanBhdmN1aGkzYWJhdWNxZG43OCZlcD12MV9naWZzX3NlYXJjaCZjdD1n/11qCjC856PSmnm/giphy.gif)



| Mode | What it does |
|---|---|
| Clock | 12-hour time and date, set from the internet |
| Music | Shows what Spotify is playing, with buttons to control it (needs a Mac helper over USB for now) |
| System | Program space, memory, uptime, Wi-Fi, clock sync and server status |
| Texts | iPhone texts from chosen people take over the screen (not in the joystick list) |

Joystick left/right switches modes. The three top buttons belong to the mode on screen.

## How texts work

```
iPhone Shortcut ──https──▶ Cloudflare Worker ◀──http, every 5 s── Wio Terminal
 (on new message)          (keeps the newest text)                (unscrambles and shows it)
```

- An iPhone Shortcuts automation sends each new text from a chosen person to the server.
- The Wio asks the server for the newest text every 5 seconds.
- The Wio's Wi-Fi chip can't do https with `workers.dev`, so it uses plain http. To keep that private,
  the server scrambles every answer with AES-256-CTR and HMAC-SHA256, and the Wio uses a read-only code.
- A new text shows "New text from …" with one beep. The middle button shows the message, and left or right closes it.

## Repo

```
deskdisplay/
  DeskDisplay/     the main sketch: one tab per mode
  WifiTest/        checks Wi-Fi: connects, or lists nearby networks
  SecureTest/      checks https from the Wio
server/            Cloudflare Worker for texts
spotify/           the original Mac + USB music version
  helper/wio_spotify.py
```

## Setup

### Arduino IDE

1. Add the boards URL in Settings:
   `https://files.seeedstudio.com/arduino/package_seeeduino_boards_index.json`
2. Install **Seeed SAMD Boards**, then choose the board **Seeeduino Wio Terminal**.
3. In the Library Manager, install **Seeed_Arduino_rpcWiFi** and the libraries it asks for.
4. Use the `TFT_eSPI` screen library that comes with the board package, not one from the Library Manager.

If an upload fails, slide the power switch down twice quickly, then choose the port again.

### Wi-Fi chip firmware (one time)

```
cd ~ && git clone https://github.com/Seeed-Studio/ambd_flash_tool && cd ambd_flash_tool
python3 ambd_flash_tool.py erase
python3 ambd_flash_tool.py flash
```

The Wio connects to 2.4 GHz Wi-Fi. It may not join a 5 GHz network. Networks with a login or a sign-in page
(like eduroam) won't work.

### secrets.h

Each sketch folder needs a `secrets.h`. It's in `.gitignore` and is never committed.

```cpp
#define WIFI_NAME     "your wifi name"
#define WIFI_PASSWORD "your wifi password"

// DeskDisplay only: the texts server
#define SERVER_HOST "your-worker.your-subdomain.workers.dev"
#define DESK_CODE   "..."   // the phone's code: can send and read
#define WIO_CODE    "..."   // the Wio's code: read only
#define DESK_KEY    "..."   // 128 hex characters: AES key, then HMAC key
```

Make the codes and key with `openssl rand -hex 16` for each code and `openssl rand -hex 64` for the key.

### Server (Cloudflare Workers, free plan)

```
cd server && npm install
npx wrangler login
npx wrangler deploy
npx wrangler secret put DESK_CODE
npx wrangler secret put WIO_CODE
npx wrangler secret put DESK_KEY
```

Use the same values as in `secrets.h`. To send a pretend text from the Mac:

```
sh server/send-test.sh "hello"
```

### iPhone Shortcut

In the Shortcuts app, open **Automation**, then **Message**:
1. Under **Sender**, pick the person. Choose **Run Immediately**.
2. Add the action **Get Contents of URL**: `https://<your server>/text`.
3. Set **Method** to POST, and add the header `X-Code` with your DESK_CODE.
4. For the body, choose JSON with `from` = their name and `message` = Shortcut Input → Content.

If iOS won't accept an empty "Message Contains" field, type a space, then delete it.

To give each person a color, edit the list at the top of `texts.h`.

### Music (Mac helper)

```
python3 spotify/helper/wio_spotify.py
```

Stop the helper before uploading, because both use the same USB port.

## Planned

- Message board: text, doodles and photos sent from a phone, through the same server
- Music without the Mac, using the Spotify Web API
