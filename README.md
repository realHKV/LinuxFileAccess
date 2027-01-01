<p align="center">
  <img src="assets/lantern-share.svg" width="80" alt="">
</p>
<h1 align="center">Lantern Share</h1>
<p align="center"><strong>Open selected Linux folders in your Android file manager.</strong></p>
<p align="center">
  <a href="https://github.com/realHKV/LinuxFileAccess/actions/workflows/linux.yml"><img src="https://github.com/realHKV/LinuxFileAccess/actions/workflows/linux.yml/badge.svg" alt="Linux build and tests"></a>
  <a href="https://github.com/realHKV/LinuxFileAccess/releases/download/v0.1.2/Lantern-Share-x86_64.AppImage">Download AppImage</a> · <a href="#install">Install</a> · <a href="#connect-from-android">Connect</a> · <a href="#troubleshooting">Troubleshooting</a>
</p>

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/folders-dark.png">
    <img src="docs/folders.png" width="930" alt="Lantern Share showing three read-only folders, a masked password and example SFTP connection details">
  </picture>
</p>

Lantern Share is a native Qt 6 desktop app for sharing folders over SFTP on a trusted local network. Drag folders into the window, choose permissions and start sharing. Your phone sees the folders together at `/`. Closing the app ends the session.

- **Read-only by default.** Allow uploads, edits and deletions separately for each folder.
- **A separate password.** Use the generated password or choose your own. Your Linux login stays private.
- **No background service.** Runs as your desktop user. Leaves the system SSH server alone. On UFW desktops you can approve a narrow LAN rule.
- **Local connections.** Select the network interface and port. Check the host fingerprint in **Connection help**.

This is an early public preview. Use it on trusted networks with files you have backed up. SFTP-capable clients on other platforms can connect too.

## Install

### AppImage · one file for most modern x86-64 desktops

[**Download Lantern Share 0.1.2**](https://github.com/realHKV/LinuxFileAccess/releases/download/v0.1.2/Lantern-Share-x86_64.AppImage). In your file manager, open **Properties → Permissions**, allow the file to run as a program, then double-click it. It includes Qt, the X11 and Wayland plugins, libssh and OpenSSL.

From a terminal in your download folder, the equivalent is

```sh
chmod +x Lantern-Share-x86_64.AppImage
./Lantern-Share-x86_64.AppImage
```

Use a desktop with glibc 2.36 or newer and Linux 5.6 or newer. If FUSE is unavailable, launch with `./Lantern-Share-x86_64.AppImage --appimage-extract-and-run`. Older systems, ARM devices and musl-based distributions should use a native build. See the [packaging notes](packaging/README.md) for details.

### CachyOS and Arch Linux · pacman

Download the [x86-64 Arch package](https://github.com/realHKV/LinuxFileAccess/releases/download/v0.1.2/lantern-share-0.1.2-1-x86_64.pkg.tar.zst). From the download folder, install it with

```sh
sudo pacman -U ./lantern-share-0.1.2-1-x86_64.pkg.tar.zst
```

Pacman resolves the required system libraries and adds the menu entry. This is a standalone package distributed on GitHub. For updates, download the new release and repeat the install command with its filename. If you previously used `make install`, your local copy in `~/.local/bin` may take precedence.

### Native archives for x86-64

Choose your distribution in [Releases](https://github.com/realHKV/LinuxFileAccess/releases). Extract the archive, open the extracted folder and launch `bin/lantern-share`. The builds use system libraries. If the desktop does not already have them, install the runtime dependencies listed below.

| Distribution | Runtime packages |
| --- | --- |
| CachyOS / Arch Linux | `qt6-base qt6-svg libssh openssl` |
| Debian 12 | `libqt6widgets6 libqt6network6 libqt6svg6 qt6-qpa-plugins libssh-4 libssl3` |
| Ubuntu 24.04 | `libqt6widgets6t64 libqt6network6t64 libqt6svg6 qt6-qpa-plugins libssh-4 libssl3t64` |
| Fedora | `qt6-qtbase-gui qt6-qtsvg libssh openssl-libs` |

For a menu shortcut, run these commands from the extracted folder with `~/.local/bin` on your PATH.

```sh
install -Dm755 bin/lantern-share ~/.local/bin/lantern-share
install -Dm644 share/applications/lantern-share.desktop ~/.local/share/applications/lantern-share.desktop
install -Dm644 share/icons/hicolor/scalable/apps/lantern-share.svg ~/.local/share/icons/hicolor/scalable/apps/lantern-share.svg
```

### Build from source

For other Linux distributions or architectures, build from source with a C++20 compiler, Qt 6.4 or newer, libssh with server support, OpenSSL, GNU Make and a Linux kernel with `openat2` (5.6+). Install the dependencies for your distribution first.

<details open>
<summary><strong>CachyOS / Arch Linux</strong></summary>

```sh
sudo pacman -S --needed git gcc make pkgconf qt6-base qt6-svg libssh openssl
```
</details>

<details>
<summary><strong>Debian / Ubuntu</strong></summary>

```sh
sudo apt update
sudo apt install git g++ make pkg-config qt6-base-dev qt6-svg-dev libssh-dev libssl-dev
```
</details>

<details>
<summary><strong>Fedora</strong></summary>

```sh
sudo dnf install git gcc-c++ make pkgconf-pkg-config qt6-qtbase-devel qt6-qtsvg-devel libssh-devel openssl-devel
```
</details>

Then build and install for your user.

```sh
git clone https://github.com/realHKV/LinuxFileAccess.git
cd LinuxFileAccess
make -j2
make install
```

Launch **Lantern Share** from your applications menu or run `~/.local/bin/lantern-share`. To try it before installing, run `./build/lantern-share`. On Wayland, install your distribution’s Qt 6 Wayland platform plugin if needed.

## Connect from Android

1. Connect both devices to the same local network. Ethernet on the PC and Wi-Fi on the phone work if they share a subnet.
2. Select **Choose folder** or drag folders into Lantern Share. Leave **Read only** selected for browsing, streaming and downloading.
3. Check the network and edit the username if desired. Click **Start sharing**. If UFW is enabled, choose **Allow until stopped** and authenticate in the system prompt. Use the eye button to reveal your SFTP password.
4. In a file manager with SFTP support, add a network location and select **SFTP**. In EX File Manager, look under network storage for **SFTP (SSH)**. LAN / SMB, FTP and FTPS are different protocols. Enter the values from the window.

| Field | Value |
| --- | --- |
| Host | The Linux PC’s displayed IPv4 address |
| Port | `2222` by default |
| Username | The displayed username (default `share`) |
| Password | The app’s access password |
| Starting directory | `/` |

5. Check the SHA-256 host fingerprint against **Connection help** before trusting the first connection. If it differs, cancel and check the host and port.
6. Open a folder. Click **Stop sharing** when finished or before changing access.

The app remembers folder paths, the username and the port. Each launch starts with sharing off, a fresh password and read-only permissions. Update any password saved by your phone after restarting the app.

### Firewall and connection status

The status line distinguishes a device that never reached the app from a rejected login or a completed SFTP session. With UFW installed, **Firewall** lets you request or remove access through your desktop’s authentication prompt. The rule allows the displayed TCP port from the local subnet on the selected interface to this computer's current address. By default the helper removes the temporary rule when sharing stops, the network disappears or the window closes. The app shows the commands before approval. The helper needs iptables and the UFW input chain.

Select **Keep firewall access after closing** only if you want a persistent UFW rule. To remove a saved rule, return to **Firewall** with the same interface, address and port, uncheck the option and choose **Remove rule**. A saved rule can allow other programs using the same port even after Lantern Share closes. On other firewalls, configure the equivalent rule using the system settings.

## Troubleshooting

| Symptom | What to check |
| --- | --- |
| Start button disabled | Select a folder and a private IPv4 network. Use at least 10 characters for a custom password. |
| Phone times out | Check the interface and subnet. Guest Wi-Fi, VPNs, client isolation or a firewall can interfere. If needed, allow the selected TCP port from your LAN only. |
| Login fails | Choose SFTP, match the displayed username and check for a saved password from a previous session. |
| Upload fails | Stop sharing, enable **Read & write** for the target and restart. Check local permissions and free space. |
| Folder missing | Use unique folder names and avoid overlapping selections. Select mounted drives directly. |
| Port in use | Change the port in the desktop app and enter the same number on the phone. |

## Scope and safety

Only private IPv4 networks are listed. The server binds to the selected address and filters clients by subnet. Do not forward the port to the internet. Anyone on that subnet with the password has the same access. **Read & write** can permanently overwrite or delete files. Use a dedicated incoming folder when possible.

Hidden entries, symlinks, multiply linked regular files, special files and nested mounts are skipped. Remote permission changes, timestamp preservation and cross-folder renames are unsupported. See [security and implementation notes](SECURITY.md) for limitations.

## Development

`make test` runs the Qt interface offscreen and exercises the SFTP service with OpenSSH on loopback. It requires Python 3, the OpenSSH client and a working loopback interface. Tests use temporary folders and credentials. `make screenshots` regenerates the light and dark screenshots using sample paths and a fictional network configuration.

Packagers can stage the executable, desktop entry and scalable icon with `make install PREFIX=/usr DESTDIR="$PWD/build/stage"`.

No open-source license has been selected for this project.
