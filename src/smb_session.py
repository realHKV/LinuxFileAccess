"""Lantern Share's short-lived Samba supervisor. Run with isolated system Python.

The GUI passes one JSON message on stdin, followed by EOF when sharing stops.
No credentials in argv, environment, settings or persistent Samba databases.
"""
from contextlib import ExitStack
import ctypes
import fcntl
import ipaddress
import json
import os
from pathlib import Path
import pwd
import re
import select
import signal
import socket
import subprocess
import sys
import time
import uuid

libc = ctypes.CDLL(None, use_errno=True)
MS_PRIVATE, MS_REC, MS_BIND = 1 << 18, 16384, 4096
MS_REMOUNT, MS_RDONLY, MS_NOSUID, MS_NODEV, MS_NOEXEC = 32, 1, 2, 4, 8


def check(result):
    if result < 0:
        code = ctypes.get_errno()
        raise OSError(code, os.strerror(code))


def program(name):
    for prefix in ("/usr/sbin", "/usr/bin"):
        path = os.path.join(prefix, name)
        if os.access(path, os.X_OK):
            return path
    raise ValueError(f"Install Samba to use LAN sharing. Missing {name}.")


def validate(data):
    address = ipaddress.IPv4Interface(data["address"])
    if not any(address.network.subnet_of(ipaddress.ip_network(block)) for block in
               ("10.0.0.0/8", "172.16.0.0/12", "192.168.0.0/16")):
        raise ValueError("Select a private IPv4 network.")
    iface = data["interface"]
    if not re.fullmatch(r"[a-zA-Z0-9][a-zA-Z0-9_.-]{0,14}", iface):
        raise ValueError("Invalid interface.")
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as sock:
        request = iface.encode().ljust(40, b"\0")
        ip = fcntl.ioctl(sock, 0x8915, request)[20:24]  # SIOCGIFADDR
        mask = fcntl.ioctl(sock, 0x891b, request)[20:24]  # SIOCGIFNETMASK
    if ip != address.ip.packed or mask != address.netmask.packed:
        raise ValueError("The selected network changed. Choose it again.")
    if not re.fullmatch(r"LANTERN-[0-9]{1,3}", data["name"]):
        raise ValueError("Invalid LAN name.")
    if (not re.fullmatch(r"[a-zA-Z0-9_.-]{1,32}", data["username"]) or
            data["username"].lower() in ("root", "guest", "nobody")):
        raise ValueError("Invalid username.")
    password = data["password"]
    if not 10 <= len(password) <= 128 or any(c in password for c in "\0\n\r"):
        raise ValueError("Use a single-line password with 10–128 characters.")
    if not data["folders"]:
        raise ValueError("Choose a folder first.")
    names = {"global", "homes", "printers", "ipc$", "admin$", "print$"}
    for item in data["folders"]:
        path = Path(item["path"])
        name = path.name
        if (not path.is_absolute() or path == Path("/") or ".." in path.parts or
                path.parts[1] in {"proc", "sys", "dev", "boot", "etc"} or path == Path("/home")):
            raise ValueError("Select a data folder outside system directories.")
        if (not name or name.startswith(".") or name != name.strip() or
                not name.isprintable() or len(name.encode()) > 80 or name.endswith(("$", ".")) or
                any(c in name for c in r'[]%/:*?"<>|\\+=;,') or name.casefold() in names):
            raise ValueError(f"Choose a different folder name for SMB. Unsupported or duplicate name: {name}")
        names.add(name.casefold())
        if type(item["write"]) is not bool:
            raise ValueError("Invalid folder permissions.")
    return address


def pin_folder(path, user):
    if path == user.pw_dir or user.pw_dir.startswith(path + "/"):
        raise ValueError("Choose a specific data folder, not your home directory.")
    # Resolve with the signed-in user's access, never with admin file access.
    os.setegid(user.pw_gid)
    os.seteuid(user.pw_uid)
    try:
        fd = os.open(path, os.O_DIRECTORY | os.O_NOFOLLOW | os.O_RDONLY)
        if os.readlink(f"/proc/self/fd/{fd}") != path:
            os.close(fd)
            raise ValueError("A selected directory changed. Please select it again.")
        return fd
    finally:
        os.seteuid(0)
        os.setegid(0)


def reject_submounts(folders):
    # A nonrecursive bind would expose files normally covered by a mount.
    # Check after making the namespace private so host mount changes cannot
    # race this decision. mountinfo escapes whitespace and backslashes.
    roots = tuple(os.fsencode(item["path"]) + b"/" for item in folders)
    with open("/proc/self/mountinfo", "rb") as mounts:
        for line in mounts:
            target = re.sub(
                rb"\\([0-7]{3})", lambda match: bytes([int(match[1], 8)]), line.split()[4]
            )
            if target.startswith(roots):
                raise ValueError("A selected folder contains a mount point. Choose separate subfolders.")


def bind_folder(item, dest):
    dest.mkdir()
    fd = item.pop("fd")
    try:
        # Non-recursive bind excludes nested mounts. Only numeric directories
        # enter the configuration. User paths are never interpreted by Samba.
        check(libc.mount(f"/proc/self/fd/{fd}".encode(), bytes(dest), None, MS_BIND, None))
        flags = MS_BIND | MS_REMOUNT | MS_NODEV | MS_NOSUID | MS_NOEXEC
        if not item["write"]:
            flags |= MS_RDONLY
        check(libc.mount(None, bytes(dest), None, flags, None))
    finally:
        os.close(fd)


def configure(base, data, address, user):
    for sub in ("private", "lock", "state", "cache", "pid", "rpc", "logs", "winbind"):
        (base / sub).mkdir(mode=0o700)
    alias = data["username"]
    account = user.pw_name
    if not re.fullmatch(r"[A-Za-z0-9_.][A-Za-z0-9_.-]*", account) or user.pw_uid == 0 or account == "nobody":
        raise ValueError("LAN sharing requires a regular desktop account.")
    mapping = base / "private" / "users"
    mapping.write_text(f"!{account} = {alias}\n!nobody = {account}\n")
    config = base / "private" / "smb.conf"
    settings = f"""[global]
    server role = standalone server
    security = user
    workgroup = WORKGROUP
    server string = Lantern Share
    netbios name = {data['name']}
    interfaces = {address}
    bind interfaces only = yes
    hosts allow = {address.network}
    hosts deny = ALL
    smb ports = 445
    server min protocol = SMB2_02
    server signing = mandatory
    server smb encrypt = desired
    smb3 unix extensions = no
    map to guest = Never
    guest ok = no
    restrict anonymous = 2
    username map = {mapping}
    passdb backend = tdbsam:{base}/private/passdb.tdb
    private dir = {base}/private
    pid directory = {base}/pid
    lock directory = {base}/lock
    state directory = {base}/state
    cache directory = {base}/cache
    ncalrpc dir = {base}/rpc
    winbindd socket directory = {base}/winbind
    logging = file
    log file = {base}/logs/server.log
    max log size = 128
    usershare max shares = 0
    load printers = no
    printing = bsd
    printcap name = /dev/null
    disable spoolss = yes
    multicast dns register = no
    local master = no
    domain master = no
    preferred master = no
    dns proxy = no
    allow insecure wide links = no
    wide links = no
    follow symlinks = no
    veto files = /.*/
    nt acl support = no
    store dos attributes = no
    map archive = no
    map system = no
    map hidden = no
    create mask = 0600
    directory mask = 0700
"""
    for index, item in enumerate(data["folders"]):
        dest = base / str(index)
        bind_folder(item, dest)
        settings += f"""
[{Path(item['path']).name}]
    path = {dest}
    valid users = {account}
    browseable = yes
    read only = {'no' if item['write'] else 'yes'}
"""
    config.write_text(settings, encoding="utf8")
    password = data.pop("password").encode("utf8")
    result = subprocess.run([program("smbpasswd"), "-c", str(config), "-s", "-a", account],
                            input=(password + b"\n") * 2, capture_output=True, timeout=10)
    if result.returncode:
        raise ValueError("Samba couldn't create its session login. " + result.stderr.decode(errors="replace")[-350:])
    return config


def stop_children(children):
    # smbd can start detached RPC processes. As a child subreaper we also
    # receive those children, so we can reap this session without pidfiles.
    for child in children:
        if child.poll() is None:
            child.terminate()
    own = Path(f"/proc/self/task/{os.getpid()}/children")
    for attempt in range(60):
        while True:
            try:
                if not os.waitpid(-1, os.WNOHANG)[0]:
                    break
            except ChildProcessError:
                return
        if attempt >= 10:
            for child in own.read_text().split():
                try:
                    os.kill(int(child), signal.SIGTERM if attempt < 40 else signal.SIGKILL)
                except ProcessLookupError:
                    pass
        time.sleep(0.05)


def serve(base, config, address):
    children = []
    try:
        for name in ("smbd", "nmbd"):
            children.append(subprocess.Popen(
                [program(name), "--foreground", "--no-process-group", "-l", str(base / "logs"), "--configfile", str(config)],
                stdin=subprocess.PIPE, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                start_new_session=True))
        for _ in range(100):
            if any(child.poll() is not None for child in children):
                raise ValueError("Samba or NetBIOS discovery exited. Check ports 445, 137 and 138.")
            try:
                with socket.create_connection((str(address.ip), 445), timeout=.2):
                    break
            except OSError:
                time.sleep(.1)
        else:
            raise ValueError("Samba could not start listening on this network.")
        print("READY", flush=True)
        while not select.select([sys.stdin], [], [], .4)[0]:
            if any(child.poll() is not None for child in children):
                raise ValueError("Samba stopped unexpectedly. Check the network and restart sharing.")
    finally:
        stop_children(children)


def firewall(stack, data, address):
    # Never change UFW's on-disk configuration. Remove only our unique rules.
    tool = program("iptables")
    tag = "LanternShare-" + uuid.uuid4().hex
    def change(action, args):
        subprocess.run([tool, "-w", "3", action, "ufw-user-input", *args],
                       timeout=5, capture_output=True, check=True)

    for protocol, dest, ports in [
        ("tcp", address.ip, ["--dport", "445"]),
        ("udp", address.ip, ["-m", "multiport", "--dports", "137,138"]),
        ("udp", address.network.broadcast_address, ["-m", "multiport", "--dports", "137,138"]),
        ("udp", "255.255.255.255", ["-m", "multiport", "--dports", "137,138"]),
    ]:
        args = ["-i", data["interface"], "-s", str(address.network), "-d", str(dest),
                "-p", protocol, *ports, "-m", "comment", "--comment", tag, "-j", "ACCEPT"]
        try:
            change("-A", args)
        except subprocess.SubprocessError:
            raise ValueError("Couldn't add temporary rules to UFW. Check UFW or skip the firewall option.")
        stack.callback(change, "-D", args)


def main():
    os.umask(0o077)
    os.chdir("/")
    user = pwd.getpwuid(int(os.environ["PKEXEC_UID"]))
    os.environ.clear()
    os.environ.update(PATH="/usr/sbin:/usr/bin:/sbin:/bin", LC_ALL="C.UTF-8", HOME="/")
    data = json.loads(sys.stdin.buffer.readline(1024 * 1024))
    address = validate(data)
    os.initgroups(user.pw_name, user.pw_gid)
    with socket.socket() as probe:
        probe.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        try:
            probe.bind((str(address.ip), 445))
            probe.listen()
        except OSError:
            raise ValueError("SMB port 445 is unavailable. Another service may already be using it.")
    for port in (137, 138):
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as probe:
            try:
                probe.bind(("", port))
            except OSError:
                raise ValueError(f"UDP {port} is already in use. Check for another NetBIOS service.")
    check(libc.prctl(36, 1, 0, 0, 0))  # PR_SET_CHILD_SUBREAPER
    check(libc.unshare(0x00020000))  # CLONE_NEWNS
    check(libc.mount(None, b"/", None, MS_PRIVATE | MS_REC, None))
    reject_submounts(data["folders"])
    for item in data["folders"]:
        item["fd"] = pin_folder(item["path"], user)
    # Samba also uses compiled-in sockets under /run/samba. Hide host
    # runtime state in this mount namespace. All state vanishes on exit.
    check(libc.mount(b"tmpfs", b"/run", b"tmpfs", MS_NOSUID | MS_NODEV | MS_NOEXEC,
                     b"size=64m,mode=0755"))
    base = Path("/run/samba")
    base.mkdir()
    base.chmod(0o711)
    config = configure(base, data, address, user)
    if select.select([sys.stdin], [], [], 0)[0]:
        return
    with ExitStack() as stack:
        if data.get("firewall") is True:
            firewall(stack, data, address)
        serve(base, config, address)


def shutdown(*_):
    raise SystemExit(0)


if __name__ == "__main__":
    for sig in (signal.SIGTERM, signal.SIGHUP, signal.SIGINT):
        signal.signal(sig, shutdown)
    try:
        main()
    except (OSError, ValueError, KeyError, subprocess.SubprocessError) as error:
        print("ERROR " + str(error).replace("\n", " ")[:500], flush=True)
        sys.exit(1)
