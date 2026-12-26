#!/usr/bin/env python3
"""Sends what Spotify is playing on this Mac to a Wio Terminal running WioMusic.

Run it with:  python3 wio_spotify.py      Stop it with Control-C.
Uses only tools that come with macOS and Python, so there is nothing to install.
"""
import glob
import os
import select
import struct
import subprocess
import sys
import tempfile
import time
import tty
import unicodedata

ART = 120  # must match the number in WioMusic.ino

# Spotify is only asked if it is already open, so this never launches it.
ASK_SPOTIFY = '''
if application "Spotify" is running then
  tell application "Spotify"
    if player state is stopped then return "stopped"
    set d to character id 31
    set t to current track
    set art to ""
    try
      set art to artwork url of t
    end try
    -- Copy each value out of Spotify before working with it
    set theState to (player state as text)
    set theName to (get name of t)
    set theArtist to (get artist of t)
    set thePosition to (get player position)
    set theLength to (get duration of t)
  end tell
  return theState & d & theName & d & theArtist & d & (thePosition as text) & d & (theLength as text) & d & art
end if
return "closed"
'''
COMMANDS = {"back": "next track", "play": "playpause", "skip": "previous track"}


def applescript(script):
    r = subprocess.run(["osascript", "-e", script], capture_output=True, text=True, timeout=60)
    if r.returncode:
        raise RuntimeError(r.stderr.strip())
    return r.stdout.rstrip("\n")


def plain(text):
    """The Wio's font only has basic letters, so turn é into e, and so on."""
    for a, b in {"‘": "'", "’": "'", "“": '"', "”": '"', "–": "-", "—": "-",
                 "…": "...", "ø": "o", "Ø": "O", "ß": "ss", "æ": "ae", "Æ": "AE"}.items():
        text = text.replace(a, b)
    text = "".join(c for c in unicodedata.normalize("NFKD", text) if not unicodedata.combining(c))
    return "".join(c if " " <= c <= "~" else "?" for c in text)[:180]


def number(text):
    """Read a number from AppleScript, which may write 42.5 as 42,5."""
    try:
        return int(float(text.replace(",", ".")))
    except ValueError:
        return 0


def bmp_to_screen(data):
    """Turn a 24 or 32-bit BMP into the 16-bit pixels the Wio's screen uses."""
    start = struct.unpack_from("<I", data, 10)[0]
    w, h = struct.unpack_from("<ii", data, 18)
    size = struct.unpack_from("<H", data, 28)[0] // 8
    if w != ART or abs(h) != ART or size not in (3, 4):
        raise ValueError("unexpected picture format")
    row = (w * size + 3) // 4 * 4
    out = bytearray()
    for y in range(ART):
        line = start + (ART - 1 - y if h > 0 else y) * row
        for x in range(ART):
            b, g, r = data[line + x * size: line + x * size + 3]
            out += struct.pack(">H", (r & 0xF8) << 8 | (g & 0xFC) << 3 | b >> 3)
    return bytes(out)


def get_art(url):
    if not url.startswith("https://"):
        return None
    try:
        with tempfile.TemporaryDirectory() as d:
            jpg, bmp = os.path.join(d, "cover.jpg"), os.path.join(d, "cover.bmp")
            subprocess.run(["curl", "-fsSL", "-m", "10", "-o", jpg, "--", url],
                           check=True, capture_output=True)
            subprocess.run(["sips", "-z", str(ART), str(ART), "-s", "format", "bmp", jpg, "--out", bmp],
                           check=True, capture_output=True, timeout=20)
            with open(bmp, "rb") as f:
                return bmp_to_screen(f.read())
    except (OSError, ValueError, struct.error, subprocess.SubprocessError) as e:
        print("Couldn't load this album cover:", e)
        return None


class Wio:
    def __init__(self, path):
        self.fd = os.open(path, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
        self.waiting = b""
        tty.setraw(self.fd)

    def send(self, data):
        if isinstance(data, str):
            data = data.encode("ascii") + b"\n"
        while data:
            if not select.select([], [self.fd], [], 5)[1]:
                raise OSError("the Wio Terminal stopped responding")
            data = data[os.write(self.fd, data[:1024]):]

    def lines(self, wait):
        """Lines received from the Wio, waiting up to `wait` seconds for some."""
        if select.select([self.fd], [], [], wait)[0]:
            got = os.read(self.fd, 256)
            if not got:
                raise OSError("unplugged")
            self.waiting += got
        *done, self.waiting = self.waiting.split(b"\n")
        return [l.decode("ascii", "ignore").strip() for l in done]

    def close(self):
        os.close(self.fd)


def find_wio():
    for path in sys.argv[1:] or sorted(glob.glob("/dev/cu.usbmodem*")):
        wio = None
        try:
            wio = Wio(path)
            wio.send("")
            wio.send("HELLO")
            end = time.time() + 2
            while time.time() < end:
                if "wio-music" in wio.lines(0.2):
                    print("Connected to the Wio Terminal on", path)
                    return wio
        except OSError as e:
            print(f"Can't use {path}: {e}. If Arduino's Serial Monitor is open, close it.")
        if wio:
            wio.close()
    return None


def run(wio):
    shown_song = shown_art = last_state = None
    while True:
        try:
            answer = applescript(ASK_SPOTIFY)
        except (RuntimeError, subprocess.TimeoutExpired) as e:
            answer = "blocked"
            if last_state != answer:
                print("Couldn't ask Spotify:", e)
                if "-1743" in str(e):  # the Mac's code for "not allowed"
                    print("Check System Settings > Privacy & Security > Automation, "
                          "and allow Terminal to control Spotify.")
        parts = answer.split("\x1f")
        if len(parts) == 6:
            state, name, artist, position, length, art_url = parts
            if (name, artist) != shown_song:
                shown_song = (name, artist)
                print("Now playing:", name, "-", artist)
                wio.send("T:" + plain(name))
                wio.send("A:" + plain(artist))
            wio.send("S:")
            wio.send(f"P:{number(position)},{number(length) // 1000},{int(state == 'playing')}")
            if art_url != shown_art:
                shown_art = art_url
                art = get_art(art_url)
                if art:
                    wio.send("ART")
                    wio.send(art)
                else:
                    wio.send("NOART")
        else:
            if answer != last_state:
                shown_song = None
                wio.send("T:" + {"closed": "Spotify is closed", "stopped": "Nothing playing"}
                         .get(answer, "Can't see Spotify"))
                wio.send("A:")
                if shown_art != "":
                    shown_art = ""
                    wio.send("NOART")
            wio.send("P:0,0,0")
        last_state = answer if len(parts) != 6 else "song"

        # Wait a second for the next check, or act at once on a button press
        end = time.time() + 1
        while time.time() < end:
            pressed = [COMMANDS[l] for l in wio.lines(max(0, end - time.time())) if l in COMMANDS]
            for command in pressed:
                try:
                    applescript('if application "Spotify" is running then '
                                f'tell application "Spotify" to {command}')
                except (RuntimeError, subprocess.TimeoutExpired) as e:
                    print("Spotify didn't accept that button:", e)
            if pressed:
                time.sleep(0.2)
                break


def main():
    print("Looking for the Wio Terminal... (Control-C to stop)")
    told = False
    while True:
        wio = find_wio()
        if not wio:
            if not told:
                print("Not found yet. Is it plugged in, with WioMusic uploaded? I'll keep looking.")
                told = True
            time.sleep(2)
            continue
        told = False
        try:
            run(wio)
        except OSError as e:
            print("Lost the Wio Terminal:", e)
        finally:
            wio.close()
        time.sleep(2)


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        print("\nStopped.")
