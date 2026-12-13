# Android builds and updates

Use the [LAN installer](README.md#test-on-your-phone) for a first install
or a case link. Use [adb](#phone-iteration) for direct iteration.
[Desktop updates](#desktop-updates-no-cable) let the Dev app fetch a
published build. The two apps have separate saves.

## Optional USB or wireless debugging

With Android SDK Platform Tools available, enable **USB debugging** in the
phone's Developer options, plug it in, and accept the debugging prompt. For
Wi-Fi, enable **Wireless debugging**, select **Pair device with pairing code**,
and run these commands from the checkout. Enter the pairing code at the
`adb pair` prompt. If ADB doesn't find the phone automatically, use the
address and connection port on the main Wireless debugging screen.

```powershell
$adb = 'native/.tools/android-sdk/platform-tools/adb.exe'
& $adb pair '<phone-ip>:<pairing-port>'
& $adb devices -l
# If the phone is missing from the list:
& $adb connect '<phone-ip>:<connection-port>'
```

Once the phone is listed as a device, append `-Install` to the [phone build command](README.md#test-on-your-phone). It installs the update with `adb install -r` and opens the game.
Add `-Serial <serial>` to select your phone if several devices are connected.
See [Android's ADB setup guide](https://developer.android.com/tools/adb#connect-to-a-device-over-wi-fi).

## Android Full game debug package

From the repository root in PowerShell:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/bootstrap-android.ps1
# For an x86_64 emulator:
powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/bootstrap-android.ps1 -Abi x86_64
```

The script downloads and verifies pinned JDK/SDK/NDK and build tools into
ignored `native/.tools`, accepts SDK licenses in that local SDK, generates a
local debug key, and builds the optimized connected game as `libmain.so`.
`tools/android-stage.ps1` stages the same [UI](assets/game-ui.txt) and
[artwork](assets/browser-art.txt) used by the Windows package, plus the font
and opening configuration, under ignored `native/build/android-assets/`. The
package reuses the source PNG sprite sheets and WebP terrain atlases. The
game loads these local assets through `gameAssetPath()` and SDL's Android
asset manager. Play works offline. The title shows the native version and
abbreviated source commit. Diagnostics record the full commit. Android uses
the root `package.json` version as its version name and orders player updates
by the major, minor and patch numbers. The minor and patch fields each support
values through 999. Legacy APKs used version code 1. The dev flavor keeps a
fixed version code (2000000000) so switching to an older branch's build is
never a downgrade.

Each invocation builds the `player` flavor (`-Dev` builds `dev`) at
`native/android/app/build/outputs/apk/<flavor>/debug/app-<flavor>-debug.apk` and
copies the verified APK to `artifacts/native-android/<abi>/app-debug.apk`
alongside the asset inventory and signature report. Use `-OutputDirectory`
to direct the copy and logs elsewhere. `-SetupOnly` stops after the toolchain,
staging and signing setup (`phone.ps1` uses it).
First setup needs network access and several GB of disk space. An existing native
workspace cache can be reused with `-ToolsRoot <absolute-path-to-native/.tools>`;
the selected tools path is recorded only in ignored `android/local.properties`.
A worktree can also link `native/.tools` to the primary checkout's cache.
Set `WAFFLE_ANDROID_GRADLE_HOME` to use a separate writable Gradle cache.

Use the SDK's `adb` with the matching booted device or emulator. Android
API 31 is the minimum, with compile/target API 35. The default APK is arm64.

```powershell
$adb = 'native/.tools/android-sdk/platform-tools/adb.exe'
$serial = 'emulator-5554' # Use the matching serial from adb devices -l.
$activity = 'org.waffle.nativedemo/.WaffleActivity'
& $adb -s $serial install -r artifacts/native-android/x86_64/app-debug.apk
& $adb -s $serial shell am start -W -n $activity
```

For the debug connected smoke, force-stop the activity and launch it with
`--ez waffle_smoke true`. It runs the desktop connected smoke with seed 42
and writes its captures to an app-private cache directory. The `WaffleSmoke`
logcat tag reports the exit status and capture directory. The normal launch
opens the title and keeps saves in the app's internal files directory.

For the emulator timegraph benchmark, configure the CMake `android` preset
for x86_64 in a separate build directory, then run the harness with `-Emulator`.
The arm64 preset and the harness without `-Emulator` remain the phone path.

```powershell
. native/tools/env.ps1
Push-Location native
cmake --preset android -DANDROID_ABI=x86_64 -B build/android-x86_64
cmake --build build/android-x86_64 --target waffle_parity
Pop-Location
& native/tools/benchmark-android-timegraph.ps1 -Emulator -Serial $serial
```

See [N05c](WORKLOG.md#n05c---android-full-game-package-and-emulator-validation)
for the emulator results. Physical Pixel 6 Pro validation remains open.

## Phone iteration

Two apps install side by side. Both pack every asset and follow the root
`package.json` for their version name:

| Flavor | Package | Launcher name | Notes |
|---|---|---|---|
| `player` | `org.waffle.nativedemo` | Laughing Waffle | The regular game. Offline, and the build for honest startup and memory timings. |
| `dev` | `org.waffle.nativedemo.dev` | Laughing Waffle Dev | [Developer cases and links](README.md#native-cases). Reads UI and art from `/sdcard/Android/data/org.waffle.nativedemo.dev/files/overlay/` first, and pulls builds from the desktop. |

`android-stage.ps1` writes ignored `native/build/android-assets/base/` (UI, font,
opening config) and `art/` (shared artwork, read-only), and Gradle packs both
into each APK. In the dev flavor (`WAFFLE_ASSET_OVERLAY`), each relative asset
read checks the overlay first and falls back to the APK. Saves stay per app.

A branch can add `native/build-profile.json` with a `title` (up to 40
characters), an optional `note` (up to 160), and a `newGame` of `standard` or
`regional-stages`. With a Regional Stages profile, both apps and the Windows
build show the prototype title and open the Regional Stages slot book when
you choose **New game**. In Dev, **Developer tools → New game · Standard rules**
opens the standard slot book with the seed you enter there. With a standard
profile or no profile file, **New game** starts the standard rules and
Developer tools offers **New game · Regional Stages**. Windows automation can
pin the title button's ruleset with `--new-game-ruleset standard`.

`tools/phone.ps1` deploys the dev app over adb and picks the fastest lane. It
reads the phone's `overlay/deploy.json` and redeploys only the stale lanes:

| Lane | Inputs | Action |
|---|---|---|
| `code` | `native/src`, `native/cmake`, `CMakeLists.txt`, `build-profile.json`, `android/` Gradle/Java/resources, `package.json` | Regenerate the starter cases, incremental `assembleDevDebug` on the Gradle daemon, then `adb install -r` |
| `ui` | staged `base/` | Push only the changed files |
| `art` | staged `art/` | Push only the changed files (everything on first deploy or beyond 24 changes) |

```powershell
# Sync every stale lane, restart the dev app, capture its log.
powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/phone.ps1
# Compare local inputs with the phone; changes nothing.
powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/phone.ps1 -Lane status
# One lane only (-Force redeploys even when it matches).
powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/phone.ps1 -Lane art
# Build, archive and install the player app.
powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/phone.ps1 -Lane player
# Wireless debugging: pair once, then connect with the port the phone shows.
powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/phone.ps1 -Pair <ip>:<pair-port> -NoLaunch
powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/phone.ps1 -Connect <ip>:<port>
```

The starter cases come from `native/build/dev/waffle_native_game.exe
--make-starter-cases`; the script builds the Windows game once if it is
missing. `-Lane launch` restarts the dev app and `-Lane logs` captures its log.
Each run writes `gradle-*.log`, `logcat.txt` (filtered), `logcat-full.txt` and
the pushed `deploy.json` to `artifacts/phone/<timestamp>/`. The run exits 1
when the app is not running after `-LogSeconds` (default 10) or its log shows a
fatal error. Player APKs are archived as
`artifacts/phone/apks/v<version>-<code>-<art>-player.apk`. The dev title
screen shows the build title and version, with the channel, branch, commit and
deployed lane hashes below.
Uninstalling either app deletes its saves, so the script never uninstalls.
Stop Huawei HiSuite before using adb; it holds the interface.

Wireless debugging works only while the phone is on Wi-Fi. Over Tailscale, use
the phone's tailnet address with `-Connect`. On mobile data use the desktop
updates below, not adb.

Screen fit: Android reports only the display cutout as unsafe
(`WaffleSurface`); SDL's default also counted the gesture edges and system bars.
Each change of window size or safe area is logged as
`Viewport <w>x<h> px, <ratio> px/dp, safe ...`.

## Desktop updates (no cable)

The dev app can also pull builds from the always-on desktop over Tailscale (or
the LAN at home), and install the player app from them:

```powershell
# Build both apps and publish them, with UI and art, for this branch.
powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/phone.ps1 -Lane publish
# One time: serve %LOCALAPPDATA%\WaffleDev on port 5190 from a logon task.
powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/dev-update-server.ps1 -Install
# Task state, health, and the published and retired slots. -Remove unregisters the task.
powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/dev-update-server.ps1 -Status
# Hide a slot from Builds or bring it back while its objects are still available.
powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/dev-update-server.ps1 -Retire <slot>
powershell -NoProfile -ExecutionPolicy Bypass -File native/tools/dev-update-server.ps1 -Restore <slot>
```

Each branch publishes to its own slot. `-Slot` sets a different slot name and
`-SkipPlayer` publishes the Dev app only. Labels come from the build profile
or the readable branch name, with `Main game` for `main`. Use `-Title` and
`-Note` to override the published labels. Builds show when the source tree
had uncommitted changes.

Files are stored once by SHA-256 under `objects/`, so slots share unchanged
art. A publish cleans up objects over an hour old that no active slot lists.
Retiring moves the manifest to `retired-slots/`. Restore checks that every
object is still present. If cleanup removed an object, publish to a fresh slot. See the
[known retire and restore problems](WORKPLAN.md#open-work) before reusing a retired name. Publishers and slot maintenance take turns through `publish.lock`.
Use matching `-Store <path>` and `-Port <port>` on both scripts for a separate
test store and foreground server.
The server gzips downloads when that helps. Every request needs the random key
in `key.txt`. `phone.ps1` bakes the key, the desktop's Tailscale and LAN
addresses and the code hash into its dev APKs as `assets/dev/update.json`
(Gradle `-PwaffleUpdateConfig`). Other builds, including the LAN install page's,
leave it out, so those builds cannot use the embedded updater configuration. Treat configured Dev APKs as private.

The connection is plain HTTP. Over Tailscale, WireGuard encrypts it; the LAN
fallback is unencrypted, so use it only on a trusted home network. The phone
checks that every downloaded APK is the expected package, signed with the same
debug key as the dev app, before it installs it.

That key is `native/.tools/android-debug.keystore`. Bootstrap keeps a copy at
`%LOCALAPPDATA%\WaffleDev\signing\` and restores it if the original goes
missing. A new key means uninstalling both apps from the phone, because Android
refuses updates signed with a different key. Worktrees often link `native/.tools`
to the primary checkout as a junction. `git worktree remove --force` follows that
junction and deletes the shared tools, so `rmdir` the junction first.

APKs are published as recipes (`tools/apk-recipe.mjs`): each zip entry of 32 KB
or more is a separate object, and the rest (headers, small files, signing block,
central directory) is one small glue object. The phone rebuilds the APK from
entries it already has in either installed app or the overlay, downloads the
rest, and checks every piece and the whole file against the published SHA-256.
A code change downloads about 5 MB (gzipped `libmain.so`); an art change, only
the changed images. Android still installs the whole rebuilt APK.

When the dev app comes to the front (at most every 30 s), it compares its slot
with the desktop and offers an update:

- UI and art: every changed file is downloaded and checked (SHA-256) before
  any is placed in the overlay, then the game restarts. About a second end to
  end. If placing fails partway, the deploy record marks those lanes stale, so
  the next update or adb push redoes them.
- Code: rebuilds and installs its APK through Android's package installer, then
  restarts. On Cam's Pixel each install needs Android's confirmation, and
  Google Play Protect flags it ("Install anyway" or "Install without scanning",
  which asks for the fingerprint). adb installs skip both, so prefer `phone.ps1`
  for code when the phone is reachable.

"Not now" hides that exact build until something newer is published. Open
**Builds** from the Dev title screen or by long-pressing the Dev app icon.
The current build appears first, followed by recent publishes. **Show N older
builds** reveals slots published more than 14 days ago. Use **Play in Dev** to
switch slots or **Update** to refresh the current one. The same screen can
install or update **Laughing Waffle** from a slot's player APK. Android shows
older APKs as "older than installed" and blocks downgrades. In-app and adb
deploys share `overlay/deploy.json`.

The [LAN install page](README.md#test-on-your-phone) serves whole APKs to a phone
browser on the same network and is still the way to share a build with someone
whose phone is not set up for desktop updates.
