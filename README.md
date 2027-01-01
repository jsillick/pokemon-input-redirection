# pokemon-input-redirection

Play the Pokémon games for GBA and DS on a 3DS console with a controller over Wi-Fi: another device sends buttons, stick and
touch in the format of Luma3DS's InputRedirection (UDP port 4950), so existing apps for it work.

Remote input stays on the entire time, and the online features of the games work next to it:

| Games | Started with | File in `sd:/_nds/` | At the same time |
|---|---|---|---|
| Gen 4: Diamond, Pearl, Platinum, HeartGold, SoulSilver (`.nds`) | [nds-bootstrap fork](https://github.com/jsillick/nds-bootstrap) | `pokemon-input-redirection.bin` from here | Nintendo WFC over WPA2 |
| Gen 5: Black, White, Black 2, White 2 (`.nds`) | Planned | | |
| Gen 3: Ruby, Sapphire, Emerald, FireRed, LeafGreen | [Luma3DS fork](https://github.com/jsillick/Luma3DS) (HOME Menu) or [open_agb_firm fork](https://github.com/jsillick/open_agb_firm) (`.gba`) | `pokemon-gen3-3ds-link.bin` from [pokemon-gen3-3ds-link](https://github.com/jsillick/pokemon-gen3-3ds-link) | Trades, battles and the Union Room with another console |

Only one program can use the Wi-Fi chip. That's why the GBA games have a single file for remote input and the connection
between the consoles. Its copy of `input_redirection.c` comes from this repository.

Local wireless of the DS games doesn't work with remote input. It finds nobody, but causes no errors.

**Anyone on your network can control the game while this is active, and close it or turn off the console.** There is no password
because the apps don't support it. Only use it in networks you trust.

This is an unofficial project. Please don't report problems with it to the developers of nds-bootstrap, Luma3DS or open_agb_firm.

## Gen 4 games

**Not tested on a console yet.** It's for `.nds` files in DSi mode on a 3DS, with nds-bootstrap's official WPA2 support
(`DSI_WIFI`), and shares that connection with the game:

1. Set up `DSI_WIFI` with the files from [mikelan98/DSi-Wi-Fi-binaries](https://github.com/mikelan98/DSi-Wi-Fi-binaries). Remote
   input knows the versions 831D, 7FBD and 6FEF. With another one it stays off and the game runs as usual.
2. Copy `build/bin/pokemon-input-redirection.bin` to `sd:/_nds/`. It contains no firmware.
3. Set `modern_wifi = 1` and `remote_input = 1` in `sd:/_nds/wifi_options.ini`.

HOME on the remote must be pressed twice. nds-bootstrap's in-game menu shows the address for your app but can't be used with the
remote.

## GBA games

Turn on remote input in the same options file or in Rosalina's menu, see
[pokemon-gen3-3ds-link](https://github.com/jsillick/pokemon-gen3-3ds-link#remote-input).

## Building

You need devkitARM, CMake 3.20 or newer, Python 3 and a C compiler for your PC (GCC or Clang):

```sh
cmake -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

The programs are in `build/bin` then. If devkitPro is not in `/opt/devkitpro`, set the environment variable `DEVKITPRO` or add
`-DDEVKITPRO=<folder>` to the first command.

The test of `pokemon-input-redirection.bin` needs the Python package `unicorn` and `-DDSI_WIFI_BINARIES_DIR=<DSi-Wi-Fi-binaries>`.
Some tests of the program below need an older nds-bootstrap fork and are skipped without it.

## The program for other DS games

`core_3ds.bin` is the older program with its own Wi-Fi code. It works in many DS games, but the game can't use its own wireless
at the same time, **not even Nintendo WFC**. It needs the older loaders: the branch `remote-input-dsi-mode` of the
[nds-bootstrap fork](https://github.com/jsillick/nds-bootstrap/tree/remote-input-dsi-mode). Support for cartridges in Luma3DS's branch
[`ds-remote-input-loader`](https://github.com/jsillick/Luma3DS/tree/ds-remote-input-loader) still exists but isn't developed further.

It needs a file with Nintendo's firmware that you make yourself:

```sh
python3 tools/make_dsremote.py build/bin/core_3ds.bin wifi_fw.bin .
```

Copy the resulting `DSREMOTE.BIN` to the root of the SD card. `python3 tools/set_ip.py 192.168.1.50 DSREMOTE.BIN` makes it ask the
router for a certain address.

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

### Wi-Fi firmware

The Wi-Fi chip needs Nintendo's firmware. **It isn't included and you must not share it**, and that includes every file that contains it: `wifi_fw.bin`, `DSREMOTE.BIN` and the test program's `.nds` and `.cia`.

You have to dump it from your own console once. You need [GodMode9](https://github.com/d0k3/GodMode9), Python 3 and a copy of this repository.

1. In GodMode9 go to `[1:] SYSNAND CTRNAND` -> `title` -> `00040130` -> `00002d02` -> `content`.
2. Select the `.app` file, then `NCCH image options...` -> `Extract .code`. The file is saved in `/gm9/out` on the SD card.
3. Copy the file to the folder of this repository on your PC and run `python3 tools/extract_wifi_fw.py 0004013000002D02.dec.code`. Adjust the file name if yours is different.

This creates `wifi_fw.bin`, which you need for `DSREMOTE.BIN`. It only reads from the NAND. Delete the dumped files afterwards.

## Contents

| Folder | Contents |
|---|---|
| `core` | The programs. They run in short slices and don't use interrupts, timers or DMA, because those belong to the game. `source/arm7/official.c` is the part for nds-bootstrap's WPA2 support, `source/wifi` the Wi-Fi code of the older program. |
| `include` | Interface between the programs and what loads them. nds-bootstrap has a copy of `ds_remote.h`. |
| `test` | Test program of the older core for the console without a game, see `test/CMakeLists.txt`. |
| `tests` | Tests for the PC. |
| `tools` | Scripts for the older program. |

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
