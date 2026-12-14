# VitaShade 0.4.3

*Updated December 13, 2026*

Swipe down from the top of the PS Vita screen to adjust brightness and volume, toggle Wi-Fi and open other quick settings. VitaShade is a kernel plugin for handheld PS Vita systems running taiHEN. It’s still in active development.

[**Download VitaShade v0.4.3**](https://github.com/ToastedFrog2/VitaShade/releases/download/v0.4.3/VitaShade-v0.4.3.zip) · [Installation](#manual-installation)

![VitaShade demo on LiveArea with clock tuning, FPS stats and larger menus](preview.gif)

The demo shows all five pages with sample readings.

## Manual installation

**Already installed?** Replace both plugin files in `ur0:tai/` and reboot. Keep your existing `config.txt` entries.

1. Extract `VitaShade-v0.4.3.zip` and copy `VitaShade.skprx` and `VitaShadeAudio.suprx` to `ur0:tai/`.
2. Use `ux0:tai/config.txt` if it exists, otherwise `ur0:tai/config.txt`. Back up the file, then open it in VitaShell.
3. Add each path under its matching heading. Keep existing entries and only add a heading if it’s missing.

   ```text
   *KERNEL
   ur0:tai/VitaShade.skprx

   *main
   ur0:tai/VitaShadeAudio.suprx
   ```

4. Save `config.txt`, reboot the Vita, then swipe down from the top center of the home screen to open VitaShade.

## Optional server plugins

VitaShade controls two separately installed services. Neither server is included. You can use the rest of the panel without them.

| Tile | Required installation | What the tile does |
| --- | --- | --- |
| FTP server | [ftpeverywhere](https://github.com/teakhanirons/ftpeverywhere) at `ur0:tai/ftpeverywhere.suprx` | Shows the Vita’s local address and default FTP port 1337. Starts or stops the shell module for this session. |
| SSH server | [VitaSSH](https://github.com/ToastedFrog2/ssh-vita) with its background service, kernel helper and matching `ur0:tai/vitassh_ctl.suprx` control module (control ABI 0x138) | Shows the local address and reported port. Requests a listener start or stop through VitaSSH. |

Follow the installation instructions on each server’s project page. Missing or incompatible helpers can make a tile unavailable. A second tap confirms a server change. Stopping a server can interrupt transfers or disconnect your current session. FTP is unencrypted, so use it only on a trusted network. VitaShade does not change the servers’ startup configuration, credentials or authentication settings.

## Using the panel

On LiveArea and the lock screen, the rightmost 160 pixels of the top edge are reserved for notifications and unlocking. In games, the full top edge is available.

Start with one finger at the top edge, drag straight down about a fifth of the screen, then lift. A short pull springs back. Swipe the handle up, tap below the panel or tap × to dismiss. The panel closes after 20 seconds without input. A game can continue running underneath.

Swipe left or right across the tile row to browse 20 controls. The five dots track the current page. Brightness and volume stay in view. Each new pull starts on page one. Holding PS still opens the system Quick Menu.

* The renderer reuses a temporary 1.35 MiB panel buffer when available and releases it on close. Repeated frames reuse unchanged rows. The opaque theme avoids reading the underlying screen. Touch monitoring, network counters and any enabled FPS display still use some processing time.
* **Edit** lets you swap tiles. Tap a tile, swipe to another page if needed, then tap its replacement. Tap **Save** to keep the layout or **Cancel** to discard it. **Reset order** restores the five pages listed below when you tap **Save**. It keeps your style settings.
* **Style** cycles five accent colors, three corner shapes and three opacity levels. Reset style preserves your layout. Preferences live in `ur0:data/VitaShade.prefs`. Removing the file and rebooting restores defaults.
* Submenus use 24 px text and 29 px headings. The header shows local 12-hour time with AM or PM, battery percentage, the system runtime estimate when available, and approximate network throughput in decimal KB/s. This counts successful socket data transfers through supported hooks, including local traffic. It does not inspect packet contents. The clock reads local time directly from the Vita.

### Page one

* **Sound** mutes and restores the previous volume. The slider uses the Vita's 0–30 scale and honors AVLS. If the audio helper stops responding, the slider keeps its last reading. When Sound shows Offline, volume adjustments resume automatically once the helper reconnects.
* **Dim** lowers brightness to at most 8%. Tap again to restore your previous level. Dragging the brightness slider sets a new level. Hold Dim for Style.
* **Keep awake** cycles through 5 min, 15 min, 30 min, 1 hour, 2 hours and Off. Each tap starts the new duration. Hold for about a second and release to switch it off early. The timer continues when the panel closes.
* **Wi-Fi** changes the system Wi-Fi setting. Turning it off disconnects network sessions. Hold the tile for network details. If Wi-Fi doesn’t reconnect automatically after you turn it back on, select your network in **Settings → Network → Wi-Fi Settings**.

### Page two

* **Airplane mode** takes two taps within four seconds. Enabling it can disconnect Wi-Fi and SSH.
* **Bluetooth** toggles the Bluetooth setting. Turn off Airplane mode first. Hold Bluetooth for paired devices.
* **Reboot** and **Power off** each need a tap, then a separate hold on the same tile within four seconds. When the progress bar fills and the label changes to Release, lift your finger. Sliding away cancels the action. Save any game progress first.

Wi-Fi and Bluetooth use the matching `VitaShadeAudio.suprx` helper included in the ZIP. Install both files together, including when updating. **On** means the feature is enabled. To check a connection, open **Network** for your IP address or **BT devices** for paired devices. If a request fails, the tile shows **Try again**.

### Page three · Connectivity

* **Network** shows the local IPv4 address and provides a Wi-Fi control.
* **BT devices** browses paired devices. Use Previous or Next to select one, then Connect or Disconnect. Pair new devices in Settings.
* **FTP server** and **SSH server** use the optional plugins listed above. FTP status reports whether its module is loaded. Allow a few seconds for the listener to start.

### Page four · Gaming

* **CPU profile** shows the reported CPU, GPU, bus and crossbar speeds. Saver, Balanced and Performance request 222, 333 and 444 MHz respectively for the CPU only. These three presets take effect when tapped.
* **Tune clocks** opens the CPU picker. Tap any clock card to select a different component. Lower and Higher preview the next speed. Tap Apply to request it or Back to discard the preview. Current readings appear above the controls. VitaShade checks the result and reports rejected or overridden requests.
* **Reset to default** in **CPU profile** restores all four clocks. To reset just one, tap its CPU, GPU, Bus or XBAR card and then **Reset to default**. VitaShade restores the speed each clock had before you changed it this session. It leaves later changes by a game or another plugin alone. Changes are per session and are never re-applied at startup.
* **FPS counter** toggles the overlay. Hold the tile or open **CPU profile → FPS stats** for the latest, average, lowest and highest sampled rates. Reset stats starts a new session. The counter tracks primary display submissions over one-second intervals, skipping partial intervals and time spent browsing the panel. Values are approximate and may differ from a game's internal frame rate.
* **Screenshot** closes the panel and saves the next supported frame after a short delay as `ux0:data/VitaShade-XXXXXXXX.bmp`. Each full-size picture needs about 2 MiB. The capture stays on the Vita.
* **Touch input** lets you pause the rear touchpad for five minutes. Tap **Lock rear** to start the timer or **Rear enabled** to end it early. The front touchscreen stays enabled.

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

## Support

❤️ If you'd like to support my work, [donate on Ko-fi](https://ko-fi.com/toastedfrog).
