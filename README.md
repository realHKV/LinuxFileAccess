<p align="center">
  <img src="assets/icons/128.png" width="80" height="80" alt="">
</p>
<h1 align="center">Lantern Share</h1>
<p align="center"><strong>Open selected Linux folders in your device’s file explorer over the local network.</strong></p>
<p align="center">
  <a href="https://github.com/realHKV/LinuxFileAccess/releases/latest"><img src="https://img.shields.io/github/v/release/realHKV/LinuxFileAccess?label=Download&amp;color=007569&amp;style=flat-square" alt="Download the latest release"></a>
  <a href="https://github.com/realHKV/LinuxFileAccess/actions/workflows/linux.yml"><img src="https://github.com/realHKV/LinuxFileAccess/actions/workflows/linux.yml/badge.svg?branch=main" alt="Linux build and tests"></a>
</p>
<p align="center">
  <a href="#install">Install</a> · <a href="#connect-a-device">Connect a device</a> · <a href="#troubleshooting">Troubleshooting</a> · <a href="#contributing">Contribute</a> · <a href="SECURITY.md">Security</a>
</p>

**Installing for the first time?** Choose a [native package](#install) so your package manager installs Samba and the other dependencies. For the [AppImage](#appimage), install Samba, Python 3 and PolicyKit first.

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/folders-dark.png">
    <img src="docs/folders.png" width="950" alt="Lantern Share showing read-only folders, a masked access password and the PC name to look for in a LAN scan">
  </picture>
</p>

Lantern Share turns each folder you choose into a separate SMB share. Install it on your Linux PC, then use the file explorer already on your other device. If the explorer supports LAN discovery, select your PC by name without typing an address or port.

- **Choose what devices can change.** Keep your photos read-only and allow uploads in a separate folder.
- **Use a separate login.** Pick a username and use the generated password or set your own. Keep your Linux password private.
- **End access when you’re done.** Stop sharing or close the window. The next launch remembers your folders and username, with sharing off, read-only access and a fresh password.

## Install

Download the package for your **x86-64 Linux PC** and run the matching command from your downloads folder. Your package manager installs Samba, Python 3, PolicyKit and Qt. Your desktop also needs an authentication agent.

| Distribution | Download | Install |
| --- | --- | --- |
| CachyOS / Arch | [Arch package](https://github.com/realHKV/LinuxFileAccess/releases/download/v0.2.1/lantern-share-0.2.1-1-x86_64.pkg.tar.zst) | `sudo pacman -U ./lantern-share-0.2.1-1-x86_64.pkg.tar.zst` |
| Debian 12 | [Debian package](https://github.com/realHKV/LinuxFileAccess/releases/download/v0.2.1/lantern-share-0.2.1-debian-12_amd64.deb) | `sudo apt install ./lantern-share-0.2.1-debian-12_amd64.deb` |
| Ubuntu 24.04 | [Ubuntu package](https://github.com/realHKV/LinuxFileAccess/releases/download/v0.2.1/lantern-share-0.2.1-ubuntu-24.04_amd64.deb) | `sudo apt install ./lantern-share-0.2.1-ubuntu-24.04_amd64.deb` |
| Fedora | [RPM package](https://github.com/realHKV/LinuxFileAccess/releases/download/v0.2.1/lantern-share-0.2.1-1.x86_64.rpm) | `sudo dnf install ./lantern-share-0.2.1-1.x86_64.rpm` |

Open **Lantern Share** from your applications menu. The app checks for missing programs and offers setup instructions before you select any folders.

### AppImage

The [x86-64 AppImage](https://github.com/realHKV/LinuxFileAccess/releases/download/v0.2.1/Lantern-Share-x86_64.AppImage) bundles Qt and its display plugins. It requires glibc 2.36 or newer and the following system packages.

| Distribution | Install prerequisites |
| --- | --- |
| CachyOS / Arch | `sudo pacman -S --needed samba python polkit` |
| Debian / Ubuntu | `sudo apt install samba samba-common-bin python3 pkexec` |
| Fedora | `sudo dnf install samba samba-common-tools python3 polkit` |

On other distributions, check for `smbd`, `nmbd`, `smbpasswd`, `python3` and `pkexec`. Allow the AppImage to run as a program in file properties and double-click it, or run these commands in the download folder.

```sh
chmod +x Lantern-Share-x86_64.AppImage
./Lantern-Share-x86_64.AppImage
```

If FUSE is unavailable, use `./Lantern-Share-x86_64.AppImage --appimage-extract-and-run`.

<details>
<summary><strong>Updates, manual installs and checksums</strong></summary>

Get the [latest release](https://github.com/realHKV/LinuxFileAccess/releases/latest). Close the app, then install the new package or replace the AppImage. Your folder list and username stay in place. If you installed a development build in `~/.local/bin`, check which copy starts with `command -v lantern-share`.

The release also contains native archives and `SHA256SUMS`. Archives require system Qt 6 and Qt SVG in addition to the sharing prerequisites. Extract your distribution’s archive and launch `bin/lantern-share`.

To check a download, save the matching release’s `SHA256SUMS` beside the file and run `sha256sum --check --ignore-missing SHA256SUMS`. Confirm your filename appears with an `OK` result.

</details>

## Connect a device

Connect both devices to the same trusted Wi-Fi or Ethernet network. Use a file explorer that supports SMB 2 or 3 with signing.

### On your Linux PC

1. Drag a folder into the window or click **Choose folder**. For a first test, use a folder containing a sample file and leave **Read only** selected.
2. Check the network and username. Click **Start sharing**, review the access request and select **Start LAN sharing**.
3. Approve the desktop prompt for Python 3. The helper starts a temporary Samba session. When **Sharing on** appears, note the **PC name** and use the eye button to reveal the access password.

### In your device’s file explorer

1. Open **LAN**, **Network** or **SMB**. Scan or refresh and select the PC name shown in Lantern Share. Some explorers show the PC’s address instead.
2. Choose **Registered user**. Enter the **Username** and **Access password** shown in Lantern Share. Leave the domain blank.
3. Open the shared folder and try the sample file. Click **Stop sharing** on the PC when you’re finished.

**No scan option?** Choose **Connect to server** and use the address from the app, for example `smb://192.168.1.42`. If the explorer asks for a port, enter `445`.

> [!IMPORTANT]
> Use a trusted network. SMB 2 transfers can be unencrypted. Everyone with the session login gets the same permissions, and **Read & write** allows permanent edits and deletions. Keep backups and never forward SMB ports to the internet.

## Troubleshooting

| Symptom | What to check |
| --- | --- |
| PC missing from the scan | Try the address directly. If it works, check your explorer’s discovery support and local network permissions. |
| Connection times out | Check the selected interface, guest Wi-Fi isolation, VPN and firewall. On UFW systems, review the temporary access option when starting a session. |
| Login rejected | Clear saved credentials after restarting. Use the current app password and an authenticated SMB 2 or 3 connection. |
| Port already in use | Some installers start a system Samba server. Check for existing shares on TCP 445 and NetBIOS services on UDP 137–138 before changing any services. |
| No authorization prompt | Check PolicyKit and your desktop authentication agent. Run Lantern Share as your regular user. |
| Folder rejected | Choose separate folders with unique, visible names. Select mounted drives separately and avoid folders containing other mounts. |
| Upload denied | Stop sharing, enable **Read & write** for the destination, check local write permissions and start again. |

See [Security and privacy](SECURITY.md) for details about the helper, network access and firewall cleanup.

## Contributing

You can help by testing a file explorer, improving a confusing setup step, or fixing a bug.

- **Report a problem.** [Search existing issues](https://github.com/realHKV/LinuxFileAccess/issues) first. Include the version, distribution, install method and steps to reproduce. For discovery problems, mention whether connecting by address worked.
- **Suggest a feature.** [Open a feature request](https://github.com/realHKV/LinuxFileAccess/issues/new/choose) and describe what you were trying to do and how the change would help.
- **Send a change.** Follow the [contribution guide](CONTRIBUTING.md) to build locally, choose the right tests and open a pull request. Documentation fixes are welcome.

For sensitive security reports, follow the [private reporting instructions](SECURITY.md#reporting). Keep passwords, personal paths and private files out of public issues.

## Build from source

Install the [build dependencies for your distribution](CONTRIBUTING.md#build-dependencies), then run the app from a checkout.

```sh
git clone https://github.com/realHKV/LinuxFileAccess.git
cd LinuxFileAccess
make -j2
make test
./build/lantern-share
```

See the [testing guide](CONTRIBUTING.md#test-your-change) for the isolated LAN test and [packaging notes](packaging/README.md) for distribution builds.

## License

No open-source license has been selected for Lantern Share.
