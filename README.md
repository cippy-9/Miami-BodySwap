<h1 align="center">Miami-BodySwap</h1>

<p align="center">
  <strong>Become the person standing next to you, then switch back.</strong><br>
  A small PS5 payload for Miami story mode &middot; <code>PPSA01547</code> or <code>PPSA38500</code>, <code>01.003.001</code>
</p>

---

> [!WARNING]
> This is an early test build and it can crash the game. **Make a manual save first**, and do not save while you are controlling someone else.

| You are the officer, your character waits beside you | At the police car |
|---|---|
| <a href="images/officer-and-you.jpg"><img src="images/officer-and-you.jpg" width="420" alt="Playing as an officer next to the story character"></a> | <a href="images/officer-trunk.jpg"><img src="images/officer-trunk.jpg" width="420" alt="Playing as an officer at the trunk of a police car"></a> |
| **Shooting hoops** | **A security guard** |
| <a href="images/officer-home.jpg"><img src="images/officer-home.jpg" width="420" alt="Playing as an officer shooting hoops"></a> | <a href="images/security.jpg"><img src="images/security.jpg" width="420" alt="Playing as a security guard"></a> |

## Controls

| Buttons | What happens |
|---|---|
| **L3 + D-pad Up** | Become the nearest person on foot (within 30 m) |
| **L3 + D-pad Down** | Go back to your story character, who is moved next to where you are |

## How to use

1. Start the game and load your save.
2. Send [`miami-bodyswap.elf`](miami-bodyswap.elf) with your payload loader. A notification says it is ready.
3. Stand near someone and press **L3 + D-pad Up**.

Send it again each time you start the game. Closing the game removes it.

With Payload Manager and its FTP server you can also send it from a computer:

```bash
PS5=<console ip> python3 -I send.py
```

`python3 -I send.py log` (with `PS5` set) prints the log, `/data/vi-lite/ped.log` on the console.

## Known problems

- **Making a phone call** while switched crashes the game.
- **Do not switch into animals.** Switching into a snake crashed the game.
- While you are away the game may move your story character. Switching back brings them next to you, but it is one more reason to keep a manual save.
- Animations and weapons may be missing on some people.

## Tested

PS5 firmware 13.60, game 01.003.001 (`PPSA01547`): switching, switching back and shooting while switched, together with [vi-lite](https://github.com/MochiKernel/Miami-Patch). It also attaches to the `PPSA38500` Title ID of 01.003.001, which has the same executable, and I confirmed that too.

Switching back to a second story character has only been tested in the computer simulation, not on a console.

Other game versions are not supported: the payload compares the game code first and changes nothing if it differs.

## Build

```bash
./build.sh
```

Needs [ps5-payload-sdk](https://github.com/ps5-payload-dev/sdk).

The generated headers in `src/` are included. To regenerate them you need LLVM 18 and your own decrypted `eboot.bin`, which is not part of this repository:

```bash
python3 -I src/gen_ped.py path/to/eboot.bin
```

To run the switching code against a fake game on an Apple silicon or Intel Mac:

```bash
clang -arch x86_64 -o src/test_cave src/test_cave.c && src/test_cave
```

## Credits

- **firmanjml**: [GTA VI Web Menu](https://github.com/firmanjml/gta6-web-menu). The switch method and safety checks come from its ped switch, re-mapped to 01.003.001.
- **0x6162**: [GTA VI Live Mods](https://github.com/0xOthmanGTA/GTA6-Live-Mods).
- **XeMo**: [basic-menu-src](https://github.com/insertwhatever/basic-menu-src), [its later version](https://github.com/OnlyMoisties/basic-menu-src) and the [native DB](https://github.com/OnlyMoisties/gta6-native-db).
- **ZiZc3**: [VI-Patch](https://github.com/ZiZc3/VI-Patch), source of the process access code.
- **John Törnblom** and contributors: ps5-payload-sdk.

## License

Give credit, keep it open source in a public repository, and do not sell it. See [LICENSE](LICENSE).

An unofficial fan project, not affiliated with or endorsed by Rockstar Games, Take-Two Interactive or Sony Interactive Entertainment. It contains no game files. Story mode only.
