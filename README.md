# ds-remote-input

Play DS games on a 3DS console with a controller over Wi-Fi.

This is the Wi-Fi part: a small program for the ARM7 of the DS that connects to your network and receives buttons, stick and touch in the format of Luma3DS's InputRedirection, so existing apps for it work. It's loaded by the [`remote-input` branch of this nds-bootstrap fork](https://github.com/jsillick/nds-bootstrap/tree/remote-input), which passes the input on to the game.

**Anyone on your network can control the game while this is active, and close it or turn off the console with the newest version.** There is no password because the apps don't support it. Only use it in networks you trust.

This is an unofficial project. Please don't report problems with it to the developers of nds-bootstrap or Luma3DS.

## Status

Tested on a New Nintendo 2DS XL with games started from the SD card:

| Game | Buttons and stick | Touch |
|---|---|---|
| Pokémon Diamond | Works | Works |
| Pokémon Platinum | Works | Not tested |
| Pokémon SoulSilver | Works | Works |
| Pokémon Black | Works | Works |
| Super Mario 64 DS | Works | Works |

Limits:
- **The wireless features of DS games don't work at all**, neither local nor online. See [below](#wireless-features-of-ds-games).
- It connects about 5 seconds after the game starts. If the connection is lost, it connects again by itself, usually within a few seconds. It gives up after about 7 minutes without success, or if the first connection fails.
- Games with extra DSi features work in DS mode and in DSi mode. DSi mode is new and has only been tested with Pokémon Black, where buttons and touch work. HOME and POWER on the remote don't work in DSi mode yet. If a game has problems there, make a RAM dump with the in-game menu and run `tools/read_ram_dump.py` on it.
- It uses the networks saved on the console. Only 2.4 GHz networks with WPA2 (AES) and a password work.
- In DS mode, HOME on the remote opens nds-bootstrap's in-game menu, which can be used with the remote. HOME again goes to the HOME Menu of the 3DS. The menu also shows the address for your app. Some games don't allow the in-game menu, there HOME must be pressed twice. POWER does the same as the button of the console: The 3DS closes the game and offers to turn off or go to the HOME Menu. **Progress that isn't saved is lost.** The remote can't use the dialogs of the 3DS because everything in DS mode is paused while they are open. It connects again afterwards.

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
- To use the wireless features, remove or rename `DSREMOTE.BIN` on the SD card and start the game again.

### GBA games

Programs that run GBA games on the 3DS can load `GBAREMOTE.BIN` from the root of the SD card. You make this file yourself. It contains the program, your network and the Wi-Fi firmware, so nothing else is needed. The first test with open_agb_firm on a New Nintendo 2DS XL worked. See [include/remote_input_arm11.h](include/remote_input_arm11.h) for how to load it.

## Wi-Fi firmware

The Wi-Fi chip needs Nintendo's firmware. **It isn't included and you must not share it**, and that includes every file that contains it: `wifi_fw.bin`, `DSREMOTE.BIN`, `GBAREMOTE.BIN` and the test program's `.nds` and `.cia`.

You have to dump it from your own console once. You need [GodMode9](https://github.com/d0k3/GodMode9), Python 3 and a copy of this repository.

1. In GodMode9 go to `[1:] SYSNAND CTRNAND` -> `title` -> `00040130` -> `00002d02` -> `content`.
2. Select the `.app` file, then `NCCH image options...` -> `Extract .code`. The file is saved in `/gm9/out` on the SD card.
3. Copy the file to the folder of this repository on your PC and run `python3 tools/extract_wifi_fw.py 0004013000002D02.dec.code`. Adjust the file name if yours is different.

This creates `wifi_fw.bin`, which you need for the next section. It only reads from the NAND. Delete the dumped files afterwards.

## Building

You need devkitARM and Python 3.

```sh
make -C core
python3 tools/make_dsremote.py core/bin/core_3ds.bin wifi_fw.bin .
```

Then copy these to the root of the SD card:
- `DSREMOTE.BIN`: the program and the Wi-Fi firmware
- `DSREMOTE.LOG`: an empty file for the status log. It contains no network names or keys.

Build nds-bootstrap from the branch above and use it in place of `/_nds/nds-bootstrap-release.nds`. Keep a copy of the original. Turn InputRedirection off in Rosalina before you start a DS game.

For GBA games:

```sh
python3 tools/make_gbaremote.py core/bin/remote_arm11.bin wifi_fw.bin .
```

It asks for the name and password of your network. Use `--ssid` up to 3 times to add several. Then copy `GBAREMOTE.BIN` to the root of the SD card. **Anyone who has this file can join your network.** It contains the WPA2 key, but not the password itself.

### Always the same IP address

The 3DS system remembers an address and asks the router for it after each start. Games don't know which one that is, so they may get another one. To prevent that, turn the console off and on, look at the address in ftpd and set it in your files:

```sh
python3 tools/set_ip.py 192.168.1.206 DSREMOTE.BIN GBAREMOTE.BIN
```

## Contents

| Folder | Contents |
|---|---|
| `core` | The Wi-Fi program. Runs in short slices and doesn't use interrupts, timers or DMA, because those belong to the game. `source/wifi` is shared, `source/arm7` is for DS games and `source/arm11` for GBA games. |
| `include` | Interface between the program and what loads it: `ds_remote.h` for DS games (the nds-bootstrap fork has a copy) and `remote_input_arm11.h` for GBA games. |
| `test` | Test program for the console without a game. Needs libnds, and another homebrew `.cia` as a template (`CIA_TEMPLATE`, see `tools/make_cia.py`). |
| `tests` | Tests for the PC. `tests/run.sh` runs the Wi-Fi code against a simulated chip. The tests in `tests/wl` need code from the games, which isn't included. |
| `tools` | Scripts that create the files for the SD card. |

## Credits

- The Wi-Fi code comes from the GBA remote input in [jsillick/Luma3DS](https://github.com/jsillick/Luma3DS) (branch `agb-remote-input`), and before that from [jsillick/open_agb_firm](https://github.com/jsillick/open_agb_firm).
- [DSiWifi](https://github.com/shinyquagsire23/dsiwifi) by Max Thomas: startup of the Wi-Fi chip, message and command formats.
- [libn3ds](https://github.com/profi200/libn3ds) by profi200: SDIO controller code.
- [Luma3DS](https://github.com/LumaTeam/Luma3DS) by Aurora Wright, TuxSH and contributors: helper files and the InputRedirection format.
- [calico](https://github.com/devkitPro/calico) by devkitPro: reference for the startup of the Wi-Fi chip.
- [nds-bootstrap](https://github.com/DS-Homebrew/nds-bootstrap) by the DS-Homebrew team, which makes all of this possible.

Much of the code was written with the help of AI (Claude).

## License

GPL-3.0-or-later, see [LICENSE](LICENSE). Parts are based on DSiWifi, which uses the MIT license, see [licenses/dsiwifi_license.txt](licenses/dsiwifi_license.txt).
