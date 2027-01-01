#!/bin/bash
# Run in the Debian 12 build container defined in .github/workflows/portable.yml.
set -euo pipefail
export LC_ALL=C
[[ $(uname -m) == x86_64 ]]
out="$PWD/build/portable"
mkdir -p "$out"
app=$(mktemp -d "$out/AppDir.XXXXXXXX")
make install PREFIX=/usr DESTDIR="$app"
strip "$app/usr/bin/lantern-share"
install -m755 packaging/appimage/AppRun "$app/"
install -m644 assets/lantern-share.{desktop,svg} "$app/"
install -m644 assets/icons/256.png "$app/lantern-share.png"
ln -s lantern-share.png "$app/.DirIcon"
printf '[Paths]\nPrefix=..\nPlugins=plugins\n' > "$app/usr/bin/qt.conf"

plugins=$(qmake6 -query QT_INSTALL_PLUGINS)
doc="$app/usr/share/doc"
mkdir -p "$app/usr/lib" "$doc/lantern-share"
cp README.md SECURITY.md "$doc/lantern-share/"
# Collect transitive dependencies from the actual program and selected plugins.
# Keep the dynamic loader and glibc matched to the target system.
objects=("$app/usr/bin/lantern-share")
for plugin in "$plugins"/platforms/libq{xcb,offscreen,wayland*}.so \
        "$plugins"/{wayland-*,xcbglintegrations,platforminputcontexts}/*.so \
        "$plugins"/imageformats/libqsvg.so "$plugins"/iconengines/libqsvgicon.so; do
    [[ -f "$plugin" ]] || continue
    install -Dm644 "$plugin" "$app/usr/plugins/${plugin#"$plugins"/}"
    objects+=("$plugin")
done
for backend in xcb offscreen wayland-generic; do
    test -e "$app/usr/plugins/platforms/libq$backend.so"
done
ldd "${objects[@]}" > "$out/ldd.txt"
if grep 'not found' "$out/ldd.txt"; then exit 1; fi
awk '$2 == "=>" && $3 ~ /^\// { print $1, $3 }' "$out/ldd.txt" | sort -u > "$out/libs.txt"
while read -r name path; do
    case "$name" in
        libc.so.*|libm.so.*|libdl.so.*|libpthread.so.*|librt.so.*|libresolv.so.*|libutil.so.*) continue ;;
    esac
    install -m644 "$path" "$app/usr/lib/$name"
    objects+=("$path")
done < "$out/libs.txt"
# OpenSSL is also loaded dynamically by Qt network backends.
for lib in libssl.so.3 libcrypto.so.3; do
    path=/usr/lib/x86_64-linux-gnu/$lib
    install -m644 "$path" "$app/usr/lib/$lib"
    objects+=("$path")
done

# Retain the Debian package notices, versions and corresponding source URLs.
python3 packaging/appimage/notices.py "$doc" "${objects[@]:1}"
cp -rL /usr/share/common-licenses "$app/usr/share/"
cp packaging/appimage/runtime.LICENSE "$doc/lantern-share/"
test -x build/runtime-x86_64
image="$out/Lantern-Share-x86_64.AppImage"
runtime_size=$(stat -c %s build/runtime-x86_64)
mksquashfs "$app" "$image" -noappend -offset "$runtime_size" -comp zstd -Xcompression-level 15 \
    -all-root -no-progress -processors 2
dd if=build/runtime-x86_64 of="$image" conv=notrunc status=none
chmod +x "$image"
"$image" --appimage-version
