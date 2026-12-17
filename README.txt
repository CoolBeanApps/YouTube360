0.8.0-dev.1
Copy the entire YouTube360 folder to USB or internal storage and launch
default.xex. For later developer builds, use Settings > App updates. The
updater checks public GitHub prereleases and asks before downloading.

Open Account > Get confirmation code after importing your Google setup.
Scan the QR code or enter the displayed code at Google's verification address.
For first-time setup, follow GOOGLE-SETUP.txt.

Choose Direct MP4 in Settings > Preferred quality. Save debug log is also in Settings. This developer
build needs testing on a physical Xbox for playback, sign-in and app updates.

0.7.0 STATUS
The app-side QR login, Google setup-file import, channel Subscribe/Unsubscribe
and timeline layout changes are built. GOOGLE REGISTRATION IS STILL REQUIRED.
The Google Cloud console was unavailable in the provided browser, so no actual
OAuth client was created. See GOOGLE-SETUP.txt for the remaining one-time step.
26 account/timeline checks, ten native QR UI lifecycle checks and independent
QR decoding pass on host adapters. Real Google sign-in/subscription writes
and this revision's controller
behavior have not been verified on a physical Xbox.

NEW IN 0.7.0
- Import Google's TV OAuth JSON with a file picker. No long client ID/secret
  entry on the Xbox keyboard. Sign in reloads the app-folder setup file, so it
  can be added after startup. A changed app registration clears the old account.
- Request the QR/device code in a background worker. Show a spinner while
  preparing, then Google's returned URL/code and a locally generated QR image.
  Opening Account starts the code request when configured and signed out.
  Polling, cancel, expiry/backoff and refresh-token persistence are retained.
- Channel pages have a Subscribe/Subscribed button, including channels opened
  from Search > Channels. Status/action requests run in background workers.
  Subscribe is idempotent. Unsubscribe deletes the viewer's actual subscription
  resource. Signed-out viewers go to sign-in and return to the same channel;
  returning from sign-in never automatically subscribes without a button press.
- Elapsed time is before the seek bar at its left edge; total duration is after
  its right edge. The knob, progress, chapter marks and scrub preview share one
  layout. The previous combined timestamp below the bar is removed.

HD IS STILL BLOCKED
Account OAuth does not complete YouTube playback attestation. No HD or 4K fix
is claimed in 0.7.0. The v0.6.0 native SABR reader remains experimental; its
1080p/30 compatible target, Google attestation limitation and unverified console
performance still apply below.

YouTube360 0.7.0 - QR account, channel subscription and player timeline revision

1080P STATUS: IMPLEMENTED TRANSPORT, LIVE CONSOLE PLAYBACK UNVERIFIED
This revision adds a native SABR/UMP VOD reader. It can request the selected
AVC and stereo AAC tracks, validate their MP4 initializations, reconstruct
media fragments and feed the existing paired player directly on the Xbox.
It uses no ZimaOS server, bridge, video proxy, MicroG or external decoder.

The host tests reconstructed and decoded 180 generated 1920x1080 AVC frames
and stereo AAC. These are real generated MP4 fragments carried through an
independent UMP fixture producer. They are NOT a successful live Google stream
or a physical Xbox decoding test. Native sources compile and link to an XEX.
Google's current live HD delivery and the console decoder remain unverified.

The selection target is AVC up to 1920x1080 at 30 fps, at most 12 Mbps, with
AAC-LC stereo up to 160 kbps. 1080p60 is not supported by this selection policy.
Some videos offer AVC HD only at 60 fps; this revision reports that limitation.
4K is not implemented. The bundled FFmpeg build has VP9 decoding disabled and
the current display path is configured up to 1080p. Raising a menu label or
stream limit would not establish working 4K. Google's 4K help identifies device
and codec support as requirements; enhanced-bitrate 1080p is Premium-specific.

NEW IN 0.6.0
- Select and prime SABR AVC/AAC when higher compatible HD descriptors have no
  direct URLs. Both initialized tracks and real media must arrive before the
  app accepts the selection. Explicit 1080p never silently becomes 360p.
- Stream through local native file handles into the paired player. There is no
  local HTTP server. Metadata/comment requests use a separate connection and
  client lock from ongoing video segment reads.
- Respect server backoff, retain opaque playback cookies/contexts, validate
  redirects, deduplicate segments and bound response/read-ahead memory.
- Cancel blocked media reads when stopping playback. Session ownership keeps
  an old playing pair alive while a replacement is being prepared.
- Restart nonseekable SABR tracks from the requested timestamp when seeking.
  The server chooses a fragment boundary, so a restart may land a few seconds
  before the exact target. Both tracks use the same clock origin. The legacy
  MP4 demuxer now reads 32/64-bit tfdt fragment decode timestamps.
- Stop and report authorization, stream attestation, malformed media or codec
  errors. No account bearer goes to Google media URLs. No proof-token minting,
  CAPTCHA/BotGuard solver or access-control workaround is included.
- Preserve SponsorBlock segment state when a replacement quality fails.

FIRST CONSOLE TEST
1. Install the ENTIRE USB/YouTube360 folder in a new YouTube360-070 app folder.
   Keep your existing build. Replacing only default.xex is insufficient.
2. Choose a public video that offers 1080p at 24/25/30 fps. Set playback quality
   explicitly to 1080p. Public HD testing does not require account setup.
3. Enable Settings > Debug overlay. Check the selected resolution and actual
   decoder information; a 1080p menu choice alone does not verify decoding.
4. Test play/pause, forward/back, comments during playback and stopping a video.
5. Use Settings > Save debug log after the HD attempt. youtube360-debug.log is
   written beside default.xex. If Google requires attestation or denies this
   console session, the app reports it; successful live HD is not promised.

The UI, category shelves, comments, counts and account controls from 0.5.0 are
retained below. These unchanged features still require console/account testing.

UI AND CONTROL CHANGES
- Loading overlays show only the animated spinner, including initial Home,
  video startup and search. Loading YouTube/Buffering labels are removed.
- Search uses staggered QWERTY rows plus a number row. Runtime label properties
  prevent numbers from being mistaken for translated menu IDs. X/Delete and
  Y/Space are footer hints with their blue/yellow glyphs. Their large editing
  buttons are removed; their physical shortcuts remain. Start submits search.
- Music, Gaming, News and Live open Home-style shelves instead of opening the
  Search screen. Each has four topic rows and a ten-minute cache. These are
  curated topic queries, not Google's personalized recommendation algorithm.
- Search results draw a selection border when the results control has focus.
- Comments opens its drawer immediately and fetches in a background worker.
  It uses the normal playback/render loop while waiting, with a drawer spinner.
  B can close during a request. Canceled/replaced results cannot populate a
  later drawer. A reads full text; Up/Down scrolls; Load more fetches another
  page. Playback is not deliberately paused or replaced for comments.
- Player has thumbs-up and thumbs-down icon buttons with counts to the left
  of each icon. A filled icon marks the viewer's rating. Selecting it again
  removes that rating. These actions require an authorized Google account.
- Public counts use Return YouTube Dislike. Dislikes are estimates, with visible
  attribution to returnyoutubedislike.com. Signed-in requests prefer Google's
  official like count. Missing counts remain unknown; they do not become zero.
  Counts cache for fifteen minutes; service errors back off and expire sooner.
- The bookmark-plus icon opens owned Google playlists. Select a playlist to
  save the current video. More playlists advances the list when available.
  Back cancels without submitting an insert. Watch Later is not emulated.
- Rating, counter and playlist requests run in background workers. Successful
  writes are displayed only after Google accepts them. A failed request shows
  its error. No live account write was performed during development/testing.
- The classic full-brightness logo, gradient controls, channel pages/search,
  library thumbnail shelves and SponsorBlock features from 0.4.0 are retained.

INSTALL
1. Copy the ENTIRE USB/YouTube360 folder into a new app folder, such as
   YouTube360-070. Keep the previous build. Do not replace only default.xex.
   New XML, icon PNGs and system/youtube360/polyfills.js are required.
2. To retain account/history/preferences, copy your own youtube360-google.json,
   youtube360-account.json, youtube360-preferences.json, youtube360-history.json
   and youtube360-settings.xml from the older app folder if present. Keep
   these private. Discard the older youtube360-player.json decoder cache.
3. Choose Settings > Preferred quality > Best available for compatibility.
   Selecting 720p/1080p requires that resolution and can report an error.
4. Use Account > Reconnect account if an older read-only grant was saved.
   Google approval is required before like/dislike and playlist-save actions.
5. Enable Settings > Debug overlay to inspect the requested/selected quality,
   last preparation reason, SponsorBlock segments and requested/observed skips.
6. After an unsuccessful 1080p attempt, Settings > Save debug log exports
   youtube360-debug.log beside default.xex. This new console log is needed to
   distinguish the console's actual response from the host's SABR-only result.

SPONSORBLOCK
Sponsors are on by default; intros/outros are optional in its settings. The
footer and debug panel distinguish enabled, disabled, no matching segments and
lookup failures. Requested seeks and observed jumps are counted separately.
Actual skip performance and the new UI still need a physical console test.

GOOGLE SIGN-IN: ONE-TIME APP SETUP
See GOOGLE-SETUP.txt for the updated file-import instructions.
The locally generated QR/device-code sign-in is retained. This build
has no borrowed Google app credentials and does not provide turnkey account
access without your registered TV OAuth client. A real account sign-in has
not been tested here.

1. In your Google Cloud project, enable YouTube Data API v3, configure the
   consent screen/audience and add yourself as a test user if applicable.
2. Create an OAuth client of type TVs and Limited Input devices.
3. Download its JSON, rename it youtube360-google.json, and place it beside
   default.xex. The installed/client_id layout and a simple client_id plus
   client_secret JSON are supported. Account > Google app setup also works.
4. Choose Account > Sign in, scan the QR code, enter the displayed user code
   if Google asks, and approve on Google's page. Keep the Xbox app open.
   A complete verification URI is used only when Google supplies one.
5. Sign out removes this Xbox's saved account. Remote grant removal is done
   through your Google account settings.

New sign-ins request the device-flow-supported youtube scope for ratings and
playlist saves. Existing read-only accounts must reconnect and approve this
access before using those controls. No write is sent before selecting an
action. Public counters and local history work while signed out.

Account catalogs and actions use the YouTube Data API. Playback is guest
playback, without an account bearer token. History/resume remain local, and
personalized signed-in Home recommendations are not implemented.
https://developers.google.com/identity/protocols/oauth2/limited-input-device
https://console.cloud.google.com/apis/credentials

VERIFICATION
Current checks: 292 baseline client/controller checks, 39 catalog/adaptive/
SponsorBlock checks, 36 category/action/count/HD negotiation checks, ten
asynchronous lifecycle checks, 30 paired-demux checks, SABR transport and
native ownership/cancellation checks, seven legacy MP4 timestamp checks and
UI/navigation/resource validation all pass.

The new SABR tests reconstruct and decode 180 generated 1920x1080 AVC frames
plus AAC on the host. The native 1,843-unit PowerPC build compiles and links.
Prior player-transform, QR and TLS check outputs are retained with their
original dates as historical evidence. They were not rerun for this revision.

See validation-notes.txt and the individual test outputs in the source ZIP.
Real Google live SABR media, account writes, new controller interactions,
uninterrupted console video during comments and native HD performance have
not been verified on a physical Xbox. Host tests are not console results.

LIMITS
SABR support is experimental and VOD-only. Live SABR, DRM, proof-token
requirements, AV1/VP9, 4K and future incompatible player changes remain
unsupported. No access denial or bot challenge is bypassed.
1080p software decode performance is unverified. Public channel pages show the
first video batch. Comments is read-only, capped at 200 entries per drawer,
and does not implement replies or posting. Account history/resume remain local.
Promoted browsing cards are omitted and separate ad playback is not requested;
removal of every server-inserted/in-stream advertisement is not established.

SOURCE AND ATTRIBUTION
SABR wire reference: https://github.com/LuanRT/googlevideo (MIT).
See LICENSE-GoogleVideo.txt and assets/GoogleVideo-LICENSE.txt.
UI reference: https://github.com/reisxd/TizenTube
Native player: https://github.com/brentdc-nz/XBMC-360
Recovered base commit: 20658be9228c7d433300e498f4fd5804a052a275.
Player transform discovery follows MIT-licensed https://github.com/yt-dlp/ejs.
Duktape 2.7.0 and core-js polyfills are MIT licensed. Their notices are included
in system/youtube360. No downloaded Google player JavaScript is bundled.
picojson is BSD licensed; QR-Code-generator by Project Nayuki is MIT licensed.
Original project licenses and original-app inspection notes are retained.
Classic YouTube logo: YouTube (2015-2017), see assets/README.txt. YouTube owns
its trademarks. The Mozilla curl CA bundle was retrieved 2026-10-22.
No proprietary SDK/compiler files or original Xbox YouTube binaries are bundled.
