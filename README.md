<p align="center">
  <img src="assets/lantern-share.svg" width="76" alt="">
</p>
<h1 align="center">Lantern Share</h1>
<p align="center"><strong>Open Linux folders in your device’s file explorer over the local network.</strong></p>
<p align="center">
  <a href="https://github.com/realHKV/LinuxFileAccess/releases/tag/v0.2.0"><img src="https://img.shields.io/badge/Download-v0.2.0-007569?style=flat-square" alt="Download version 0.2.0"></a>
  <a href="https://github.com/realHKV/LinuxFileAccess/actions/workflows/linux.yml"><img src="https://github.com/realHKV/LinuxFileAccess/actions/workflows/linux.yml/badge.svg?branch=main" alt="Linux build and tests"></a>
</p>
<p align="center">
  <a href="#install">Install</a> · <a href="#connect-a-device">Connect a device</a> · <a href="#troubleshooting">Troubleshooting</a> · <a href="SECURITY.md">Security</a>
</p>
<p align="center"><strong>First install</strong> · Choose a native package to install Samba and dependencies automatically.<br>Using the AppImage? <a href="#appimage">Check the required system packages first.</a></p>

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/folders-dark.png">
    <img src="docs/folders.png" width="950" alt="Lantern Share with three read-only folders, a masked access password and the PC name for LAN discovery">
  </picture>
</p>

Drag folders into Lantern Share, click **Start sharing**, then scan for your PC under **LAN / SMB** in a file explorer. Each folder appears as a separate share after you sign in. If your file explorer supports discovery, you can skip typing an address or port.

- **Choose access per folder.** Keep photos read-only and enable uploads in a separate folder.
- **Use a separate login.** Edit the username and reveal the generated password with the eye button. Each launch starts with a fresh password and read-only access.
- **Share on demand.** Stop sharing or close the window to end the session. Lantern Share remembers your folder list and username.

## Install

**Install on the Linux PC only.** Use the command for your distribution in the download folder. The package manager installs Samba, Python 3, PolicyKit and Qt with the app. Your desktop needs an authentication agent. On the other device, use a file explorer that supports SMB 2 or 3 with signing.

| Linux desktop · x86-64 | Download | Install |
| --- | --- | --- |
| CachyOS / Arch | [Arch package](https://github.com/realHKV/LinuxFileAccess/releases/download/v0.2.0/lantern-share-0.2.0-1-x86_64.pkg.tar.zst) | `sudo pacman -U ./lantern-share-0.2.0-1-x86_64.pkg.tar.zst` |
| Debian 12 | [Debian package](https://github.com/realHKV/LinuxFileAccess/releases/download/v0.2.0/lantern-share-0.2.0-debian-12_amd64.deb) | `sudo apt install ./lantern-share-0.2.0-debian-12_amd64.deb` |
| Ubuntu 24.04 | [Ubuntu package](https://github.com/realHKV/LinuxFileAccess/releases/download/v0.2.0/lantern-share-0.2.0-ubuntu-24.04_amd64.deb) | `sudo apt install ./lantern-share-0.2.0-ubuntu-24.04_amd64.deb` |
| Fedora | [RPM package](https://github.com/realHKV/LinuxFileAccess/releases/download/v0.2.0/lantern-share-0.2.0-1.x86_64.rpm) | `sudo dnf install ./lantern-share-0.2.0-1.x86_64.rpm` |

Launch **Lantern Share** from your applications menu. It checks for missing programs before showing the folder picker. Some distributions start a system Samba server during installation. Lantern Share runs its own session and leaves existing services alone. If a port is busy, see [troubleshooting](#troubleshooting).

### AppImage

**Install the system requirements first.** The AppImage bundles Qt and its display plugins. It uses Samba, Python 3 and PolicyKit from your distribution. The first-run check lists any missing commands and offers a copyable install command on supported systems.

| Distribution | Run in a terminal if needed |
| --- | --- |
| Arch / CachyOS | `sudo pacman -S --needed samba python polkit` |
| Debian / Ubuntu | `sudo apt install samba samba-common-bin python3 pkexec` |
| Fedora | `sudo dnf install samba samba-common-tools python3 polkit` |

On other distributions, check that `smbd`, `nmbd`, `smbpasswd`, `python3` and `pkexec` are installed.

[Download the x86-64 AppImage](https://github.com/realHKV/LinuxFileAccess/releases/download/v0.2.0/Lantern-Share-x86_64.AppImage), allow it to run as a program in file properties and double-click it. From a terminal, use

```sh
chmod +x Lantern-Share-x86_64.AppImage
./Lantern-Share-x86_64.AppImage
```

The image targets glibc 2.36 or newer. If FUSE is unavailable, use `./Lantern-Share-x86_64.AppImage --appimage-extract-and-run`. [Checksums and native archives](https://github.com/realHKV/LinuxFileAccess/releases/tag/v0.2.0) are available for manual installation. Archives also require system Qt 6 and Qt SVG.

## Connect a device

1. Connect both devices to the same trusted Wi-Fi or Ethernet network. Choose **Add folder**, **Choose folder**, or drag a folder into the window.
2. Check the network and folder permissions. Click **Start sharing**. Review the requested access, click **Start LAN sharing** and approve the desktop prompt for Python 3.
3. When **Sharing on** appears, open **LAN**, **Network** or **SMB** in your device’s file explorer. Scan or refresh, then select the **PC name** shown in Lantern Share. Some explorers display its address instead.
4. Choose **Registered user**. Enter the app’s **Username** and **Access password**. Leave the domain blank. Open a folder.

**No scan option?** Choose **Connect to server** and enter `smb://` followed by the address shown in the app, for example `smb://192.168.1.42`. If asked for a port, use `445`.

> [!IMPORTANT]
> Use a trusted LAN. SMB 2 transfers can be unencrypted. Anyone with the session login has the same folder permissions. **Read & write** allows permanent changes and deletions. Keep backups and avoid forwarding these ports to the internet.

## Troubleshooting

| What you see | What to try |
| --- | --- |
| PC missing from a scan | Try the address above. Check local network permissions, guest Wi-Fi isolation, VPNs and firewall settings. |
| Login rejected | Use the current app password. Clear saved credentials after relaunching. Select SMB 2 or 3 and disable guest login. |
| Port already in use | Check for an existing Samba or NetBIOS server on TCP 445 or UDP 137–138. Lantern Share leaves other services running. |
| No authorization prompt | Check that PolicyKit and your desktop authentication agent are running. Launch the app as your regular user. |
| Folder rejected | Choose separate folders with unique, visible names. Select mounted drives separately and avoid folders containing other mounts. |
| Upload denied | Stop sharing, set **Read & write** for the destination, check your Linux permissions and start again. |

On UFW systems, the startup dialog can allow temporary access from the selected subnet. Existing rules are left in place. [Security notes](SECURITY.md) explain the helper, discovery, ports and cleanup.

## Build from source

Use a C++20 compiler, GNU Make, pkg-config, Python 3 and Qt 6.4 or later with Widgets, Network, DBus and SVG. Install the runtime packages above for sharing.

<details>
<summary><strong>Build dependencies by distribution</strong></summary>

```sh
# Arch / CachyOS
sudo pacman -S --needed git gcc make pkgconf qt6-base qt6-svg

# Debian / Ubuntu
sudo apt install git g++ make pkg-config qt6-base-dev qt6-svg-dev

# Fedora
sudo dnf install git gcc-c++ make pkgconf-pkg-config qt6-qtbase-devel qt6-qtsvg-devel
```

</details>

```sh
git clone https://github.com/realHKV/LinuxFileAccess.git
cd LinuxFileAccess
make -j2
make test
./build/lantern-share
```

Use `make install` for a per-user installation. See [packaging and integration tests](packaging/README.md) for distribution builds and the isolated LAN test.

No open-source license has been selected for this project.
