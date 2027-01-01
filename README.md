# ds-remote-input

Play DS, DSi and GBA games on a 3DS console with a controller over Wi-Fi.

This is the Wi-Fi part: a small program that runs next to the game, connects to your network and receives buttons, stick and touch in the format of Luma3DS's InputRedirection, so existing apps for it work. The programs that start the games load it from the SD card if it's there. Without the file they work as usual.

| Games | Started with | File |
|---|---|---|
| DS games, also in DSi mode | [nds-bootstrap fork](https://github.com/jsillick/nds-bootstrap/tree/remote-input-dsi-mode) (branch `remote-input-dsi-mode`) | `DSREMOTE.BIN` |
| DS cartridges, also in DSi mode | [Luma3DS fork](https://github.com/jsillick/Luma3DS/tree/ds-remote-input-loader) (branch `ds-remote-input-loader`) | `DSREMOTE.BIN` |
| GBA games from the HOME Menu | The same Luma3DS fork and branch | `GBAREMOTE.BIN` |
| GBA games from the SD card | [open_agb_firm fork](https://github.com/jsillick/open_agb_firm/tree/remote-input-loader) (branch `remote-input-loader`) | `GBAREMOTE.BIN` |

You only need the ones for the games you want to play. You have to [make the files yourself](#building) because they contain Nintendo's Wi-Fi firmware.

**Anyone on your network can control the game while this is active, and close it or turn off the console.** There is no password because the apps don't support it. Only use it in networks you trust.

This is an unofficial project. Please don't report problems with it to the developers of nds-bootstrap, Luma3DS or open_agb_firm.

## Status

So far this has only been tested on a New Nintendo 2DS XL.

### DS games

Tested with games started from the SD card with nds-bootstrap:

| Game | Buttons and stick | Touch |
|---|---|---|
| Pokémon Diamond | Works | Works |
| Pokémon Platinum | Works | Not tested |
| Pokémon SoulSilver | Works | Works |
| Pokémon Black | Works | Works |
| Pokémon White 2 | Works | Works |
| Super Mario 64 DS | Works | Works |
| Mario Kart DS | Works | Works |
| GoldenEye 007 | Works | Works |

Limits:
- **The wireless features of DS games don't work at all**, neither local nor online. See [below](#wireless-features-of-ds-games).
- It connects about 5 seconds after the game starts. The sound may stop for a moment then. After a reset with the in-game menu it takes 10 to 20 seconds. If the connection is lost, it connects again by itself, usually within a few seconds. It gives up after about 7 minutes without success, or if the first connection fails.
- Games with extra DSi features work in DS mode and in DSi mode. From the SD card, DSi mode is new and has only been tested with Pokémon Black, where buttons, touch, HOME, POWER and reset work, and with Pokémon White 2, where the C-Gear and reset work. If a game has problems there, make a RAM dump with the in-game menu and run `tools/read_ram_dump.py` on it.
- It uses the networks saved on the console. Only 2.4 GHz networks with WPA2 (AES) and a password work.
- HOME on the remote opens nds-bootstrap's in-game menu, which can be used with the remote and also shows the address for your app. HOME again goes to the HOME Menu of the 3DS. **Progress that isn't saved is lost.** Some games don't allow the in-game menu, there HOME must be pressed twice.
- POWER on the remote does the same as the button of the console: The 3DS closes the game and offers to turn off or go to the HOME Menu. **Progress that isn't saved is lost** here, too.
- The remote can't use the dialogs of the 3DS because the game and remote input are paused while they are open. It connects again afterwards.

### Turning it on and off for DS games

With the Luma3DS fork, remote input in DS games follows the InputRedirection setting in Rosalina's miscellaneous options. Start InputRedirection before you start the game, or stop it to play without remote input. What counts is the setting at the moment the console switches to DS mode, so a change needs a return to the HOME Menu. The setting is kept when you come back from a game, but not when you restart the console.

nds-bootstrap can't see this setting. If it's off, Luma3DS creates the file `DSREMOTE.OFF` in the root of the SD card and nds-bootstrap then doesn't load `DSREMOTE.BIN`. Luma3DS deletes the file again at the next start with the setting on. With another version of Luma3DS, remote input is always on in nds-bootstrap if `DSREMOTE.BIN` is there. If you go back to such a version, delete `DSREMOTE.OFF` yourself.

### Together with Nintendo WFC in Pokémon Gen 4

`ds-remote-input.bin` (`build/bin/core_official.bin`) is another version for Pokémon Diamond, Pearl, Platinum, HeartGold and SoulSilver from the SD card in DSi mode. It uses nds-bootstrap's official WPA2 support (`DSI_WIFI`, with the files from [mikelan98/DSi-Wi-Fi-binaries](https://github.com/mikelan98/DSi-Wi-Fi-binaries)) instead of our own Wi-Fi code, and shares the connection with the game. So remote input works all the time, also while the game is online. Local wireless still finds nobody. It contains no firmware.

Copy it to `/_nds` and set `remote_input = 1` and `modern_wifi = 1` in `/_nds/wifi_options.ini`. It needs the nds-bootstrap fork that loads it. HOME must be pressed twice, and the in-game menu shows the address but can't be used with the remote. **Not tested on a console yet.**

### DS cartridges

Luma3DS can load the same `DSREMOTE.BIN` for DS games that are started from the HOME Menu, without nds-bootstrap. This is new and has only been tested with a few Pokémon cartridges: Diamond, HeartGold and the ones with DSi features below. Buttons, touch, saving, HOME and the game's own reset work in Diamond. After closing and opening the console it connects again by itself, with a short glitch in the picture. Longer sessions have not been tested. The limits above apply here too, with these differences:
- There is no in-game menu, so HOME must be pressed twice on the remote.
- Games with extra DSi features run in DSi mode there. This works with the cartridges of Pokémon White and White 2, also with the C-Gear turned on and after a reset. Pokémon Black and Black 2 use the same code but their cartridges have not been tested. Other games of this kind have not been tested and may start without remote input.
- Remote input continues after a reset that is built into the game, except in the first second after the start.
- If no network is saved on the console, or if the program doesn't recognize the game, the game starts normally. There is no message.
- It only works with the version of Nintendo's DS launcher that we know. With another one all games start normally.

### Wireless features of DS games

Remote input and the game need the same Wi-Fi hardware, so only one of them can use it. While remote input is loaded, nothing that uses the DS wireless works. This includes:
- Local multiplayer, trading and the Union Room
- DS Download Play
- Nintendo Wi-Fi Connection and its fan-made replacements

Many games turn on the wireless without being asked and show an error if that fails. So we don't block them. Instead, we replace the function that the game's wireless library uses to talk to the hardware, and answer its requests ourselves:

| The game wants to | It gets |
|---|---|
| Turn the wireless on or off, change settings | Success, but nothing happens |
| Search for other consoles or access points | Nothing found, after about the normal time |
| Connect to one | A timeout |
| Host a session | Success, but nobody can see or join it |

For the game this looks like nobody else is nearby. It should continue normally or show its usual message for this.

Good to know:
- This starts about 5 seconds after the game, when remote input is loaded. It stays this way until you close the game, **even if remote input can't connect or loses the connection**.
- It only works if we recognize the wireless library of the game. If not, the game may show a communication error or disturb remote input.
- Hosting a game and cancelling it has been tested with GoldenEye 007 and Mario Kart DS.
- Nintendo Wi-Fi Connection shows an error and returns to the game. Games with extra DSi features in DSi mode use their own driver for it, which would conflict with remote input and force a reset. So we make them believe that the user agreement hasn't been accepted, and they refuse earlier. The settings of the console don't change. This has been tested with Mario Kart DS (DS mode) and Pokémon White 2 (DSi mode).
- To use the wireless features, close the game, stop InputRedirection in Rosalina and start the game again. Without the Luma3DS fork, remove or rename `DSREMOTE.BIN` on the SD card instead.

### GBA games

Both Luma3DS and open_agb_firm use the same `GBAREMOTE.BIN` in the root of the SD card. It contains the program, your network and the Wi-Fi firmware, so nothing else is needed. The limits for networks are the same as for DS games, but you choose the networks when you make the file. The stick works as the D-pad.

**Luma3DS:** Start InputRedirection in Rosalina's miscellaneous options before you start the game. About 5 seconds after the start of the game it begins to connect, then the bottom screen shows the address for your app or what went wrong. HOME and POWER on the remote do the same as the buttons of the console, and the remote also works in the dialog that HOME opens. `wifi.ini` and `wifi_fw.bin` of older versions are not used anymore.

**open_agb_firm:** It connects before the game starts and shows the address. If that fails, the game starts without remote input. POWER on the remote turns off the console, like its own button. HOME does nothing.

If you want to support this in another program, see [include/remote_input_arm11.h](include/remote_input_arm11.h) for how to load the file.

## Wi-Fi firmware

The Wi-Fi chip needs Nintendo's firmware. **It isn't included and you must not share it**, and that includes every file that contains it: `wifi_fw.bin`, `DSREMOTE.BIN`, `GBAREMOTE.BIN` and the test program's `.nds` and `.cia`.

You have to dump it from your own console once. You need [GodMode9](https://github.com/d0k3/GodMode9), Python 3 and a copy of this repository.

1. In GodMode9 go to `[1:] SYSNAND CTRNAND` -> `title` -> `00040130` -> `00002d02` -> `content`.
2. Select the `.app` file, then `NCCH image options...` -> `Extract .code`. The file is saved in `/gm9/out` on the SD card.
3. Copy the file to the folder of this repository on your PC and run `python3 tools/extract_wifi_fw.py 0004013000002D02.dec.code`. Adjust the file name if yours is different.

This creates `wifi_fw.bin`, which you need for the next section. It only reads from the NAND. Delete the dumped files afterwards.

## Building

You need devkitARM, CMake 3.20 or newer, Python 3, a C compiler for your PC (GCC or Clang) and `wifi_fw.bin` from the section above. Build the program first:

```sh
cmake -B build
cmake --build build
```

The programs are in `build/bin` then. If devkitPro is not in `/opt/devkitpro`, set the environment variable `DEVKITPRO` or add `-DDEVKITPRO=<folder>` to the first command. The default build type is `RelWithDebInfo`, the only one that was tested on a console. `-DCMAKE_BUILD_TYPE=Debug` turns optimization off and is only for finding problems.

### For DS games

```sh
python3 tools/make_dsremote.py build/bin/core_3ds.bin wifi_fw.bin .
```

Then copy these to the root of the SD card:
- `DSREMOTE.BIN`: the program and the Wi-Fi firmware
- `DSREMOTE.LOG`: an empty file for the status log. It contains no network names or keys. Only used by nds-bootstrap in DS mode.

For games on the SD card, build nds-bootstrap from the branch [above](#ds-remote-input) and use it in place of `/_nds/nds-bootstrap-release.nds`. Keep a copy of the original. With the Luma3DS fork you also have to [start InputRedirection](#turning-it-on-and-off-for-ds-games) before the game.

For cartridges, build the Luma3DS fork and replace `boot.firm` in the root of the SD card. **Keep a copy of the original**, the console can't start from the SD card without a working one.

Always update `DSREMOTE.BIN` together with nds-bootstrap and Luma3DS, so that they match. In DSi mode nds-bootstrap ignores a `DSREMOTE.BIN` that doesn't match, and the in-game menu shows no status for remote input then.

### For GBA games

```sh
python3 tools/make_gbaremote.py build/bin/remote_arm11.bin wifi_fw.bin .
```

It asks for the name and password of your network. Use `--ssid` up to 3 times to add several. Then copy `GBAREMOTE.BIN` to the root of the SD card. **Anyone who has this file can join your network.** It contains the WPA2 key, but not the password itself.

Then build Luma3DS or open_agb_firm from the branch [above](#ds-remote-input). For Luma3DS replace `boot.firm` in the root of the SD card. **Keep a copy of the original**, the console can't start from the SD card without a working one.

### Always the same IP address

The 3DS system remembers an address and asks the router for it after each start. Games don't know which one that is, so they may get another one. To prevent that, turn the console off and on, look at the address in ftpd and set it in your files. Use your own address instead of the one in this example:

```sh
python3 tools/set_ip.py 192.168.1.50 DSREMOTE.BIN GBAREMOTE.BIN
```

Do this again each time you make the files. The router may still decide differently. A reservation in its settings is the safest way.

## Contents

| Folder | Contents |
|---|---|
| `core` | The Wi-Fi program. Runs in short slices and doesn't use interrupts, timers or DMA, because those belong to the game. `source/wifi` is shared, `source/arm7` is for DS games and `source/arm11` for GBA games. |
| `include` | Interface between the program and what loads it: `ds_remote.h` for DS games (all three forks have a copy), `remote_input_twl.h` for starting them without nds-bootstrap (the Luma3DS fork has a copy) and `remote_input_arm11.h` for GBA games (the forks of Luma3DS and open_agb_firm have a copy). The nds-bootstrap fork also has copies of `ds_remote_wl.h`, `ds_remote_keys.h` and `ds_remote_touch.h` from `core/source/arm7`. Since nds-bootstrap takes the program from Luma3DS, its copies follow the Luma3DS fork, which `luma3ds_tests` checks. |
| `test` | Test program for the console without a game. Needs libnds and libfat. Run `cmake -B build -DWIFI_FW=wifi_fw.bin` and then `cmake --build build --target test_program`. For a `.cia` add `-DCIA_TEMPLATE=<another homebrew .cia>` to the first command, see `tools/make_cia.py`. |
| `luma3ds_tests` | Tests for the PC of the remote input in the Luma3DS fork, see `CMakeLists.txt` there. |
| `tests` | Tests for the PC. Build as described [above](#building) and then run `ctest --test-dir build --output-on-failure`. They test the Wi-Fi code against a simulated chip and router, connecting again, the buttons and menus, how games are changed, and the scripts. Some need the nds-bootstrap fork next to this folder or in `-DNDS_BOOTSTRAP_DIR=<folder>`, without it they are listed as skipped. `tests/touch_test.py` needs code from a game, which isn't included. |
| `tools` | Scripts that create the files for the SD card. |

## Credits

- The Wi-Fi code comes from the GBA remote input in [jsillick/Luma3DS](https://github.com/jsillick/Luma3DS), and before that from [jsillick/open_agb_firm](https://github.com/jsillick/open_agb_firm/tree/remote-input) (branch `remote-input`).
- [DSiWifi](https://github.com/shinyquagsire23/dsiwifi) by Max Thomas: startup of the Wi-Fi chip, message and command formats.
- [libn3ds](https://github.com/profi200/libn3ds) by profi200: SDIO controller code.
- [Luma3DS](https://github.com/LumaTeam/Luma3DS) by Aurora Wright, TuxSH and contributors: helper files and the InputRedirection format.
- [calico](https://github.com/devkitPro/calico) by devkitPro: reference for the startup of the Wi-Fi chip.
- [nds-bootstrap](https://github.com/DS-Homebrew/nds-bootstrap) by the DS-Homebrew team, which makes remote input for DS games possible.

Much of the code was written with the help of AI (Claude).

## License

GPL-3.0-or-later, see [LICENSE](LICENSE). Parts are based on DSiWifi, which uses the MIT license, see [licenses/dsiwifi_license.txt](licenses/dsiwifi_license.txt).
