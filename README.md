# DOSINST – install programs from an FTP server

Wiki: https://wiki.teletypegames.org/others/dosinst

DOSINST installs, updates and removes programs on DOS machines from a read-only FTP share. Every folder in the share is one program, described by its `INFO.INI`. DOSINST lists them with the server's and the installed version, and copies the folder you pick to the local disk.

![DOSINST program list](screenshot.png)

## The FTP share

```
/                     (PATH in DOSINST.CFG)
  HELLO/
    INFO.INI          <- name, description, version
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
```

- Folders without an `INFO.INI` are skipped.
- File and folder names must be DOS 8.3 names (`HELLO.EXE`, not `hello-world.exe`). DOSINST stops with an error when it finds another name.
- `FILES.LST` (`crc32 size path` per line) lets DOSINST check every download. `server/mkfiles.sh FOLDER` writes it; run it whenever the folder changes. Without it, DOSINST checks only the size, with the FTP `SIZE` command.
- The server must allow passive mode (`PASV`). DOSINST connects to the data port on the server's own address and ignores the address in the PASV reply, so it also works behind NAT.

## Installing, updating, removing

- **Install**: the folder is first downloaded to `_DINEW` next to the target folder and every file is checked (CRC32 and size from `FILES.LST`, or the size). Only when all of it arrived intact are the files moved to `DEST\<folder>`, `INFO.INI` last. A broken or interrupted download leaves the installed program as it was.
- **Update**: if the installed `INFO.INI` has a different version than the server's, the program is shown as `UPDATE`. Installing again replaces its files. `INSTALL.LST` in the program's folder lists what DOSINST installed, so an update deletes the files the new version no longer has; files that exist only locally (saves, settings) are kept.
- **DOSINST itself**: the store's `DOSINST` folder is DOSINST. It is installed into the folder of `DOSINST.EXE` (not `DEST`), so DOSINST shows and installs its own updates; `DOSINST.CFG` is never overwritten, and DOSINST does not remove itself. Start it again after an update.
- **Remove**: deletes `DEST\<folder>` with everything in it.
- A program that is installed but no longer on the server is shown as `local only`; it can be removed.

## Usage

```
DOSINST                  menu
DOSINST LIST             list the programs
DOSINST INSTALL folder   install or update a program
DOSINST REMOVE folder    remove an installed program
```

Keys in the menu: Up/Down/PgUp/PgDn/Home/End select, **Enter** installs or updates, **Del** removes (asks first), **F5** reloads the list, **Esc** quits. Ctrl+Break stops a running transfer.

## Settings: DOSINST.CFG

`DOSINST.CFG` is read from the folder of `DOSINST.EXE`.

| Key | Default | |
|---|---|---|
| `SERVER` | – | FTP server name or IP address (required) |
| `PORT` | `21` | |
| `USER`, `PASSWORD` | `anonymous`, `dosinst@` | |
| `PATH` | `/` | folder on the server that holds the program folders |
| `DEST` | `C:\APPS` | programs are installed to `DEST\<folder>` |

## Network setup

DOSINST needs a packet driver and the mTCP configuration (`MTCPCFG`, filled in by mTCP's `DHCP.EXE`).

**DOSBox Staging** (`C:\MTCP` holds mTCP and the Crynwr `NE2000.COM`):

```
[ethernet]
ne2000 = on

[autoexec]
C:\MTCP\NE2000.COM 0x60 3 0x300 > NUL
SET MTCPCFG=C:\MTCP\MTCP.CFG
C:\MTCP\DHCP.EXE
```

From DOSBox the Mac is `10.0.2.2`; only connections started from DOS work, which is all DOSINST needs.

**A real machine** needs the packet driver of its own network card instead of `NE2000.COM`, then the same `MTCPCFG` and `DHCP.EXE` lines. It does not work in a DOS window of Windows 95/98, because Windows owns the network card there; restart in MS-DOS mode.

## The server

`compose.yaml` runs the FTP server (`server/ftpserver.py`, [pyftpdlib](https://github.com/giampaolo/pyftpdlib)) in a container: anonymous, read-only, passive mode only (`PORT`/`EPRT` get a 502), without root and with a read-only file system. It serves `./programs`, which is not in git: copy the program folders there.

```sh
echo FTP_MASQUERADE=<public IP> > .env   # the address announced in PASV replies
docker compose up -d --build
```

Ports: `21` (control) and `30000-30009` (passive data). DOSINST connects to the data port on the server's own address, so only other FTP clients need `FTP_MASQUERADE`.

The live server is `ftp.teletypegames.org` (the `dosinst` stack on vps.teletype.hu, `/srv/stacks/dosinst`). To publish a program, copy its folder into `/srv/stacks/dosinst/programs/`; no restart is needed.

## Building

The build needs [Open Watcom v2](https://github.com/open-watcom/open-watcom-v2) (the `ow-snapshot.tar.xz` release has macOS and Linux binaries). Unpack it to `~/.local/opt/watcom`, or set `WATCOM`, then:

```sh
SOURCE/build.sh
```

It builds `DOSINST.EXE` (8086 code, large model) from `SOURCE/DOSINST.CPP` and the mTCP library in `SOURCE/MTCP`.

## Tests

`SOURCE/test/run.sh` serves `SOURCE/test/repo` with `server/ftpserver.py` on the host (needs `pip install pyftpdlib`) and runs DOSINST in a headless DOSBox Staging: it lists, installs, updates and removes programs from the command line and from the menu, and checks the copied files byte by byte. The menu is tested with a test build (`build.sh test`) that takes its keys from `TESTKEYS` and saves the screen when they run out.

```sh
PYTHON=/path/to/python-with-pyftpdlib SOURCE/test/run.sh
```

To try it against a local server, start `FTP_ROOT=SOURCE/test/repo python3 server/ftpserver.py` and set `SERVER=10.0.2.2` and `PORT=2121` in `DOSINST.CFG`.

## Releases

Woodpecker (`.woodpecker.yaml`) builds and tests every push: `scripts/ci-toolchain.sh` installs the pinned Open Watcom and DOSBox Staging into a Debian image, `scripts/ci-build.sh` builds, `scripts/ci-test.sh` runs `SOURCE/test/run.sh`. A `vX.Y.Z` tag, which has to match `VERSION_STR` in `SOURCE/DOSINST.CPP`, also publishes a Gitea release with `RELEASE_NOTES.md` as its text and two files: `DOSINST-vX.Y.Z.zip` (the `DOSINST` folder to install) and `DOSINST.EXE` (to update an installed DOSINST). The same tag puts DOSINST into the store (`scripts/ci-store.sh`, the `store` step, which needs the repository trusted for volumes), so installed copies update themselves. The upload (`scripts/ci-upload.sh`) uses the `gitea_token` repository secret, or Woodpecker's forge credential when there is one.

```sh
git tag v0.1.0
git push origin v0.1.0
```

## License

DOSINST uses the [mTCP](http://www.brutman.com/mTCP/) TCP/IP library by Michael B. Brutman, which is GPLv3, so DOSINST is GPLv3 too (see `LICENSE`).
