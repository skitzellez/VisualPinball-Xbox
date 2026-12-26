<p align="center">
  <img src="xbox/standalone/art/banner.png" alt="Visual Pinball for Xbox" width="800">
</p>

<h3 align="center">Visual Pinball X on your Xbox, as its own app.</h3>

<p align="center">
  <b>Put your tables on a USB drive, open the app, pick one and play with the controller.</b><br>
  Visual Pinball X with PinMAME for <b>Xbox Series X|S</b> in Dev Mode. No launcher and no PC needed while you play.
</p>

<!-- gv-buttons:start -->
<p align="center">
  <a href="https://github.com/skitzellez/VisualPinball-Xbox/releases/latest"><img alt="DOWNLOAD Visual Pinball" src="https://img.shields.io/badge/DOWNLOAD-Visual%20Pinball-107C10?style=for-the-badge&logo=xbox&logoColor=white"></a>
  &nbsp;
  <a href="https://github.com/skitzellez/xbox-game-vault"><img alt="Get Game Vault" src="https://img.shields.io/badge/GET-Game%20Vault-107C10?style=for-the-badge&logo=xbox&logoColor=white"></a>
  &nbsp;
  <a href="https://discord.gg/RmhhWgguvw"><img alt="Join the Game Vault Discord" src="https://img.shields.io/badge/JOIN-Discord-5865F2?style=for-the-badge&logo=discord&logoColor=white"></a>
  &nbsp;
  <a href="https://www.patreon.com/Skitzelles"><img alt="Support on Patreon" src="https://img.shields.io/badge/SUPPORT-Patreon-F96854?style=for-the-badge&logo=patreon&logoColor=white"></a>
</p>
<!-- gv-buttons:end -->

<p align="center">
  <a href="https://github.com/skitzellez/VisualPinball-Xbox/releases"><img alt="Latest release" src="https://img.shields.io/github/v/release/skitzellez/VisualPinball-Xbox?label=latest&color=107C10"></a>
  <a href="https://github.com/skitzellez/VisualPinball-Xbox/releases"><img alt="Downloads" src="https://img.shields.io/github/downloads/skitzellez/VisualPinball-Xbox/total?color=4CAF50"></a>
  <a href="https://github.com/skitzellez/VisualPinball-Xbox/stargazers"><img alt="Stars" src="https://img.shields.io/github/stars/skitzellez/VisualPinball-Xbox?color=F5C518&logo=github"></a>
  <a href="docs/license.txt"><img alt="License: GPLv3+ and others" src="https://img.shields.io/badge/license-GPLv3%2B-blue"></a>
  <img alt="Status: beta" src="https://img.shields.io/badge/status-beta-orange">
</p>

<p align="center">
  <img src="xbox/standalone/art/list.jpg" alt="The table list on an Xbox Series X" width="900">
</p>
<p align="center">
  <img src="xbox/standalone/art/table.jpg" alt="A table playing on an Xbox Series X" width="49%">
  <img src="xbox/standalone/art/menu.jpg" alt="The menu inside a table" width="49%">
</p>

> [!IMPORTANT]
> **No tables or ROMs are included**, apart from Visual Pinball's own small demo table. Bring your own, and only play what you have the right to play.

## ✨ Features

| | |
|---|---|
| 🎯 **Your tables, found for you** | Looks through your USB drives and the console's own drive for `.vpx` tables. |
| 🖼️ **Table pictures** | The first time you play a table, its picture is added to the list. A picture with the table's name beside the table is used instead. |
| 🔎 **Search, Favorites and Recent** | All with the controller. |
| 🎰 **Real machines** | PinMAME runs the machine's own program. The app tells you the exact ROM file a table needs if it is missing. |
| 🧩 **Plugins included** | PinMAME, B2S, FlexDMD, PinUP, AltSound and Serum. |
| 🔁 **Back to the list** | Leave a table and pick the next one, without restarting the app. |

## 🧰 What you need

- An **Xbox Series X or Series S** in **[Dev Mode](https://learn.microsoft.com/windows/uwp/xbox-apps/devkit-activation)**. It has not been tried on Xbox One.
- About **500 MB** of free Dev Mode storage while it installs.
- Your tables on a **USB drive** (NTFS).

## 📥 Install

1. Download `VisualPinball_..._x64.appx` from [Releases](https://github.com/skitzellez/VisualPinball-Xbox/releases/latest).
2. On the Xbox, open **Dev Home** and turn on **Remote Access**. Open the address it shows in your PC's or phone's browser.
3. Under **My games & apps**, choose **Add**, pick the file and press **Next**. If it asks for a dependency, add `Microsoft.VCLibs.x64.14.00.appx` from the same release page. Press **Start**.
4. In Dev Home, highlight **Visual Pinball**, press the **View** button, open **View details** and set **App type** to **Game**. Big tables need the extra memory.

New versions are installed the same way, over the old one. Your settings and scores stay. The app does not update itself.

## 🎱 Add your tables

```
Pinball\
  Some Table.vpx
  Some Table.directb2s   (its backglass, optional)
  <the machine's rom>.zip
```

- Make a folder named `Pinball` on the USB drive and put the `.vpx` files in it. If your download is a `.zip`, unpack it first.
- Put a machine's **ROM** right next to its table. **Keep the ROM zipped.** The `pinmame\roms` folder that PC players use works too.
- The first start of a machine takes a few seconds longer while it sets itself up.

## 🕹️ Controls

| Controller | In the list | On the table |
|---|---|---|
| **A** | Play | Launch the ball |
| **B** | Back, exit | Start a game |
| **X** | Search | |
| **Y** | Add to Favorites | Insert a coin |
| **LT / RT** | Page up / down | Left / right flipper |
| **LB / RB** | Change tab | Magna-save buttons |
| **Right stick** | | Pull the plunger back, let go to launch |
| **Left stick** | Move | Nudge the table |
| **D-pad** | Move | The machine's service menu |
| **Menu or View** | | Menu: Quit To Table List, Reset Machine, options |

## 🩺 Reporting a problem

Open an [issue](https://github.com/skitzellez/VisualPinball-Xbox/issues) or tell us on [Discord](https://discord.gg/RmhhWgguvw). Say which table it was, and attach these two files if you can.
They are in the Device Portal under **File explorer > LocalAppData > VisualPinball > LocalState > VPinballX**:

- `vpinball.log`
- `xbox_start.txt`

## 🛠️ The source

The source of the app is here: Visual Pinball X with the Xbox changes.

- The table list: `src/gv`
- The packaging: `xbox`
- SDL3 for Xbox, with our changes and how to build it: [xbox/sdl3-uwp.md](xbox/sdl3-uwp.md)
- The change to bgfx: `xbox/bgfx-corewindow.patch`
- The other libraries are fetched and built by `platforms/windows-x64/external.sh`

## 📜 Credits and licence

- **[Visual Pinball X](https://github.com/vpinball/vpinball)**: © the Visual Pinball team and contributors. GPLv3+, with older parts under the original licence: see [docs/license.txt](docs/license.txt).
- **[PinMAME](https://github.com/vpinball/pinmame)** and the people who wrote B2S, FlexDMD, PinUP, AltSound, Serum and the other plugins.
- **[SDL3 for Xbox](https://github.com/XboxEmulationHub/SDL3-UWP)** by XboxEmulationHub, with work by worleydl and SternXD, based on [SDL](https://github.com/libsdl-org/SDL) by Sam Lantinga and contributors.
- The VBScript engine (from Wine), bgfx, FFmpeg, FreeImage and the other libraries keep their own licences; the app carries them in its `licenses` folder.
- Screenshots: *Earthshaker* by VPW (VPin Workshop). The table is not part of this app.
- Xbox app and table list: Skitzelles.

This is a modified version of Visual Pinball X, not made or supported by the Visual Pinball team. Please report problems with this app here, not to them.

<!-- gv-family:start -->
## 🎮 The Game Vault family

Game Vault is one launcher plus emulators built to work with it. **Install [Game Vault](https://github.com/skitzellez/xbox-game-vault) and its setup adds the emulators for you**; for anything it leaves out, press **RT** in Game Vault.

**Apps**

| Project | What it is | Runs on |
|---|---|---|
| [Game Vault](https://github.com/skitzellez/xbox-game-vault) | The launcher: plug in a USB drive, pick a game, play. | Xbox Series X&#124;S |
| [Game Vault for Android](https://github.com/skitzellez/game-vault-android) | The same game library for phones, tablets and Android TV (beta). | Android |
| Game Vault for iPhone | The Game Vault look on iPhone (early test, not out yet). | iPhone |

**Emulators built for Game Vault**

| Project | What it is | Runs on |
|---|---|---|
| [Game Vault · Xbox (xbased)](https://github.com/skitzellez/xbased-GameVault) | Original Xbox and Sega Chihiro arcade | Xbox Series X&#124;S |
| [xemu for Xbox Dev Mode](https://github.com/skitzellez/xemu-uwp) | Original Xbox (the backup for games that need it) | Xbox Series X&#124;S |
| [Xenia for Game Vault](https://github.com/skitzellez/Xenia-GameVault) | Xbox 360 | Xbox Series X&#124;S |
| [DuckStation for Game Vault](https://github.com/skitzellez/PS1-GameVault) | PlayStation | Xbox Series X&#124;S |
| [XBSX2 for Game Vault](https://github.com/skitzellez/XBSX2-GameVault) | PlayStation 2 | Xbox Series X&#124;S |
| [RPCS3 for Game Vault](https://github.com/skitzellez/RPCS3-GameVault) | PlayStation 3 (early) | Xbox Series X&#124;S |
| [PPSSPP for Game Vault](https://github.com/skitzellez/PPSSPP-GameVault) | PSP | Xbox Series X&#124;S |
| [Game Vault · PS Vita](https://github.com/skitzellez/Vita-GameVault) | PlayStation Vita (early) | Xbox Series X&#124;S |
| [Dolphin for Game Vault](https://github.com/skitzellez/Dolphin-GameVault) | GameCube, Wii and Triforce arcade | Xbox Series X&#124;S |
| [Game Vault · Wii U (Cemu)](https://github.com/skitzellez/Cemu-GameVault) | Wii U | Xbox Series X&#124;S |
| [Game Vault · Azahar](https://github.com/skitzellez/Azahar-GameVault) | Nintendo 3DS | Xbox Series X&#124;S |
| [Game Vault · Ymir](https://github.com/skitzellez/Ymir-GameVault) | Sega Saturn | Xbox Series X&#124;S |
| [Flycast for Game Vault](https://github.com/skitzellez/Flycast-GameVault) | Dreamcast, and NAOMI, NAOMI 2 and Atomiswave arcade | Xbox Series X&#124;S |
| [RetroArch for Game Vault](https://github.com/skitzellez/RetroArch-GameVault) | Classic consoles, handhelds, computers and arcade (180+ systems) | Xbox Series X&#124;S, Android |
| [Supermodel for Game Vault](https://github.com/skitzellez/Supermodel-GameVault) | Sega Model 3 arcade (inside RetroArch) | Xbox Series X&#124;S |
| [Gambatte for Game Vault](https://github.com/skitzellez/Gambatte-GameVault) | Game Boy link cable in online rooms (inside RetroArch) | Xbox Series X&#124;S, Android |
| [Game Vault · Ikemen GO](https://github.com/skitzellez/IkemenGO-GameVault) | MUGEN fighting games | Xbox Series X&#124;S |
| [Game Vault · OpenBOR](https://github.com/skitzellez/OpenBOR-GameVault) | OpenBOR beat 'em up games | Xbox Series X&#124;S |
| [Game Vault · Visual Pinball](https://github.com/skitzellez/VPinball-GameVault) | Pinball tables | Xbox Series X&#124;S |
| [Game Vault · Flash](https://github.com/skitzellez/Flash-GameVault) | Flash games | Xbox Series X&#124;S |
| [Game Vault · Arcade](https://github.com/skitzellez/Arcade-GameVault) | Windows arcade games (early) | Xbox Series X&#124;S |
| [X1 BOX for Game Vault](https://github.com/skitzellez/x1box-gamevault) | Original Xbox | Android |

**Extras**

| Project | What it is | Runs on |
|---|---|---|
| [gamevault.fyi](https://gamevault.fyi) | The Game Vault website, with a page for every system | Any browser |
| [Install guide](https://gamevault.fyi/guide/) | From a new Xbox to your first game, step by step | Any browser |
| [Compatibility list](https://skitzellez.github.io/game-vault-compatibility/) | How games run, from real player reports | Any browser |
| [Free games](https://github.com/skitzellez/game-vault-free-games) | Freeware and shareware for the FREE GAMES tab | Game Vault |
| [Game Vault · Web](https://github.com/skitzellez/Web-GameVault) | Websites from the WEB menu, with the controller | Xbox Series X&#124;S |
| [Game Vault · Java](https://github.com/skitzellez/Java-GameVault) | Java phone games, and Old School RuneScape through RuneLite (beta) | Xbox Series X&#124;S |
| [**Visual Pinball for Xbox**](https://github.com/skitzellez/VisualPinball-Xbox) 📍 *you are here* | Visual Pinball X as its own app, without Game Vault | Xbox Series X&#124;S |
| [Fallout 1in2 for Xbox](https://github.com/skitzellez/Fallout1in2-Xbox) | The original Fallout, made for the controller | Xbox Series X&#124;S |
| [Game Vault updates](https://github.com/skitzellez/game-vault-updates) | Data Game Vault reads when it starts | Game Vault |

**💬 Help, news and bug reports:** [gamevault.fyi](https://gamevault.fyi), the [Game Vault Discord](https://discord.gg/RmhhWgguvw) (or this repo's Issues).
Please don't take problems with these builds to the original emulator teams: they don't make or support them.
<!-- gv-family:end -->

## ❤️ Support the project

Game Vault and all of its emulator builds are free, and they always will be. No ads, no locked features,
nothing behind a paywall.

I build all of this with the help of an AI coding assistant (Claude), and that's what lets bug fixes and new features
come out so fast. If you'd like to help keep it going, you can support the project on
**[Patreon](https://www.patreon.com/Skitzelles)**. Every bit helps, and there's never any pressure.

**You help just as much by:**
- saying yes to **"Help make Game Vault better?"** in Game Vault. It sends crash reports, and that's how most fixes happen
- reporting problems on the **[Discord](https://discord.gg/RmhhWgguvw)**
- telling your friends and sharing your clips

Thank you for playing. 💙

