# Xbox app updates

Copy the complete `YouTube360` folder from the ZIP to writable USB or internal
storage for the first installation. Launch `default.xex` and open **Settings →
App updates → Check GitHub for updates**. When a compatible release is
available, choose **Install version** and confirm **Download and restart**.
Startup checks are off by default and can be enabled in the same menu.

The updater downloads both release assets over HTTPS and checks their GitHub
SHA-256 digests. A separate installer verifies the extracted files and Xbox
executables before replacing the app. It keeps recovery copies while replacing
files. Google setup, account data, history, local settings and sources remain in
the installation folder.

## Preparing a GitHub release

1. Set the version and build channel in
   `native-source/xbmc360/youtube360/updates/UpdateVersion.h`.
2. Build both Xbox executables with `scripts/build.py`. Use
   `scripts/package.py --base-runtime /path/to/prior-runtime.zip` to generate the
   ZIP and manifest in `dist/`.
3. Create a release on **CoolBeanApps/YouTube360** with a tag matching the build
   version. For example, use `v0.8.0-dev.1` as a prerelease for the Developer
   channel, or `v0.8.0` as a regular release for the Official channel.
4. Attach `YouTube360-<version>-Xbox360.zip` and `YouTube360-Update.json` to the
   same release. The updater checks public releases with both assets.

Run the host update checks with `python3 tests/update_test.py`. To check the
actual release archives with the same code, pass
`--release dist/YouTube360-<version>-Xbox360.zip dist/YouTube360-Update.json`.
Confirm launching and installing a later release on a physical Xbox before
promoting the build.

The updater is adapted from the [Cool Bean Apps Jellyfin 360
updater](https://github.com/CoolBeanApps/Jellyfin360/tree/0a24e6b5f3001310db140de3e3c658286c72b6d5/xbmc360/jellyfin360).
Its source retains the original GPL-2.0-or-later notices.
