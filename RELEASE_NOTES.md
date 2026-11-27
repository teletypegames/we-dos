WEDOS – installs, updates and removes DOS programs from an FTP server.

**Install on DOS:** unzip `WEDOS-<version>.zip` to the DOS drive (for example `C:\WEDOS`), set the server and the target folder in `WEDOS.CFG` (by default `ftp.teletypegames.org` and `C:\APPS`), and start it with `WEDOS`. It needs a packet driver and mTCP's `DHCP.EXE` (see `README.md`).

**Install on Windows 95 and later:** unzip `WEDOSW-<version>.zip` (for example to `C:\WEDOSW`) and start `WEDOSW.EXE`; it uses Windows' own TCP/IP.

Both update themselves from the store once installed.

**New in 0.8.0:**

- WEDOS writes a GMENU `METADATA.INI` into every program it installs or updates, from the program's `INFO.INI` (name, genre, year, description), so GMENU lists the installed programs with their data; a `METADATA.INI` WEDOS did not write is kept

**0.7.1:**

- The release has its source documentation in the catalog (Doxygen, opened with Open on the catalog page); the program itself did not change

**0.7.0:**

- DOSINST is WEDOS now (`WEDOS.EXE`, `WEDOSW.EXE`, `WEDOS.CFG`, the store folders `WEDOS` and `WEDOSW`). On a machine with DOSINST: install `WEDOS` from DOSINST's list; started without a `WEDOS.CFG`, it copies `DOSINST.CFG` from the `DOSINST` folder beside it, and removes that folder

**0.6.1:**

- No change in the program: the first release published by the pipeline the WarpEngine of teletypegames.org generates. Besides the Gitea release and the FTP store, it is in the Teletype Games catalog too, with every earlier version

**0.6.0:**

- The store moved to the `APPS` folder of the Teletype Games FTP server: `PATH` is `/APPS` by default and in the `DOSINST.CFG` of the zip. An installed DOSINST with `PATH=/` in its `DOSINST.CFG` needs `PATH=/APPS` there (the update keeps the old file)

**0.5.1:**

- The store and the title bar call it DOSInst Store (DOSInst Store for Windows for DOSINSTW); the folders, the executables and `DOSINST.CFG` keep their names

**0.4.0:**

- The code is rebuilt in layers (model, repositories, services, controllers, views) on DOSLIB, the library DOSINST shares with GMENU; the menu and the commands work as in 0.3.0
- Fixed: with more than 7 programs on the server the DOS build could overwrite its own memory (the program list was allocated too small)
- `INFO.INI` and `DOSINST.CFG` are read like GMENU's `METADATA.INI`: a UTF-8 byte order mark is skipped, `#` lines are comments, quotes around a value are removed
- Unit tests on the host and a layer check run in the pipeline before the DOSBox and Wine tests

**0.3.0:**

- `DOSINSTW.EXE`: DOSINST for Windows 95 and later, from the same source, with the same screen and commands (Winsock, console window)
- `platform=DOS` / `platform=WIN32` in `INFO.INI`: the DOS build does not list Windows programs
- Each build updates itself from its own store folder (`DOSINST`, `DOSINSTW`); on Windows the running executable is replaced right after DOSINSTW exits
- The pipeline builds and tests both (the Win32 build under Wine), and releases and publishes both

**0.2.0:**

- DOSINST updates itself: it is in the store too, its update installs into the folder of `DOSINST.EXE`, and `DOSINST.CFG` is kept
- Safe installs: everything is downloaded to a temporary folder and checked first (CRC32 and size from the server's `FILES.LST`, or the size), and the installed program is only changed when all of it arrived intact
- Updates delete the files the new version no longer has (`INSTALL.LST`), and keep the user's own files
- `server/mkfiles.sh` writes `FILES.LST` for a program folder

**0.1.0** (the first release):

- Lists the programs of the server (one folder with an `INFO.INI` each) with the server's and the installed version: `new`, `installed`, `UPDATE`, `local only`
- Enter installs or updates a program to `DEST\FOLDER`, with its subfolders; Del removes it
- `DOSINST LIST`, `DOSINST INSTALL folder` and `DOSINST REMOVE folder` for batch files
- Passive FTP to the server's own address, so it works behind NAT
