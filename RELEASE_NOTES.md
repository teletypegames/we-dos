DOSINST – installs, updates and removes DOS programs from an FTP server.

**Install:** unzip `DOSINST-<version>.zip` to the DOS drive (for example `C:\DOSINST`), set the server and the target folder in `DOSINST.CFG` (by default `ftp.teletypegames.org` and `C:\APPS`), and start it with `DOSINST`. It needs a packet driver and mTCP's `DHCP.EXE` (see `README.md`). To update an installed DOSINST, replace its `DOSINST.EXE`.

**New in 0.1.0** (the first release):

- Lists the programs of the server (one folder with an `INFO.INI` each) with the server's and the installed version: `new`, `installed`, `UPDATE`, `local only`
- Enter installs or updates a program to `DEST\FOLDER`, with its subfolders; Del removes it
- `DOSINST LIST`, `DOSINST INSTALL folder` and `DOSINST REMOVE folder` for batch files
- Passive FTP to the server's own address, so it works behind NAT
