# pokemon-input-redirection

Play the Pokémon games for DS and GBA on a 3DS with a controller, phone or PC over Wi-Fi. It uses the format of Luma3DS's
InputRedirection (buttons, stick and touch over UDP port 4950), so the existing apps for that can control it.

Remote input stays on the entire time, also while the game is online.

> [!WARNING]
> There is no password, because the apps don't support one. While remote input is on, anyone on your network can control the
> game, close it or turn off the console. Only use it in networks you trust.

## Supported games

| Games | Started with | Online at the same time | Status |
|---|---|---|---|
| Gen 4: Diamond, Pearl, Platinum, HeartGold, SoulSilver | nds-bootstrap (`.nds` files) | Nintendo WFC over WPA2 | Works in Platinum on a New 2DS XL: buttons, touch screen, the GTS and entering the Union Room. The other games are untested. |
| Gen 5: Black, White, Black 2, White 2 | nds-bootstrap (`.nds` files) | Nintendo WFC | Planned |
| Gen 3: Ruby, Sapphire, Emerald, FireRed, LeafGreen | Luma3DS or open_agb_firm | Trades, battles and the Union Room with another console | In [pokemon-gen3-3ds-link](https://github.com/jsillick/pokemon-gen3-3ds-link#remote-input) |

This repository has the program for the DS games. The one for the GBA games is part of pokemon-gen3-3ds-link, because only one
program can use the Wi-Fi chip.

## Setup for Gen 4

You need a console of the 3DS family and the [nds-bootstrap fork](https://github.com/jsillick/nds-bootstrap), built from its
`master` branch. The official nds-bootstrap can't load this program.

1. Set up nds-bootstrap's own WPA2 support: copy the `.bin` and `.ini` files from
   [DSi-Wi-Fi-binaries](https://github.com/mikelan98/DSi-Wi-Fi-binaries) to `sd:/_nds/nds-bootstrap/dsiWifi/`, and set
   `DSI_WIFI = 1` and `DSI_MODE = 2` in `sd:/_nds/nds-bootstrap.ini`.
2. [Build](#building) `pokemon-input-redirection.bin` and copy it to `sd:/_nds/`.
3. Put this into `sd:/_nds/wifi_options.ini`:

   ```ini
   [wifi]
   modern_wifi = 1
   remote_input = 1
   ```

4. Start the game, open nds-bootstrap's in-game menu and enter the address it shows in your app.

The address can differ from the one that other games or ftpd show, because the 3DS system remembers one and always asks the
router for it. To ask for the same one in games, turn the console off and on, look at the address in ftpd and put only that into
`sd:/_nds/wifi_address.txt`, for example `192.168.1.206`. The router may still choose another one.

Good to know:

- The game gets the same address as remote input when it goes online, so the address in your app stays valid.
- **HOME** must be pressed twice on the remote. It goes to the HOME Menu, and **POWER** closes the game. Progress that isn't
  saved is lost.
- The remote can't control nds-bootstrap's in-game menu.
- Local wireless doesn't work. The game finds nobody, as if no other console was nearby.
- It supports the versions 831D, 7FBD and 6FEF of the Wi-Fi binaries. With another one, remote input stays off and the game runs
  as usual.

## Building

You need devkitARM, CMake 3.20 or newer, Python 3 and a C compiler for your PC (GCC or Clang):

```sh
cmake -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

The program is `build/bin/pokemon-input-redirection.bin`.

| Option for the first command | When you need it |
|---|---|
| `-DDEVKITPRO=<folder>` | devkitPro is not in `/opt/devkitpro`. The environment variable `DEVKITPRO` works, too. |
| `-DDSI_WIFI_BINARIES_DIR=<folder>` | To test the program with a copy of DSi-Wi-Fi-binaries. Needs the Python package `unicorn`. |

| Folder | Contents |
|---|---|
| `core` | The program. `source/arm7/official.c` shares the connection with nds-bootstrap's WPA2 support. |
| `include` | Interface between the program and nds-bootstrap, which has a copy of it |
| `tests` | Tests for the PC |
| `tools` | `set_ip.py` makes the program ask the router for a certain address, `read_ram_dump.py` shows its status in a RAM dump. |

## Credits

- [nds-bootstrap](https://github.com/DS-Homebrew/nds-bootstrap) by the DS-Homebrew team, which makes remote input for DS games possible.
- [DSi-Wi-Fi-binaries](https://github.com/mikelan98/DSi-Wi-Fi-binaries) by mikelan98, which provide the WPA2 connection.
- [Luma3DS](https://github.com/LumaTeam/Luma3DS) by Aurora Wright, TuxSH and contributors: helper files and the InputRedirection format.

Much of the code was written with the help of AI (Claude).

The older program that also worked in other DS games was removed. Its last version is
[b004c2b](https://github.com/jsillick/pokemon-input-redirection/tree/b004c2b).

## License

GPL-3.0-or-later, see [LICENSE](LICENSE).
