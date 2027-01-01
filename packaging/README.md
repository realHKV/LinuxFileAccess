# Packaging Lantern Share

The [portable packages workflow](../.github/workflows/portable.yml) builds an x86-64 AppImage from the current checkout and an Arch package from a checksum-pinned source release. It can also be started manually in GitHub Actions. It produces build artifacts without publishing them.

## System requirements and native packages

The Arch recipe and the [Debian, Ubuntu and Fedora packaging script](native.sh) declare the runtime requirements, including Samba, Python 3 and PolicyKit. The build jobs install the packages inside their distribution containers and check the helper programs. The AppImage and raw archives require the host to provide these tools. See the [install guide](../README.md#install).

## Testing

Run `make test` for the offscreen UI, first-run dependency checks and helper input validation. Use `make screenshots` for the sample light and dark views.

Run `make test-smb` as an ordinary Linux user with subordinate UID and GID ranges, user namespaces, iproute2, util-linux, Samba, smbclient and nmblookup. The fixture expects a local account with UID 1000. It creates two isolated virtual network endpoints, private mounts and disposable sample files. When iptables is available it also verifies firewall cleanup in the isolated network. The desktop authorization prompt and actual device discovery require separate checks.

## AppImage

Build in a clean Debian 12 container with the dependencies listed in the workflow. Run the build and test steps, fetch the pinned runtime, verify its checksum, then run `bash packaging/appimage/build.sh`. The output is `build/portable/Lantern-Share-x86_64.AppImage`.

The image keeps the host's glibc and loader. It includes Qt 6, graphics plugins and shared libraries from Debian. It uses the [AppImage type 2 runtime](https://github.com/AppImage/type2-runtime/tree/20251108). The runtime includes FUSE support. On systems that prevent mounting, use [extract and run](https://docs.appimage.org/user-guide/troubleshooting/fuse.html#extract-and-run-type-2-appimages).

To inspect or replace the libraries, run `./Lantern-Share-x86_64.AppImage --appimage-extract`. The resulting directory contains

- `AppRun`, which starts the unpacked copy
- `usr/lib` and `usr/plugins`, containing the dynamically loaded libraries and Qt plugins
- `usr/share/doc/lantern-share/libraries.tsv`, listing the included packages, exact source versions and links to the Debian source archives
- `usr/share/doc/<package>/copyright`, the third-party copyright and license notices
- `usr/share/common-licenses`, containing the referenced license texts

For a release, verify both clean-container jobs, test a normal FUSE launch on a desktop, and attach the AppImage and checksum to the matching GitHub release. Rebuild for dependency security updates. Existing AppImage copies keep their bundled libraries until replaced.

## Arch

The [PKGBUILD](arch/PKGBUILD) builds from a versioned upstream archive and tests the app before packaging. Run `makepkg -si` as an ordinary user in a clean copy of the directory containing the recipe, with Arch's base-devel installed. The workflow uses an unprivileged build account and tests installation in a disposable container.

For a new upstream release, update `pkgver`, reset `pkgrel` to 1 and verify the SHA-256 of the new tag archive before replacing the checksum. For packaging-only changes, increment `pkgrel`. Re-run the workflow before attaching the new package and checksum to the release.

Neither format registers a persistent updater. The [GitHub releases page](https://github.com/realHKV/LinuxFileAccess/releases) is the update channel.

## Publishing a release

Tag the tested application commit first. Update the Arch recipe to point to the new tag and add release notes in `packaging/notes/v<VERSION>.md` on main. Wait for both Linux and Portable packages to pass on that same commit. Run **Publish tested release** manually from Actions on main. It checks the version and tagged source against the build, downloads only the successful main push artifacts, generates SHA-256 checksums and creates a new GitHub release. It never replaces an existing release.
