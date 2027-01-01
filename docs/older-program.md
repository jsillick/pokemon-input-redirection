# The older program for other DS games

`core_3ds.bin` is the program that this project started with. It has its own Wi-Fi code and isn't developed further. For the
Pokémon games use `pokemon-input-redirection.bin`, see the [README](../README.md).

It works in many DS games, but the game can't use its own wireless at the same time, **not even Nintendo WFC**.

It needs one of the older loaders, which aren't developed further either:
- `.nds` files: the branch [`remote-input-dsi-mode`](https://github.com/jsillick/nds-bootstrap/tree/remote-input-dsi-mode) of the nds-bootstrap fork
- Cartridges: the branch [`ds-remote-input-loader`](https://github.com/jsillick/Luma3DS/tree/ds-remote-input-loader) of the Luma3DS fork

## Setup

[Build the project](../README.md#building) and [dump the Wi-Fi firmware](#wi-fi-firmware) of your console. Then put both together:

```sh
python3 tools/make_dsremote.py build/bin/core_3ds.bin wifi_fw.bin .
```

Copy the resulting `DSREMOTE.BIN` to the root of the SD card. `python3 tools/set_ip.py 192.168.1.50 DSREMOTE.BIN` makes it ask the
router for a certain address.

## Tested games

These were started from the SD card with nds-bootstrap:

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

## Limits

- **The wireless features of DS games don't work at all**, neither local nor online. See [below](#wireless-features-of-ds-games).
- It connects about 5 seconds after the game starts. The sound may stop for a moment then. After a reset with the in-game menu it takes 10 to 20 seconds. If the connection is lost, it connects again by itself, usually within a few seconds. It gives up after about 7 minutes without success, or if the first connection fails.
- Games with extra DSi features work in DS mode and in DSi mode. From the SD card, DSi mode is new and has only been tested with Pokémon Black, where buttons, touch, HOME, POWER and reset work, and with Pokémon White 2, where the C-Gear and reset work. If a game has problems there, make a RAM dump with the in-game menu and run `tools/read_ram_dump.py` on it.
- It uses the networks saved on the console. Only 2.4 GHz networks with WPA2 (AES) and a password work.
- HOME on the remote opens nds-bootstrap's in-game menu, which can be used with the remote and also shows the address for your app. HOME again goes to the HOME Menu of the 3DS. **Progress that isn't saved is lost.** Some games don't allow the in-game menu, there HOME must be pressed twice.
- POWER on the remote does the same as the button of the console: The 3DS closes the game and offers to turn off or go to the HOME Menu. **Progress that isn't saved is lost** here, too.
- The remote can't use the dialogs of the 3DS because the game and remote input are paused while they are open. It connects again afterwards.

## Wireless features of DS games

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

## Wi-Fi firmware

The Wi-Fi chip needs Nintendo's firmware. **It isn't included and you must not share it**, and that includes every file that contains it: `wifi_fw.bin`, `DSREMOTE.BIN` and the test program's `.nds` and `.cia`.

You have to dump it from your own console once. You need [GodMode9](https://github.com/d0k3/GodMode9), Python 3 and a copy of this repository.

1. In GodMode9 go to `[1:] SYSNAND CTRNAND` -> `title` -> `00040130` -> `00002d02` -> `content`.
2. Select the `.app` file, then `NCCH image options...` -> `Extract .code`. The file is saved in `/gm9/out` on the SD card.
3. Copy the file to the folder of this repository on your PC and run `python3 tools/extract_wifi_fw.py 0004013000002D02.dec.code`. Adjust the file name if yours is different.

This creates `wifi_fw.bin`, which you need for `DSREMOTE.BIN`. It only reads from the NAND. Delete the dumped files afterwards.
