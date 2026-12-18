# WEDOS – install programs from an FTP server

Wiki: https://wiki.teletypegames.org/dos/we-dos

WEDOS installs, updates and removes programs on DOS machines from a read-only FTP share. Every folder in the share is one program, described by its `INFO.INI`. WEDOS lists them with the server's and the installed version, and copies the folder you pick to the local disk.

There are two builds of the same source: `WEDOS.EXE` for DOS (mTCP over a packet driver) and `WEDOSW.EXE` for Windows 95 and later (Winsock, in a console window). They look and work the same; WEDOSW is for Windows machines, where a DOS program does not reach the network.

![WEDOS program list](screenshot.png)

## The FTP share

```
/APPS/                (PATH in WEDOS.CFG)
  HELLO/
    INFO.INI          <- name, description, version, genre, year
    FILES.LST         <- optional: CRC32 and size of every file (server/mkfiles.sh)
    HELLO.EXE
    DATA/LEVEL1.DAT   <- subfolders are copied too
  OTHER/
    INFO.INI
    ...
```

```ini
[program]
name=Hello World
description=The description, in one line.
version=1.0
platform=DOS
genre=Tool
year=2026
```

- Folders without an `INFO.INI` are skipped.
- `genre` and `year` are optional; WEDOS passes them on to GMENU (see below).
- `platform` is optional: `DOS` or `WIN32`. WEDOS.EXE does not list `WIN32` programs; WEDOSW lists both, since Windows runs DOS programs too.
- File and folder names must be DOS 8.3 names (`HELLO.EXE`, not `hello-world.exe`). WEDOS stops with an error when it finds another name.
- `FILES.LST` (`crc32 size path` per line) lets WEDOS check every download. `server/mkfiles.sh FOLDER` writes it; run it whenever the folder changes. Without it, WEDOS checks only the size, with the FTP `SIZE` command.
- The server must allow passive mode (`PASV`). WEDOS connects to the data port on the server's own address and ignores the address in the PASV reply, so it also works behind NAT.

## Installing, updating, removing

- **Install**: the folder is first downloaded to `_DINEW` next to the target folder and every file is checked (CRC32 and size from `FILES.LST`, or the size). Only when all of it arrived intact are the files moved to `DEST\<folder>`, `INFO.INI` last. A broken or interrupted download leaves the installed program as it was.
- **Update**: if the installed `INFO.INI` has a different version than the server's, the program is shown as `UPDATE`. Installing again replaces its files. `INSTALL.LST` in the program's folder lists what WEDOS installed, so an update deletes the files the new version no longer has; files that exist only locally (saves, settings) are kept.
- **METADATA.INI for GMENU**: after an install or update WEDOS writes a [GMENU](https://git.teletypegames.org/dos/gmenu) `METADATA.INI` into the program's folder from its `INFO.INI` (`NAME`, `GENRE`, `YEAR`, `DESCRIPTION`; a missing key is left out), so pointing GMENU at `DEST` lists the installed programs with their data. Its first line is `; Written by WEDOS from INFO.INI`; a `METADATA.INI` without that line (written by hand, edited in GMEDIT, or shipped in the program's folder) is never overwritten. It is not in `INSTALL.LST`, and removing the program deletes it with the folder. WEDOS's own folder gets none.
- **WEDOS itself**: the store's `WEDOS` folder is the DOS build and `WEDOSW` the Win32 build; each build lists only its own. It is installed into the folder of the running executable (not `DEST`), so WEDOS shows and installs its own updates; `WEDOS.CFG` is never overwritten, and WEDOS does not remove itself. Start it again after an update. Windows does not let a running program be overwritten, so WEDOSW moves the new executable in as `WEDOSW.NEW`; when WEDOSW exits, `WEDOSW.NEW /REPLACE` waits for it and copies itself over `WEDOSW.EXE`, and the next start deletes `WEDOSW.NEW`.
- **Remove**: deletes `DEST\<folder>` with everything in it.
- **From DOSINST**: WEDOS was called DOSINST. Install `WEDOS` from the store's list next to an installed DOSINST: started without a `WEDOS.CFG`, it copies the `DOSINST.CFG` of the `DOSINST` folder beside its own (`DOSINSTW` for WEDOSW), and once it runs it removes `DEST\DOSINST`.
- A program that is installed but no longer on the server is shown as `local only`; it can be removed.

## Usage

```
WEDOS                  menu
WEDOS LIST             list the programs
WEDOS INSTALL folder   install or update a program
WEDOS REMOVE folder    remove an installed program
```

Keys in the menu: Up/Down/PgUp/PgDn/Home/End select, **Enter** installs or updates, **Del** removes (asks first), **F5** reloads the list, **Esc** quits. Ctrl+Break stops a running transfer.

## Settings: WEDOS.CFG

`WEDOS.CFG` is read from the folder of `WEDOS.EXE`.

| Key | Default | |
|---|---|---|
| `SERVER` | – | FTP server name or IP address (required) |
| `PORT` | `21` | |
| `USER`, `PASSWORD` | `anonymous`, `wedos@` | |
| `PATH` | `/APPS` | folder on the server that holds the program folders |
| `DEST` | `C:\APPS` | programs are installed to `DEST\<folder>` |

## Network setup

WEDOS needs a packet driver and the mTCP configuration (`MTCPCFG`, filled in by mTCP's `DHCP.EXE`).

**DOSBox Staging** (`C:\MTCP` holds mTCP and the Crynwr `NE2000.COM`):

```
[ethernet]
ne2000 = on

[autoexec]
C:\MTCP\NE2000.COM 0x60 3 0x300 > NUL
SET MTCPCFG=C:\MTCP\MTCP.CFG
C:\MTCP\DHCP.EXE
```

From DOSBox the Mac is `10.0.2.2`; only connections started from DOS work, which is all WEDOS needs.

**A real machine** needs the packet driver of its own network card instead of `NE2000.COM`, then the same `MTCPCFG` and `DHCP.EXE` lines. WEDOS.EXE does not work in a DOS window of Windows 95/98, because Windows owns the network card there: use `WEDOSW.EXE` there, which needs nothing but Windows' own TCP/IP.

## The server

The store is the `APPS` folder of the Teletype Games FTP server, `ftp://ftp.teletypegames.org/APPS` ([infra/ftp-server](https://git.teletypegames.org/infra/ftp-server)): anonymous, read-only, passive mode only. Ports: `21` (control) and `30000-30019` (passive data). WEDOS connects to the data port on the server's own address, so it needs no masquerading.

The folder is the DOS directory feed of the WarpEngine of teletypegames.org (`WARP_DIR/directories/APPS` on the server, mounted as `APPS`): a tag of a program's repository publishes it to the catalog, and the engine rebuilds the directory from the catalog, each program's folder without its settings files and with an `INFO.INI` and a `FILES.LST`. A program hidden or deleted in the catalog leaves the store. By hand: copy a folder into `/srv/stacks/teletype-games/data/softwares/directories/APPS/` and run `server/mkfiles.sh` on it; the engine leaves a folder it did not write in place, and no restart is needed.

The root of the server has `APPS`, `C64`, `PLUS4`, `WARP` and `WIKI`. A WEDOS older than 0.6.0 has `PATH=/` in its `WEDOS.CFG`, which an update never changes: set `PATH=/APPS` in it by hand.

## Building

The build needs [Open Watcom v2](https://github.com/open-watcom/open-watcom-v2) (the `ow-snapshot.tar.xz` release has macOS and Linux binaries). Unpack it to `~/.local/opt/watcom`, or set `WATCOM`, then:

```sh
SOURCE/build.sh
```

It builds both executables from the same layers; only the platform under them differs:

| | DOS: `WEDOS.EXE` | Win32: `WEDOSW.EXE` |
|---|---|---|
| Code | 16-bit, 8086, large model | 32-bit, 386, Windows 95 and later |
| Entry | `SOURCE/main_wedos.cpp` | `SOURCE/main_wedosw.cpp` |
| Network | mTCP (`SOURCE/MTCP`) over a packet driver: `platform/dos/mtcp_network` | Winsock 1.1: `platform/win32/winsock_network` |
| Screen, keys | video memory, BIOS (`lib/doslib/platform/dos`) | a console screen buffer of its own (`lib/doslib/platform/win32`) |

## Structure

The code is in layers; each one uses only the ones below it, and only through their interfaces (`SOURCE/lib/doslib/tools/check_layers.py` checks the includes):

| Folder | Layer |
|---|---|
| `SOURCE/model` | The data and its rules, no I/O: `Program`, `ProgramList`, `Manifest` (FILES.LST), `InstallList` (INSTALL.LST), `GameMetadata` (the METADATA.INI for GMENU), `Config`, `BuildProfile` (what differs between the DOS and the Win32 build). |
| `SOURCE/repository` | Interfaces of the storage: the store on the server (`RemoteProgramRepository`), the installed programs, the staging area of an install, the configuration. Their implementations: `repository/ftp` (the store over FTP) and `repository/fs` (the disk). |
| `SOURCE/service` | What WEDOS does: `CatalogService` (the program list), `InstallService` (download, check, replace, delete the stale files, update itself), `RemoveService`. |
| `SOURCE/controller` | The menu (`MenuController`) and the command line (`CliController`): keys and commands become service calls. |
| `SOURCE/view` | The menu screen and the command line output. |
| `SOURCE/platform` | WEDOS's own ports (`SelfUpdater`, `exeDir`) and their DOS / Win32 implementations, the network adapters. |
| `SOURCE/app` | `runWedos`: puts the layers together for a machine. |
| `SOURCE/lib/doslib` | DOSLIB, shared with [GMENU](https://git.teletypegames.org/dos/gmenu): strings, INI, CRC-32, the FTP client, the screen and the keyboard, the file system, the test helpers. |

The rules of the code (C++98 for Open Watcom, interfaces, names, format) are in `SOURCE/lib/doslib/README.md`.

## Tests

`SOURCE/test/unit/run.sh` runs the unit tests on the host with its C++ compiler: every layer above the platform, on a fake store and an in-memory disk (the catalog, an install with a bad checksum, an update that deletes the stale files, a self update with a locked executable, the menu with scripted keys). It needs no DOSBox and checks the layers first.

```sh
SOURCE/test/unit/run.sh            # all
SOURCE/test/unit/run.sh install    # the tests with "install" in their name
```

`SOURCE/test/run.sh` serves `SOURCE/test/repo` as `APPS` with `SOURCE/test/ftpserver.py` on the host (needs `pip install pyftpdlib`) and runs WEDOS.EXE in a headless DOSBox Staging: it lists, installs, updates and removes programs from the command line and from the menu, checks the copied files byte by byte, breaks a download on purpose and updates WEDOS itself. The menu is tested with a test build (`build.sh test`) that takes its keys from `TESTKEYS` and saves the screen when they run out. `SOURCE/test/runw32.sh` does the same with WEDOSW.EXE under Wine, from the command line.

```sh
PYTHON=/path/to/python-with-pyftpdlib SOURCE/test/run.sh
PYTHON=/path/to/python-with-pyftpdlib SOURCE/test/runw32.sh    # needs Wine
```

To try it against a local server, start `FTP_ROOT=SOURCE/test/repo python3 SOURCE/test/ftpserver.py` and set `SERVER=10.0.2.2`, `PORT=2121` and `PATH=/` in `WEDOS.CFG`.

## Releases

Woodpecker (`.woodpecker.yaml`, a `platform: dos` marker) runs the pipeline the WarpEngine of teletypegames.org serves, with the commands of the [dos-tools](https://git.teletypegames.org/build/dos-tools) builder image (Open Watcom, DOSBox Staging, Wine, clang-format): on every push `dos-check` (the code style and the host unit tests: `format: clang-format`, `test: host` in the marker) and `dos-build`, which builds `programs: WEDOS WEDOSW` from `SOURCE/main_wedos.cpp` and `SOURCE/main_wedosw.cpp` by the image's source conventions; the layer check and the DOSBox/Wine tests run locally. The `vX.Y.Z` tag of a release publishes a Gitea release with `RELEASE_NOTES.md` as its text and four files: `WEDOS-vX.Y.Z.zip` and `WEDOSW-vX.Y.Z.zip` (the folders to install on DOS and on Windows) and `WEDOS.EXE` and `WEDOSW.EXE` (to update an installed one by hand), and publishes the release to the WarpEngine catalog, whose DOS directory feed is the store: the engine puts both builds there (the `WEDOS` and `WEDOSW` folders, without `WEDOS.CFG`), so installed copies update themselves. What a release holds is the `dos` block of `we.metadata.json`.

A release is a raised version: raise `version` in `we.metadata.json` together with `Version` in `SOURCE/app/version.h` (the two have to match), and push it to master. The pipeline tags the commit `vX.Y.Z` itself, and that tag's pipeline makes the release. A push that leaves the version as it is only builds and tests; a tag made by hand still works, but has to match the version. Off master a push builds a `dev-` version, which never reaches the store.

```sh
# edit we.metadata.json and SOURCE/app/version.h, then
git commit -am "Version X.Y.Z"
git push origin master
```

## License

WEDOS uses the [mTCP](http://www.brutman.com/mTCP/) TCP/IP library by Michael B. Brutman, which is GPLv3, so WEDOS is GPLv3 too (see `LICENSE`).
