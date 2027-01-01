"""Run only inside tests/smb-netns.sh. Never listen on a host LAN."""

import json
import os
from pathlib import Path
import pwd
import select
import shutil
import socket
import subprocess
import time

if (
    os.getuid() != 0
    or set(dict(socket.if_nameindex()).values()) != {"lo", "lan0"}
    or Path("/proc/self/uid_map").read_text().split()[1] == "0"
    or not Path("/run/netns/phone").exists()
):
    raise RuntimeError("Only run this test in an isolated unprivileged network namespace")

phone = ["ip", "netns", "exec", "phone"]
address = "192.168.77.2"
password = "temporary-local-only"
user = pwd.getpwuid(1000)
photos = Path("/tmp/Family Photos")
incoming = Path("/tmp/Incoming")
for path in (photos, incoming):
    path.mkdir()
    os.chown(path, user.pw_uid, user.pw_gid)
(photos / "sunset").write_text("lantern")
(photos / ".private").write_text("hidden")
(photos / "link").symlink_to("/etc/passwd")
data = {
    "interface": "lan0",
    "name": "LANTERN-2",
    "username": "phone",
    "password": password,
    "address": address + "/24",
    "folders": [
        {"path": str(photos), "write": False},
        {"path": str(incoming), "write": True},
    ],
}
script = Path("src/smb_session.py").read_text()


def client(*args, login="phone", secret=password, ok=True):
    proc = subprocess.run(
        [*phone, "smbclient", "-s", "/dev/null", "-U", login, *args],
        env=dict(os.environ, PASSWD=secret), text=True, capture_output=True, timeout=15,
    )
    assert (proc.returncode == 0) == ok, (args, proc.stdout, proc.stderr)
    return proc.stdout


def start():
    proc = subprocess.Popen(
        ["/usr/bin/python3", "-I", "-S", "-c", script],
        stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True,
        env=dict(os.environ, PKEXEC_UID=str(user.pw_uid)),
    )
    proc.stdin.write(json.dumps(data) + "\n")
    proc.stdin.flush()
    assert select.select([proc.stdout], [], [], 20)[0]
    return proc


iptables = shutil.which("iptables")
if iptables and subprocess.run([iptables, "-N", "ufw-user-input"]).returncode == 0:
    subprocess.run([iptables, "-A", "INPUT", "-i", "lan0", "-j", "ufw-user-input"], check=True)
    subprocess.run([iptables, "-A", "INPUT", "-i", "lan0", "-j", "DROP"], check=True)
    data["firewall"] = True


def check_rules(count):
    if data.get("firewall"):
        lines = subprocess.check_output([iptables, "-S", "ufw-user-input"], text=True)
        assert lines.count("LanternShare-") == count, lines
        if count:
            assert lines.count("192.168.77.0/24") == count and lines.count("lan0") == count
        print("Temporary firewall rules:", count, flush=True)


def verify_discovery():
    for _ in range(8):
        nb = subprocess.run(
            [*phone, "nmblookup", "-s", "/dev/null", "-A", address],
            text=True, capture_output=True, timeout=8,
        )
        if "LANTERN-2" in nb.stdout and "<20>" in nb.stdout:
            break
        time.sleep(1)
    print(nb.stdout)
    assert "LANTERN-2" in nb.stdout and "<20>" in nb.stdout
    scan = subprocess.run(
        [*phone, "nmblookup", "-s", "/dev/null", "-B", "192.168.77.255", "*"],
        capture_output=True, text=True, timeout=12,
    )
    print("LAN broadcast", scan.stdout, scan.stderr, flush=True)
    assert address in scan.stdout


def check_stopped(proc):
    proc.stdin.close()
    assert proc.wait(12) == 0, proc.stdout.read()
    check_rules(0)
    assert not Path("/run/samba").exists()
    with socket.socket() as probe:
        assert probe.connect_ex((address, 445)) != 0


proc = start()
try:
    result = proc.stdout.readline().strip()
    assert result == "READY", result
    check_rules(4)
    listing = client("-L", address, "-g")
    print(listing, flush=True)
    assert "Disk|Family Photos|" in listing and "Disk|Incoming|" in listing
    assert listing.count("Disk|") == 2
    client("-L", address, secret="bad", ok=False)
    client("-L", address, login="invalid", ok=False)
    client("-L", address, login=user.pw_name, ok=False)
    root = "//" + address + "/"
    client("--option=client max protocol=SMB2_10", root + "Family Photos", "-c", "ls")
    files = client(root + "Family Photos", "-c", "ls")
    assert "sunset" in files and ".private" not in files
    client(root + "Family Photos", "-c", "get sunset /tmp/copy")
    assert Path("/tmp/copy").read_text() == "lantern"
    client(root + "Family Photos", "-c", "get link /tmp/blocked", ok=False)
    client(root + "Family Photos", "-c", "put /tmp/copy upload", ok=False)
    client(root + "Incoming", "-c", "put /tmp/copy upload")
    assert (incoming / "upload").read_text() == "lantern"
    client(root + "Incoming", "-c", "del upload")
    assert not (incoming / "upload").exists()
    verify_discovery()
    second = start()
    assert "445" in second.stdout.readline()
    assert second.wait(5) != 0
finally:
    check_stopped(proc)

# Reusing the desktop username as an alias must still require the new password.
data.update(username=user.pw_name, password="fresh-session-password")
proc = start()
try:
    result = proc.stdout.readline().strip()
    assert result == "READY", result
    client("-L", address, login=user.pw_name, ok=False)
    client("-L", address, login=user.pw_name, secret=data["password"])
finally:
    check_stopped(proc)
# A nonrecursive bind would reveal the covered file. Refuse the whole share.
nested = photos / "Mounted drive"
nested.mkdir()
(nested / "covered.txt").write_text("private")
subprocess.run(["mount", "-t", "tmpfs", "tmpfs", str(nested)], check=True)
try:
    proc = start()
    assert "mount point" in proc.stdout.readline()
    assert proc.wait(5) != 0
    check_rules(0)
finally:
    subprocess.run(["umount", str(nested)], check=True)
print("Isolated SMB and NetBIOS tests passed")
