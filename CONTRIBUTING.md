# Contributing to Lantern Share

Lantern Share helps people share selected Linux folders on a trusted LAN. A useful contribution can be as small as correcting a package name, explaining a confusing prompt or confirming how a file explorer discovers the PC.

## Report a bug or suggest a feature

[Search the issue tracker](https://github.com/realHKV/LinuxFileAccess/issues) for the same behavior. If you find a match, add any new information there. Otherwise, [choose an issue template](https://github.com/realHKV/LinuxFileAccess/issues/new/choose).

For a connection problem, include the last step that worked. For example, “The PC appears in the scan and accepts the login, but opening a read-only folder returns Access denied.” This helps distinguish discovery, authentication and file permission problems.

For a feature idea, describe the task you want to complete and the current workaround. If a change affects administrator access, network exposure or folder permissions, explain what the user should see before approving it.

**Protect your privacy.** Reproduce problems with disposable files. Redact passwords, personal paths, device names, network addresses and identifying details from screenshots and logs. Follow [private reporting instructions](SECURITY.md#reporting) for potential security vulnerabilities.

## Make a change

For a documentation correction, you can edit the file on GitHub and propose a pull request directly. Preview the Markdown and check the affected links. For code changes, fork the repository on GitHub and clone your fork. Replace `YOUR-USERNAME` below with your GitHub username.

```sh
git clone https://github.com/YOUR-USERNAME/LinuxFileAccess.git
cd LinuxFileAccess
git remote add upstream https://github.com/realHKV/LinuxFileAccess.git
git switch -c fix/folder-permissions
```

Choose a branch name that describes your change. For a large redesign or a new dependency, consider opening an issue first so the approach can be discussed before you invest time in it.

### Build dependencies

Use a C++20 compiler, GNU Make, pkg-config, Python 3 and Qt 6.4 or later with Widgets, Network, DBus and SVG. Run the command for your distribution.

**CachyOS / Arch**

```sh
sudo pacman -S --needed git gcc make pkgconf python qt6-base qt6-svg
```

**Debian / Ubuntu**

```sh
sudo apt install git g++ make pkg-config python3 qt6-base-dev qt6-svg-dev
```

**Fedora**

```sh
sudo dnf install git gcc-c++ make pkgconf-pkg-config python3 qt6-qtbase-devel qt6-qtsvg-devel
```

To use the sharing window, also install the [runtime prerequisites](README.md#appimage) and use a desktop authentication agent. For a local build, run the following in the repository root.

```sh
make -j2
make test
./build/lantern-share
```

Run the app as your regular user. Launching directly from `build/` leaves the installed executable alone. The development build uses the same user settings, so check the selected folders before starting a session.

### Where to look

| Area | Files |
| --- | --- |
| Window, folder list, setup and prompts | [src/window.cpp](src/window.cpp) |
| Network selection and folder checks | [src/share.cpp](src/share.cpp) |
| Session lifetime and discovery | [src/smb.cpp](src/smb.cpp) |
| Privileged Samba helper and temporary firewall rules | [src/smb_session.py](src/smb_session.py) |
| UI, input validation and LAN tests | [tests/](tests/) |
| Icons and desktop integration | [assets/](assets/) |
| Packages and release checks | [packaging/](packaging/README.md) and [workflows](.github/workflows/) |

Follow the surrounding style and the repository’s [C++ formatting rules](.clang-format). Keep the window unprivileged, pass credentials through the existing private pipe and preserve read-only defaults. Review [Security and privacy](SECURITY.md) before changing the sharing helper.

## Test your change

Choose checks that exercise the behavior you changed. In the pull request, list what passed and what you couldn’t test.

| Change | Suggested checks |
| --- | --- |
| Documentation | Preview the rendered page, follow the links and compare labels with the current UI. |
| UI or validation | Run `make test`. It covers the offscreen Qt window, setup checks and helper input validation. Add a regression test for a bug fix. |
| Visible UI change | Check light and dark themes. Use `make screenshots` to regenerate the sample images if needed. Review the resulting changes in `docs/`. |
| Sharing, discovery or firewall | Run `make test` and the isolated LAN test below. Describe any real-device testing separately. |
| Installation or packaging | Stage the install with `make install PREFIX=/usr DESTDIR="$PWD/build/stage"` and inspect the executable, desktop entry and icons. See the [packaging guide](packaging/README.md). |

### Isolated LAN test

Run `make test-smb` as an ordinary user. The test needs user namespaces, subordinate UID and GID ranges, a local account with UID 1000, iproute2, util-linux, Samba, `smbclient` and `nmblookup`. It uses two virtual network endpoints and disposable files. When iptables is available, it also checks temporary rule cleanup in the isolated network.

If your environment lacks these prerequisites, mention that in the pull request. The isolated test does not exercise the desktop authentication prompt or your device’s file explorer.

### Optional device test

1. On a trusted LAN, select a disposable folder containing a sample file. Keep **Read only** enabled.
2. Start sharing. Scan for the PC, sign in, open the file and confirm that an upload is denied.
3. Stop sharing. Use a separate disposable folder with **Read & write** enabled and confirm that an upload succeeds.
4. Stop sharing again. Refresh the explorer and try a new connection to confirm access has ended. Cached names may remain visible.

## Open a pull request

Review `git status` and `git diff`. Stage only the files you intended to change, then run `git diff --cached --check`. Commit and push your branch.

```sh
git commit -m "Describe the change and why it helps"
git push -u origin HEAD
```

[Open a pull request](https://github.com/realHKV/LinuxFileAccess/compare) targeting `realHKV/LinuxFileAccess` on `main`. Explain the previous behavior and the result, link any related issue, and include relevant test results. Use sample data for screenshots. Check the automated build results and follow up on review comments.

The project has not selected an open-source license. See the [license note](README.md#license).
