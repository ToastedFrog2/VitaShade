# VitaShade v0.5.1

*Updated December 14, 2026*

Swipe down from the top of the PS Vita screen to adjust brightness and volume, toggle Wi-Fi and open other quick settings. VitaShade is a kernel plugin for handheld PS Vita systems running taiHEN. It’s still in active development.

[**Download VitaShade v0.5.1**](https://github.com/ToastedFrog2/VitaShade/releases/download/v0.5.1/VitaShade-v0.5.1.zip) · [Installation](#manual-installation) · [Using the panel](#using-the-panel)

![VitaShade on LiveArea showing a Wi-Fi hold, four shortcut pages, Music controls and a swipe up from below the panel](preview.gif)

The ring shows where to touch. The demo uses sample networks, music and device readings.

## Manual installation

**Already installed?** Replace both plugin files in `ur0:tai/` and reboot. Keep your existing `config.txt` entries.

1. Extract `VitaShade-v0.5.1.zip` and copy `VitaShade.skprx` and `VitaShadeAudio.suprx` to `ur0:tai/`.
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

Press **L + R + Select** together to turn VitaShade off. Release the buttons and press them again to turn it back on. A brief message confirms each change. VitaShade starts enabled after a reboot.

Turning VitaShade off closes the panel, hides the FPS counter, restores rear touch and cancels the Keep awake and rear touch timers. Your tile layout and saved rear touch preference stay intact.

On LiveArea and the lock screen, the rightmost 160 pixels of the top edge are reserved for notifications and unlocking. In games, the full top edge is available.

Drag one finger down from the top edge and lift. Swipe up on the panel or in the space below it to close. You can also tap below the panel. The panel closes after 20 seconds without input. A game can continue running underneath. Holding PS still opens the system Quick Menu.

Swipe left or right across the four circular shortcuts. Sideways swipes change pages even if your finger drifts up a little. The dots show which page you’re on. The top row and both sliders stay in place. Each new pull starts on page one. Hold Wi-Fi, Bluetooth, FPS, Settings or the moon for just over half a second to open its menu. A ring fills around the icon as you hold. Lift before choosing an option.

| Page | Shortcuts |
| --- | --- |
| 1 | Airplane, Keep awake, Screenshot, FPS |
| 2 | Network, BT devices, Storage, Settings |
| 3 | FTP server, SSH server, Sleep, Rear touch |
| 4 | Style, Music, Reboot, Power off |

### Customize the panel

* Tap **Edit** beside the power icon, tap the control you want to move, then tap its replacement. You can swipe to another page or swap a shortcut with a top-row control. Tap **Save** to keep your changes or **Cancel** to discard them.
* **Reset order** restores the layout shown above. If you previously saved a layout, **Old order** lets you bring it back. Tap **Save** to apply either choice.
* **Style** changes the accent color and corner shape. **Reset style** keeps your tile order. Preferences are saved in `ur0:data/VitaShade.layout`.
* The panel uses a solid background so it can draw without reading the underlying screen. The renderer reuses a temporary 1.35 MiB buffer when available and releases it on close. Touch monitoring, network counters and the optional FPS display still use some processing time.

### Everyday controls

* Tap **Music** to see the current track and control playback in the Vita’s Music app. Choose **Open Music** to go straight into the app without tapping Start on LiveArea. When a song is loaded, use **Previous**, **Play** or **Pause**, and **Next**. VitaShade only checks the player while this menu is open.
* Tap the **moon** beside the brightness slider to dim the screen to at most 8%. Tap again to restore brightness or drag the slider to set a new level. Hold the moon for Style.
* Tap the **speaker** beside the volume slider to mute or restore sound. The slider uses the Vita’s 0–30 scale and honors AVLS. If the audio helper stops responding, the slider keeps its last reading and shows Offline until it reconnects.
* **Keep awake** cycles through 5 min, 15 min, 30 min, 1 hour, 2 hours and Off. Each tap starts the new duration. Hold for about a second to switch it off early. The timer continues when the panel closes.
* **Battery** shows reported health, cycles, full capacity, temperature and voltage. **Storage** shows space on ux0, ur0, uma0 and imc0 when mounted.
* **Screenshot** closes the panel and saves the next supported frame after a short delay as `ux0:data/VitaShade-XXXXXXXX.bmp`. Each full-size picture needs about 2 MiB. The capture stays on the Vita.
* **Rear touch** has three options. **On** restores input, **Pause 5 min** blocks it temporarily, and **Off** blocks it until you select On, even after sleep and restarts. The front touchscreen stays enabled.
* **Settings** opens the system settings app. Hold Settings for the experimental **Restart shell** request, then tap twice to confirm. Save your work first. This uses the [Recovery Menu launch request](https://github.com/DrinkingSubset/PS-Vita-Recovery-Menu-Project/blob/main/source/menu.c) from LiveArea. Firmware may reject or ignore it. It does not force-quit the shell or reboot the device.

Tap the **power icon** for Sleep, Reboot or Power off. Tap Sleep twice within four seconds. For Reboot or Power off, save your progress first. Tap once, then press and hold the same control within four seconds. Lift when it says **Release**. Sliding away cancels the action.

### Connections

* **Wi-Fi** and the switch in **Network** both show the current state. **On** means Wi-Fi is enabled. **Connected** means the Vita also has an IP address. Tap either control to change the setting. Turning it off disconnects network sessions. Hold the tile for **Saved Wi-Fi nearby**. Tap a saved network to connect or tap **Refresh** to scan again. Switching networks can interrupt downloads and remote sessions. The Vita handles saved passwords. The list depends on firmware support. To save a new network or reconnect manually, go to **Settings → Network → Wi-Fi Settings**.
* **Bluetooth** toggles the Bluetooth setting. Turn off Airplane mode first. Hold Bluetooth for paired devices.
* **Airplane mode** takes two taps within four seconds. Enabling it can disconnect Wi-Fi and SSH.
* **Network** shows your local IPv4 address, approximate download and upload rates in KB/s, and a Wi-Fi switch.
* **BT devices** browses paired devices. Use Previous or Next to select one, then Connect or Disconnect. Pair new devices in Settings.
* **FTP server** and **SSH server** use the optional plugins listed above. FTP status reports whether its module is loaded. Allow a few seconds for the listener to start.

Wi-Fi and Bluetooth use the included `VitaShadeAudio.suprx` helper. A failed request shows **Try again**.

### Performance

* **CPU profile** shows the reported CPU, GPU, bus and crossbar speeds. Saver, Balanced and Performance request 222, 333 and 444 MHz respectively for the CPU only. These three presets take effect when tapped.
* Tap **CPU**, **GPU**, **Bus** or **XBAR** to tune that clock. Lower and Higher preview the next speed. Tap Apply to request it or Back to discard the preview. VitaShade checks the result and reports rejected or overridden requests.
* **Reset to default** in **CPU profile** restores all four clocks. To reset just one, tap its CPU, GPU, Bus or XBAR card and then **Reset to default**. VitaShade restores the speed each clock had before you changed it this session. It leaves later changes by a game or another plugin alone. Changes are per session and are never re-applied at startup.
* **FPS** (speedometer) toggles the overlay. Hold the tile or open **CPU profile → FPS stats** for the latest, average, lowest and highest sampled rates. Reset stats starts a new session. The counter tracks primary display submissions over one-second intervals, skipping partial intervals and time spent browsing the panel. Values are approximate and may differ from a game's internal frame rate.

#### Clock settings

| Component | Selectable speeds in MHz |
| --- | --- |
| CPU | 111, 166, 222, 333, 444, 500 with LOLIcon |
| GPU (ES4) | 55, 83, 111, 166, 222 |
| Bus | 55, 83, 111, 166, 222 |
| XBAR | 83, 111, 166 |

The 500 MHz option requires the [LOLIcon](https://github.com/dots-tb/LOLIcon) kernel module at startup. It needs a second tap within four seconds. Firmware and existing clock profiles can reject or override a request. VitaShade uses the installed clock service and reads back its reported speed. It does not measure the physical oscillator or apply a persistent clock lock. Higher speeds may increase heat or power use. Save progress first. See [PSVshell's clock tables](https://github.com/Electry/PSVshell/blob/master/src/oc.c) for the available steps.

## Support

❤️ If you'd like to support my work, [donate on Ko-fi](https://ko-fi.com/toastedfrog).
