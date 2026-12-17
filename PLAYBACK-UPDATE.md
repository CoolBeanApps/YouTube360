# YouTube 360 playback source update

This update uses the editable CoolBeanApps YouTube 360 v0.7.0 source at commit
`2e213ed09008d6fc52991c89ef9764f17adb65f0`. It uses the project's XBMC-based
player. The verification below covers this source revision.

## Direct MP4 playback

**Settings → Preferred quality → Direct MP4 (up to 360p)** selects one advertised
H.264/AAC MP4 with video and audio together. The app checks for a valid MP4
response before handing the stream to the player. If YouTube offers only
separate tracks or refuses the media request, the app reports the failure.
The existing HTTP trace identifies the response status and timing.

The debug log now records how long media preparation and player opening take.
It records when playback starts buffering and when it resumes, with queued
media time when the player can measure it and a snapshot of the decoder's drop
count. A buffering event can come from the connection, decoder, or presentation
path. Read it alongside the player and HTTP logs before assigning a cause.

## Build and console test

Rebuild `default.xex` with the Xbox 360 XDK and patched Wibo as described in
`BUILD.txt` and `toolchain/Linux-build-notes.md`. After building, pass
`YouTube360-v0.7.0-Experimental.zip` as `--base-runtime` to `scripts/package.py`
for the runtime assets.

Start with a public video in Direct MP4 mode on your usual connection. Confirm
it opens, plays for several minutes, and resumes after pausing and seeking.
Export the debug log after a stall. The log includes the mode, HTTP response,
open time, buffering duration, and decoder statistics. A private Google
setup or account file belongs on the console only.

Host checks passed for the source revision:

- 302 client checks, including 10 Direct MP4 checks for format selection,
  media verification, SponsorBlock lookup, and failed media requests.
- 39 catalog, adaptive playback, and SponsorBlock checks.
- 36 category, account action, and HD negotiation checks.
- 26 Google setup, subscription, and timeline checks.
- 30 paired demux checks.
- 10 production QR sign-in lifecycle checks with host API adapters.
- 6 buffering transition checks with host player adapters.
- Skin, keyboard, navigation, and texture validation.

The 0.8.0-dev.1 app was built with the Xbox toolchain. Live playback and Google
sign-in still need a physical Xbox test. See `GOOGLE-SETUP.txt` for TV OAuth
registration and the confirmation-code flow.

## Replay features for later iterations

Replay measures transfer waits, queued frames, and dropped frames separately.
That distinction informs the playback logging in this update. Its thumbnail
previews load small image sheets in a background worker, and its Most Replayed
graph uses separate video metadata. Those are useful patterns for the seek bar
once console playback is verified.

The earlier YouTube 360 source already has controller QWERTY search, Google QR
sign-in, comments, likes and dislikes, and SponsorBlock. The existing browsing
filters and SponsorBlock skips cover different kinds of content. Standard
in-stream ad behavior still needs live verification. Keep menu animation and
preview-loading work outside the playback hot path.

Replay's application code is MIT licensed with copyright notices for Pedro
Henrique Quadro and Samuel Ramos Gomez. Preserve both notices when reusing
covered code and check the separate notices for dependencies and assets. This
update implements the playback changes in the CoolBeanApps source.

Sources

- [Replay 360 Ultra implementation and license](https://github.com/samueljoseramosgomez/tube360-ultra/tree/v8.1.4)
- [Replay 360 Ultra seek preview source](https://github.com/samueljoseramosgomez/tube360-ultra/blob/v8.1.4/client/src/seek_preview.hpp)
- [Google TV device authorization](https://developers.google.com/identity/protocols/oauth2/limited-input-device)
