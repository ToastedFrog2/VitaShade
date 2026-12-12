# VitaShade 0.4

*Updated December 11, 2026*

Swipe down from the top of the PS Vita screen to adjust brightness and volume, toggle Wi-Fi and open other quick settings. VitaShade is an experimental kernel plugin for handheld PS Vita systems running taiHEN.

[**Download VitaShade v0.4**](https://github.com/ToastedFrog2/VitaShade/releases/download/v0.4/VitaShade-v0.4.zip) · [Installation](#manual-installation)

![VitaShade 0.4 demo on LiveArea with clock tuning, FPS stats and larger menus](preview.gif)

The demo shows all five pages with sample readings. The [first-time installation guide](#manual-installation) walks you through both files and the two lines to add in VitaShell.

![Airplane mode, Bluetooth and power controls](more.png)

## Manual installation

You’ll need a modded PS Vita with taiHEN running, [VitaShell](https://github.com/TheOfficialFloW/VitaShell/releases) installed, a computer and a USB data cable. VitaShade loads when the Vita starts. It doesn’t add an app bubble.

These steps use **×** to confirm and **○** to go back. If your Vita uses **○** to confirm, swap those two buttons in the instructions.

### 1. Download and unzip VitaShade

Download [VitaShade-v0.4.zip](https://github.com/ToastedFrog2/VitaShade/releases/download/v0.4/VitaShade-v0.4.zip) and extract it on your computer. GitHub also offers **Source code** archives. Those are for building the plugin yourself.

Only two files from the ZIP go on the Vita.

| File | What it does |
| --- | --- |
| `VitaShade.skprx` | Opens the panel and handles gestures |
| `VitaShadeAudio.suprx` | Connects the panel to the system clock and volume controls |

### 2. Copy both files to the Vita

1. Open **VitaShell**. Press **START** and set **SELECT button** to **USB**. Set **USB device** to the storage you use as `ux0:` (for example, your memory card or SD2Vita).
2. Close the settings, connect the Vita to the computer and press **SELECT**. Open the Vita drive on the computer.
3. Create a folder called `VitaShade` at the top of the drive and copy the two files into it. Eject the drive on the computer, then press **○** on the Vita to end USB mode.
4. In VitaShell, open `ux0:` → `VitaShade`. Mark both files with **□**, press **△** and choose **Copy**.
5. Press **○** until you reach the list of drives. Open `ur0:` and look for the `tai` folder. If it’s missing, use the **△** menu to create a folder named `tai`. Open `tai`, press **△** and choose **Paste**. Confirm the copy.

Check that both files appear directly inside `ur0:tai/`. The paths should be `ur0:tai/VitaShade.skprx` and `ur0:tai/VitaShadeAudio.suprx`.

### 3. Find and back up config.txt

The Vita reads a text file called `config.txt` to decide which plugins to load.

1. Look for `ux0:tai/config.txt` first. If it exists, use that file. Otherwise use `ur0:tai/config.txt`. Edit only one file. Both plugin paths still start with `ur0:`.
2. Highlight `config.txt` and choose **△ → Copy**. Go to `ux0:VitaShade/` and choose **△ → Paste**. This gives you a backup to restore if you make a mistake.
3. Return to the original `tai` folder. Highlight the original `config.txt` and press **×** to open it.

If neither folder contains `config.txt`, check that homebrew is active before continuing. Use [config-snippet.txt](config-snippet.txt) as a reference only. Replacing your configuration with it would erase the other entries.

### 4. Add two lines in VitaShell

Each line beginning with `*` starts a section. Keep the existing lines in place. Add each VitaShade path once, on its own line, before the next section begins.

**Under `*KERNEL`**

Highlight the last line of the section, or the heading itself if the section is empty. Press **△ → Insert empty line**, highlight the new line and press **×**. Enter this path exactly, accept it on the keyboard and return to the list of lines.

```text
ur0:tai/VitaShade.skprx
```

**Under `*main`**

Repeat those steps in the `*main` section and enter this path.

```text
ur0:tai/VitaShadeAudio.suprx
```

If a heading is missing, add it on a new line at the end of the file, then add its path below it. Keep the asterisk and capitalization. Leave existing headings in place without duplicating them.

### 5. Save, restart and try the panel

1. Press **○** to close the line editor, then **○** again if needed to exit the file. When VitaShell asks whether to save, press **×** to confirm.
2. Reopen `config.txt` and check that each path is under the correct heading. Close VitaShell, power the Vita off completely and turn it back on. If you normally activate homebrew after a restart, do that now.
3. On the home screen (LiveArea), start at the very top edge of the touchscreen, drag one finger down toward the middle and lift. The **Quick settings** panel should appear. Tap **×** in the top right to close it.

### If the panel doesn’t open

Check the two filenames in `ur0:tai/` and the spelling of both lines in the active `config.txt`. If the panel opens but the clock or volume is missing, check the `*main` entry. Restart after saving any corrections.

### Uninstall

Remove only the two VitaShade paths from `config.txt`. Keep the headings and all other lines. Save, restart, then delete `VitaShade.skprx` and `VitaShadeAudio.suprx` from `ur0:tai/`.

## Optional server plugins

VitaShade controls two separately installed services. Neither server is included. You can use the rest of the panel without them.

| Tile | Required installation | What the tile does |
| --- | --- | --- |
| FTP server | [ftpeverywhere](https://github.com/teakhanirons/ftpeverywhere) at `ur0:tai/ftpeverywhere.suprx` | Shows the Vita’s local address and default FTP port 1337. Starts or stops the shell module for this session. |
| SSH server | [VitaSSH](https://github.com/ToastedFrog2/ssh-vita) with its background service, kernel helper and matching `ur0:tai/vitassh_ctl.suprx` control module (control ABI 0x138) | Shows the local address and reported port. Requests a listener start or stop through VitaSSH. |

Follow the installation instructions on each server’s project page. Missing or incompatible helpers can make a tile unavailable. A second tap confirms a server change. Stopping a server can interrupt transfers or disconnect your current session. FTP is unencrypted, so use it only on a trusted network. VitaShade does not change the servers’ startup configuration, credentials or authentication settings.

## Using the panel

Start with one finger at the top edge, drag straight down about a fifth of the screen, then lift. A short pull springs back. Swipe the handle up, tap below the panel or tap × to dismiss. The panel closes after 20 seconds without input. A game can continue running underneath.

Swipe left or right across the tile row to browse 20 controls. The five dots track the current page. Brightness and volume stay in view. Each new pull starts on page one. Holding PS still opens the system Quick Menu.

* The renderer reuses a temporary 1.35 MiB panel buffer when available and releases it on close. Repeated frames reuse unchanged rows. The opaque theme avoids reading the underlying screen. Touch monitoring, network counters and any enabled FPS display still use some processing time.
* **Style** cycles five accent colors, three corner shapes and three opacity levels. Reset style preserves your layout. Preferences live in `ur0:data/VitaShade.prefs`. Removing the file and rebooting restores defaults.
* Submenus use 24 px text and 29 px headings. The header shows local 12-hour time with AM or PM, battery percentage, the system runtime estimate when available, and approximate network throughput in decimal KB/s. This counts successful socket data transfers through supported hooks, including local traffic. It does not inspect packet contents. The clock and volume require the supplied shell helper.

### Page one

* **Sound** mutes and restores the previous volume. The slider uses the Vita's 0–30 scale and honors AVLS.
* **Dim** lowers brightness to at most 8%. Tap again to restore your previous level. Dragging the brightness slider sets a new level.
* **Keep awake** cycles through 5 min, 15 min, 30 min, 1 hour, 2 hours and Off. Each tap starts the new duration. Hold for about a second and release to switch it off early. The timer continues when the panel closes.
* **Wi-Fi** changes the system Wi-Fi setting. Turning it off disconnects network sessions. Hold for network details. Hold Dim for Style.

### Page two

* **Airplane mode** takes two taps within four seconds. Enabling it can disconnect Wi-Fi and SSH.
* **Bluetooth** toggles the Bluetooth setting. Turn off Airplane mode first. Hold Bluetooth for paired devices.
* **Reboot** and **Power off** each need a tap, then a separate hold on the same tile within four seconds. When the progress bar fills and the label changes to Release, lift your finger. Sliding away cancels the action. Save any game progress first.

The radio tiles read the Vita’s [flight_mode and bt_enable settings](https://www.psdevwiki.com/vita/Talk%3ARegistry). They re-read the values after a write and show Try again if the update fails. The labels reflect the system settings.

### Page three · Connectivity

* **Network** shows the local IPv4 address and provides a Wi-Fi control.
* **BT devices** browses paired devices. Use Previous or Next to select one, then Connect or Disconnect. Pair new devices in Settings.
* **FTP server** and **SSH server** use the optional plugins listed above. FTP status reports whether its module is loaded. Allow a few seconds for the listener to start.

### Page four · Gaming

* **CPU profile** shows the reported CPU, GPU, bus and crossbar speeds. Saver, Balanced and Performance request 222, 333 and 444 MHz respectively for the CPU only. These three presets take effect when tapped.
* **Tune clocks** opens the CPU picker. Tap any clock card to select a different component. Lower and Higher preview the next speed. Tap Apply to request it or Back to discard the preview. Current readings appear above the controls. VitaShade checks the result and reports rejected or overridden requests.
* **System / Restore all** restores the original speeds for clocks VitaShade still controls. It leaves later changes by a game or another plugin alone. Changes are per session and are never re-applied at startup.
* **FPS counter** toggles the overlay. Hold the tile or open **CPU profile → FPS stats** for the latest, average, lowest and highest sampled rates. Reset stats starts a new session. The counter tracks primary display submissions over one-second intervals, skipping partial intervals and time spent browsing the panel. Values are approximate and may differ from a game's internal frame rate.
* **Screenshot** closes the panel and saves the next supported frame after a short delay as `ux0:data/VitaShade-XXXXXXXX.bmp`. Each full-size picture needs about 2 MiB. The capture stays on the Vita.
* **Touch input** pauses front or rear input for five minutes. The top-edge pull remains available. Choose Both enabled to restore input early.

#### Clock settings

| Component | Selectable speeds in MHz |
| --- | --- |
| CPU | 111, 166, 222, 333, 444, 500 with LOLIcon |
| GPU (ES4) | 55, 83, 111, 166, 222 |
| Bus | 55, 83, 111, 166, 222 |
| XBAR | 83, 111, 166 |

The 500 MHz option requires the [LOLIcon](https://github.com/dots-tb/LOLIcon) kernel module at startup. It needs a second tap within four seconds. Firmware and existing clock profiles can reject or override a request. VitaShade uses the installed clock service and reads back its reported speed. It does not measure the physical oscillator or apply a persistent clock lock. Higher speeds may increase heat or power use. Save progress first. See [PSVshell's clock tables](https://github.com/Electry/PSVshell/blob/master/src/oc.c) for the available steps.

### Page five · System

* **Battery** shows reported health, cycles, full capacity, temperature and voltage. **Storage** shows space on ux0, ur0, uma0 and imc0 when mounted.
* **Sleep** requires a second tap within four seconds.
* **Settings** opens the system settings app. Hold Settings for the experimental **Restart shell** request, then tap twice to confirm. Save your work first. This uses the [Recovery Menu launch request](https://github.com/DrinkingSubset/PS-Vita-Recovery-Menu-Project/blob/main/source/menu.c) from LiveArea. Firmware may reject or ignore it. It does not force-quit the shell or reboot the device.

## Troubleshooting

* Startup diagnostics are in `ur0:data/VitaShade.log` and `ur0:data/VitaShadeAudio.log`. For a one-time performance check, create an empty `ur0:data/VitaShade.benchmark` before reboot. Within three minutes, open the first page and leave it still for six seconds. The plugin removes the marker at startup and logs direct and cached frame submission rates (hundredths of FPS) and average paint times (microseconds). These measurements cover the overlay only. The first file records initial touch detection, radio settings and up to four panel openings and closings. It does not store touch coordinates.
* During the first three minutes after boot, creating an empty `ur0:data/VitaShade.preview` file requests a one-time test pull. It exercises the panel without generating input in another app. It cannot verify the physical touch sensor.
* A boot guard uses `ur0:data/VitaShade.pending`. After 30 seconds of normal startup the plugin removes it. If startup is interrupted and the marker remains, VitaShade skips loading on the next boot. Resolve any plugin conflict, then remove the marker to retry.
* If startup fails, hold L while booting to skip plugins on supported taiHEN setups. Restore the backup from `ux0:VitaShade/config.txt` to its original location or remove only the two VitaShade paths. Save and restart.
* Rendering requires fresh display frames. Static screens, other overlays, compatibility modes, lock screens and games that handle touch differently may behave differently. Input capture times out if drawing stops. The initiating contact can reach an app before the downward motion is recognized.

## Build from source

This section is for developers. For a first installation, use the [prebuilt ZIP and installation guide](#manual-installation).

Install [VitaSDK](https://vitasdk.org/) with taiHEN stubs, CMake and Make. Set VITASDK if it is not installed at ~/vitasdk. Run `./build.sh` for both plugin files in build/. Use `./package.sh` to run tests, build and generate VitaShade.zip. Run `./test.sh` with Clang or GCC and address and undefined-behavior sanitizers installed. Tests cover gestures, settings, clock changes against a simulated driver, 12-hour time, FPS statistics, timers and rendering. They cannot test firmware hooks.

The letter and icon masks are included. Optional preview regeneration uses Pillow with `./test.sh preview`. Set PYTHON to the desired interpreter. To regenerate src/art.h, run `python3 tools/art.py` with Pillow and internet access. That script verifies the Lato Bold source by SHA-256. See [the Lato license](tools/Lato-OFL.txt).

Technical references include [VitaSDK headers](https://github.com/vitasdk/vita-headers), [reVita](https://github.com/MERLev/reVita), [PSVshell](https://github.com/Electry/PSVshell) and [Quick Menu Plus](https://github.com/psv-plugins-archive/QuickMenuPlus), [VitaShell power actions](https://github.com/TheOfficialFloW/VitaShell/blob/master/settings.c) and [vitaQmBluetooth](https://github.com/Robpol86/vitaQmBluetooth).

## Support

❤️ If you'd like to support my work, [donate on Ko-fi](https://ko-fi.com/toastedfrog).
