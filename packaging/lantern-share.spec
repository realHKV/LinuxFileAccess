Name:           lantern-share
Version:        %{appver}
Release:        1
Summary:        Share selected Linux folders on the local network
License:        LicenseRef-Unknown
URL:            https://github.com/realHKV/LinuxFileAccess
Requires:       samba, samba-common-tools, python3, polkit, qt6-qtbase-gui, qt6-qtsvg
Suggests:       avahi

%description
A native Qt desktop app for temporary, password-protected SMB shares.

%install
mkdir -p %{buildroot}
cp -a %{stagedir}/usr %{buildroot}/

%files
%{_bindir}/lantern-share
%{_datadir}/applications/lantern-share.desktop
%{_datadir}/icons/hicolor/scalable/apps/lantern-share.svg
%{_datadir}/icons/hicolor/*/apps/lantern-share.png
%{_docdir}/lantern-share
