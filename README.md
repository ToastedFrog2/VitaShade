# VitaShade

*Updated December 11, 2026*

A pull-down Quick settings panel for a handheld PS Vita running taiHEN. This is an experimental kernel plugin. Back up your active configuration before installing.

![VitaShade 0.4 on LiveArea showing all five pages, CPU and GPU tuning, FPS stats, battery details and themes](preview.gif)

**Development preview · v0.4** — Swipe through five pages, tune CPU and GPU speeds, and check session FPS stats. The demo shows the larger menus and 12-hour clock with sample readings. The 500 MHz option requires [LOLIcon](https://github.com/dots-tb/LOLIcon).

**Backup release · v0.2** — The downloadable backup and source on this branch have two pages. The screenshot below shows the second page of that version.

![Second page with sample values](more.png)

## Optional server plugins for the development preview

The v0.2 backup release has no server tiles. The development build controls two separately installed services. VitaShade does **not** include either server. Both are optional for the rest of the panel.

| Tile | Required installation | What the tile does |
| --- | --- | --- |
| FTP server | [ftpeverywhere](https://github.com/teakhanirons/ftpeverywhere) at `ur0:tai/ftpeverywhere.suprx` | Shows the Vita’s local address and default FTP port 1337. Starts or stops the shell module for this session. |
| SSH server | [VitaSSH](https://github.com/ToastedFrog2/ssh-vita) with its background service, kernel helper and matching `ur0:tai/vitassh_ctl.suprx` control module (control ABI 0x138) | Shows the local address and reported port. Requests a listener start or stop through VitaSSH. |

Use the server's own installation instructions. Keep an existing installation in place. Missing or incompatible helpers can make a tile unavailable. A second tap confirms a server change. Stopping a server can interrupt transfers or disconnect your current session. FTP is unencrypted, so use it only on a trusted network. VitaShade does not change the servers’ startup configuration, credentials or authentication settings.

## Using the v0.2 panel

Start with one finger at the top edge, drag straight down about a fifth of the screen, then lift. A short pull springs back. Swipe the handle up, tap below the panel or tap × to dismiss. The panel closes after 20 seconds without input. A game can continue running underneath.

Swipe left across the tiles to reach page two. Swipe right to go back. The sliders stay in place. The two dots show which page is active. Each new pull starts on page one. Holding PS still opens the system Quick Menu.

### Page one

* **Sound** mutes and restores the previous volume. The slider uses the Vita's 0–30 scale and honors AVLS.
* **Dim** lowers brightness to at most 8%. Tap again to restore your previous level. Dragging the brightness slider sets a new level.
* **Keep awake** cycles through 5 min, 15 min, 30 min, 1 hour, 2 hours and Off. Each tap starts the new duration. Hold for about a second and release to switch it off early. The timer continues when the panel closes.
* **Sleep** requires a second tap within four seconds.
* The clock uses local 24-hour time. Battery is sampled on opening. An unavailable volume and missing clock indicate that the shell helper has not connected.

### Page two

* **Airplane mode** takes two taps within four seconds. Enabling it can disconnect Wi-Fi and SSH.
* **Bluetooth** toggles the Bluetooth setting. Turn off Airplane mode first.
* **Reboot** and **Power off** each need a tap, then a separate hold on the same tile within four seconds. When the progress bar fills and the label changes to Release, lift your finger. Sliding away cancels the action. Save any game progress first.

The radio tiles read the Vita’s [flight_mode and bt_enable settings](https://www.psdevwiki.com/vita/Talk%3ARegistry). They re-read the values after a write and show Try again if the update fails. The labels reflect the system settings, not an independent measurement of radio activity.

## Manual installation

1. Copy both plugin files into `ur0:tai/`. Disable previous swipe-menu entries first.
2. Merge the paths in [config-snippet.txt](config-snippet.txt) under the matching headers in the active taiHEN config. Place VitaShade.skprx under `*KERNEL` and VitaShadeAudio.suprx under `*main`. Keep existing sections and unrelated plugins.
3. Reboot. Check LiveArea first. Test a normal PS tap and then a long hold.
4. To uninstall, remove both VitaShade paths and reboot before deleting the binaries. No patch to Sony's menu files needs reversing.

## Troubleshooting

* Startup diagnostics are in `ur0:data/VitaShade.log` and `ur0:data/VitaShadeAudio.log`. The first file records initial touch detection, radio settings and up to four panel openings and closings. It does not store touch coordinates.
* During the first three minutes after boot, creating an empty `ur0:data/VitaShade.preview` file requests a one-time test pull. It exercises the panel without generating input in another app. It cannot verify the physical touch sensor.
* A boot guard uses `ur0:data/VitaShade.pending`. After 30 seconds of normal startup the plugin removes it. If startup is interrupted and the marker remains, VitaShade skips loading on the next boot. Resolve any plugin conflict, then remove the marker to retry.
* If startup fails, hold L while booting to skip plugins on supported taiHEN setups. Remove both VitaShade entries from the active config and reboot.
* Rendering requires fresh display frames. Static screens, other overlays, compatibility modes, lock screens and games that handle touch differently may behave differently. Input capture times out if drawing stops. The initiating contact can reach an app before the downward motion is recognized.

## Build from source

Install [VitaSDK](https://vitasdk.org/) with taiHEN stubs, CMake and Make. Set VITASDK if it is not installed at ~/vitasdk. Run `./build.sh` for both plugin files in build/. Use `./package.sh` to run tests, build and generate VitaShade.zip. Run `./test.sh` with Clang or GCC and address and undefined-behavior sanitizers installed. Tests cover gestures, settings, confirmation gestures, timer expiry and pixels. They cannot test firmware hooks.

The letter and icon masks are included. Optional preview regeneration uses Pillow with `./test.sh preview`. Set PYTHON to the desired interpreter. To regenerate src/art.h, run `python3 tools/art.py` with Pillow and internet access. That script verifies the Lato Bold source by SHA-256. See [the Lato license](tools/Lato-OFL.txt).

Technical references include [VitaSDK headers](https://github.com/vitasdk/vita-headers), [reVita](https://github.com/MERLev/reVita), [PSVshell](https://github.com/Electry/PSVshell) and [Quick Menu Plus](https://github.com/psv-plugins-archive/QuickMenuPlus), [VitaShell power actions](https://github.com/TheOfficialFloW/VitaShell/blob/master/settings.c) and [vitaQmBluetooth](https://github.com/Robpol86/vitaQmBluetooth).

## Support

❤️ If you'd like to support my work, [donate on Ko-fi](https://ko-fi.com/toastedfrog).
