# Security and privacy

Use Lantern Share on trusted private networks with devices you trust. This early release has not had an independent security audit. Keep Samba, Python, PolicyKit and Qt up to date.

## Who can connect

- The app lists private IPv4 interfaces. The session binds SMB file access to the chosen address on TCP 445 and limits clients to its subnet. A private address alone does not establish trust.
- Nearby devices may see the computer name and service before login. Discovery uses NetBIOS on UDP 137 and 138 and, where available, an IPv4 Avahi announcement on the selected interface.
- The server requires SMB 2 or 3, signing and a username and password. Guest access and SMB 1 are disabled. Encryption is requested where supported. **Transfers may be unencrypted.** Avoid untrusted networks and never forward SMB ports to the internet.
- All connected devices use the same credentials and permissions. The app remembers folder paths and username. A new launch generates a fresh password, resets folders to read-only and starts with sharing off. Stop sharing before changing access or switching networks.

## Why the desktop asks for authorization

Run the window as your ordinary user. Starting a session asks PolicyKit to run the embedded [Python helper](src/smb_session.py). It needs administrator access for the standard LAN ports, private mounts, Samba services and any approved firewall changes.

The app sends credentials and selected folders over a pipe. The helper opens folders with the signed-in user’s permissions, then binds them in a private mount namespace. It creates a temporary, memory-backed configuration and login database. The username maps to the local account for filesystem access. The system Samba configuration and account database are left unchanged.

The app launches its own `smbd` and `nmbd`. Stopping sharing, closing the window or losing the selected interface ends the session. A client may continue to display cached names or local copies of files.

## Firewall

The optional UFW checkbox adds four tagged rules to the active IPv4 input chain using iptables. They cover TCP 445 to the selected address and UDP 137–138 to that address and the two broadcast destinations. The rules match the selected interface and source subnet. The dialog shows the scope before approval.

Normal shutdown removes these temporary rules. Existing rules can allow broader access. A firewall reload may end access early. If the privileged helper is forcibly killed or fails during cleanup, check for leftover processes and rules. Rules saved by earlier releases are managed separately in your firewall settings.

## Folder boundaries

Choose dedicated data folders. Avoid application directories, confidential data and directories controlled by untrusted users. The helper rejects nested mounts, and Samba blocks symbolic links and dot-prefixed entries. Files with multiple hard links may still be accessible. Changes to those files affect their other links. Stop sharing before reorganizing folders or mounts.

**Read & write** permits uploads, edits and permanent deletion under your account. Transfers can be partial if interrupted. Lantern Share does not provide a recycle bin, quota, backup or malware scanner.

## Reporting

Report sensitive problems privately to the [repository owner](https://github.com/realHKV). Keep passwords, personal paths and private files out of public issues.
