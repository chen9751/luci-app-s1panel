#!/bin/sh
set -eu
export TAR=tar
export SOURCE_DATE_EPOCH=1767225600
export TAR_OPTIONS="--owner=0 --group=0"
dist="$PWD/build/ipk"
mkdir -p "$dist"
pkg=$(mktemp -d)
back=$pkg/s1panel
app=$pkg/luci-app-s1panel
mkdir -p "$back/CONTROL" "$app/CONTROL"
control() {
    cat > "$pkg/$1/CONTROL/control" <<EOF
Package: $1
Version: 0.1.0-2
Architecture: $2
Depends: $3
Section: $4
Priority: optional
Maintainer: chen9751
Source: https://github.com/chen9751/luci-app-s1panel
License: GPL-3.0-only
Installed-Size: 0
Description: $5
EOF
}
control s1panel x86_64 'libc, libgcc1, libusb-1.0-0, libjson-c5, curl, ca-bundle' utils 'S1 USB weather display for OpenWrt'
control luci-app-s1panel all 's1panel, luci-base, rpcd-mod-file' luci 'LuCI settings for the S1 weather display'
install -Dm755 build/s1panel "$back/usr/sbin/s1panel"
install -Dm755 s1panel/files/s1panel.init "$back/etc/init.d/s1panel"
install -Dm644 s1panel/files/s1panel.config "$back/etc/config/s1panel"
echo /etc/config/s1panel > "$back/CONTROL/conffiles"
install -Dm644 ../LICENSES/GPL-3.0.txt "$back/usr/share/s1panel/GPL-3.0.txt"
install -m644 assets/*txt s1panel/files/NOTICE "$back/usr/share/s1panel/"
cp -R luci-app-s1panel/root/. "$app/"
cat > "$back/CONTROL/postinst" <<'EOF'
#!/bin/sh
[ -z "$IPKG_INSTROOT" ] || exit 0
/etc/init.d/s1panel enable
/etc/init.d/s1panel restart
EOF
cat > "$back/CONTROL/prerm" <<'EOF'
#!/bin/sh
[ -z "$IPKG_INSTROOT" ] || exit 0
/etc/init.d/s1panel stop
/etc/init.d/s1panel disable
exit 0
EOF
cat > "$app/CONTROL/postinst" <<'EOF'
#!/bin/sh
[ -z "$IPKG_INSTROOT" ] || exit 0
rm -f /tmp/luci-indexcache /tmp/luci-indexcache.*
/etc/init.d/rpcd reload
exit 0
EOF
cp "$app/CONTROL/postinst" "$app/CONTROL/postrm"
chmod 755 "$back"/CONTROL/p* "$app"/CONTROL/p*
for dir in "$back" "$app"; do
    sh "$IPKG_BUILD" "$dir" "$dist"
done
cd "$dist"
for f in *.ipk; do
    tar -xOzf "$f" ./control.tar.gz | tar -xOzf - ./control
    tar -xOzf "$f" ./data.tar.gz | tar -tvzf -
done
sha256sum *.ipk > SHA256SUMS
sha256sum -c SHA256SUMS
