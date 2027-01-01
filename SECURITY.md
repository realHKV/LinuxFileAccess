# Security notes

Lantern Share is a preview for trusted devices on a private LAN. It has not undergone an independent security audit. Keep Linux, Qt, OpenSSL and libssh updated.

## Access model

- The app runs as the local desktop user. Never run it as root. It starts listening only after **Start sharing** and accepts private IPv4 peers on the selected subnet. A private address alone does not establish trust.
- Sessions use a shared password over SSH. The default username is `share`. You can change it while sharing is stopped. There is no per-device identity. Keep the generated password or use a strong, unique replacement. The app limits concurrent connections and password attempts per connection. It does not implement persistent lockouts.
- The server permits an SFTP subsystem. It does not provide shell access, command execution or TCP forwarding. Transfers are encrypted in transit. Files on disk retain the protection of the local filesystem.
- Check the SHA-256 fingerprint in **Connection help**. The Ed25519 host key lives in the app data directory, normally `~/.local/share/lantern-share/host_ed25519`. Protect it like any other private key. Deleting it changes the server identity at next start.
- Folder paths, the port, the username and a record of approved UFW rules are stored in Qt settings. Passwords and write permissions are not saved by the app.

## Optional firewall access

On UFW systems the GUI stays unprivileged. Changes require desktop authorization via PolicyKit. Rules are restricted to the selected private subnet, interface, destination IPv4 address and TCP port. Skipping the prompt leaves UFW unchanged.

**Temporary access** is the default. The system prompt identifies a shell. A fixed script runs iptables with separate arguments to append one uniquely marked rule to the live UFW user input chain. It waits on a pipe held by the app. When the pipe closes, the script removes the same rule. It never executes input received over the pipe. No temporary rule is written to UFW's configuration. A firewall reload can end access early. If the privileged helper itself is killed or fails during cleanup, check your firewall settings.

**Keep firewall access after closing** explicitly invokes the system UFW tool to save a rule. A saved rule can apply on other networks with the same addressing. It may also allow another service that later binds that port. Remove it with **Firewall** while the same interface, address and port are selected, or use your system firewall settings.

## Folder boundaries

The virtual root lists the selected folders by name. The server opens each root once per sharing session. It resolves relative lookups with Linux [openat2](https://man7.org/linux/man-pages/man2/openat2.2.html) using `RESOLVE_BENEATH`, `RESOLVE_NO_SYMLINKS` and `RESOLVE_NO_XDEV`. It rejects hidden path components and parent traversal. The implementation uses the [libssh server API](https://api.libssh.org/stable/group__libssh__server.html) with its own file handlers.

Use dedicated, trusted data folders. Avoid system, configuration, application and executable directories. Do not share folders controlled by untrusted local users. Open handles can stay valid if files are moved locally. Moving a directory can also move hidden contents. Stop sharing before reorganizing folders, changing mounts or switching networks.

Write access permits permanent changes under your account. Uploads are written directly and can be partial if interrupted. There is no quota, recycle bin, backup or malware scanning. Avoid opening untrusted files.

## Reporting

Report sensitive problems privately to the [repository owner](https://github.com/realHKV). Avoid posting passwords, private keys, personal paths or sensitive reproduction details in public issues.
