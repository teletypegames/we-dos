# Changelog

## 0.8.0 — 2026-11-27

- Writes a GMENU `METADATA.INI` from `INFO.INI` into every program it installs or updates; a `METADATA.INI` it did not write is kept

## 0.7.1 — 2026-11-25

- Source documentation (Doxygen) with the release in the catalog; the program did not change

## 0.7.0 — 2026-11-22

- DOSINST is renamed WEDOS (`WEDOS.EXE`, `WEDOSW.EXE`, `WEDOS.CFG`, store folders `WEDOS` and `WEDOSW`); installed next to DOSINST it takes `DOSINST.CFG` over and removes the old folder

## 0.6.1 — 2026-10-25

- First release published by the WarpEngine pipeline, also into the Teletype Games catalog; the program did not change

## 0.6.0 — 2026-10-14

- The store is in the `APPS` folder of the FTP server: `PATH=/APPS` by default

## 0.5.1 — 2026-10-13

- The store and the title bar call it DOSInst Store

## 0.5.0 — 2026-10-12

- Smaller methods in the code, DOSLIB refactoring; no change in use

## 0.4.0 — 2026-10-11

- The code rebuilt in layers on DOSLIB, shared with GMENU
- Fixed: more than 7 programs on the server could overwrite the DOS build's memory
- `INFO.INI` and `DOSINST.CFG` read like `METADATA.INI` (BOM, `#` comments, quotes)
- Host unit tests and a layer check in the pipeline

## 0.3.0 — 2026-10-11

- `DOSINSTW.EXE`, the Windows 95+ build from the same source; `platform=DOS|WIN32` in `INFO.INI`; each build updates itself from its own store folder

## 0.2.0 — 2026-10-11

- DOSINST updates itself; safe installs checked by CRC32 and size (`FILES.LST`); updates delete files the new version no longer has (`INSTALL.LST`)

## 0.1.0 — 2026-10-11

First release (as DOSINST): lists, installs, updates and removes the programs of an FTP server; `LIST`, `INSTALL` and `REMOVE` commands for batch files; passive FTP behind NAT.
