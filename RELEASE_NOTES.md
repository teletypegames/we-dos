DOSINST – installs, updates and removes DOS programs from an FTP server.

**Install:** unzip `DOSINST-<version>.zip` to the DOS drive (for example `C:\DOSINST`), set the server and the target folder in `DOSINST.CFG` (by default `ftp.teletypegames.org` and `C:\APPS`), and start it with `DOSINST`. It needs a packet driver and mTCP's `DHCP.EXE` (see `README.md`). To update an installed DOSINST, replace its `DOSINST.EXE`.

**New in 0.2.0:**

- DOSINST updates itself: it is in the store too, its update installs into the folder of `DOSINST.EXE`, and `DOSINST.CFG` is kept
- Safe installs: everything is downloaded to a temporary folder and checked first (CRC32 and size from the server's `FILES.LST`, or the size), and the installed program is only changed when all of it arrived intact
- Updates delete the files the new version no longer has (`INSTALL.LST`), and keep the user's own files
- `server/mkfiles.sh` writes `FILES.LST` for a program folder

**0.1.0** (the first release):

- Lists the programs of the server (one folder with an `INFO.INI` each) with the server's and the installed version: `new`, `installed`, `UPDATE`, `local only`
- Enter installs or updates a program to `DEST\FOLDER`, with its subfolders; Del removes it
- `DOSINST LIST`, `DOSINST INSTALL folder` and `DOSINST REMOVE folder` for batch files
- Passive FTP to the server's own address, so it works behind NAT
