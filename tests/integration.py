"""Exercise the real server over loopback using OpenSSH and an isolated home."""
import os
from pathlib import Path
import socket
import subprocess as sp
import tempfile
import concurrent.futures

fixture = Path("build/fixture").resolve()
with tempfile.TemporaryDirectory() as temp:
    base = Path(temp)
    pictures, inbox = base / "Pictures", base / "Inbox"
    pictures.mkdir()
    inbox.mkdir()
    sample = pictures / "sunset 🌅.jpg"
    sample.write_bytes(os.urandom(320123))
    private = base / "private"
    private.write_text("private")
    (pictures / "link").symlink_to(private)
    (inbox / "outside").symlink_to(base)
    (pictures / ".hidden").write_text("hidden")
    (inbox / "linked").hardlink_to(private)
    for i in range(140):
        (pictures / str(i)).touch()
    ask = base / "ask"
    ask.write_text('#!/bin/sh\necho "$TEST_PASSWORD"\n')
    ask.chmod(0o700)
    env = dict(os.environ, HOME=temp, XDG_DATA_HOME=temp, SSH_ASKPASS=str(ask),
               SSH_ASKPASS_REQUIRE="force", TEST_PASSWORD="fixture-only-123")
    def start():
        proc = sp.Popen([fixture, pictures, inbox], env=env, stdin=sp.PIPE, stdout=sp.PIPE, text=True)
        line = proc.stdout.readline()
        assert line, "Listener failed to start"
        port, fingerprint = line.strip().split()
        return proc, port, fingerprint
    server, port, fingerprint = start()

    def sftp(commands, success=True, password=env["TEST_PASSWORD"], username="phone"):
        result = sp.run(["sftp", "-q", "-oBatchMode=no", "-b", "-", "-F", "/dev/null", "-oStrictHostKeyChecking=accept-new",
                         "-oUserKnownHostsFile=" + str(base / "known_hosts"),
                         "-oNumberOfPasswordPrompts=1", "-oPreferredAuthentications=password",
                         "-P", port, f"{username}@127.0.0.1"], cwd=base, env=dict(env, TEST_PASSWORD=password),
                        input=commands + "\nbye\n", text=True, capture_output=True, timeout=10)
        if success:
            assert result.returncode == 0, (commands, result)
        else:
            assert result.returncode != 0, (commands, result)
        return result.stdout
    try:
        sftp("pwd", False, "wrong")
        sftp("pwd", False, username="share")
        shell = sp.run(["ssh", "-F", "/dev/null", "-oStrictHostKeyChecking=accept-new",
                        "-oUserKnownHostsFile=" + str(base / "known_hosts"),
                        "-oPreferredAuthentications=password", "-p", port,
                        "phone@127.0.0.1", "echo shell-access"], cwd=base, env=env,
                       stdin=sp.DEVNULL, capture_output=True, timeout=8)
        assert shell.returncode and b"shell-access" not in shell.stdout, shell
        listing = sftp("pwd\nls -1 /\nls -1 /Pictures")
        assert "Inbox" in listing and "Pictures" in listing and "139" in listing, listing
        assert "link" not in listing and ".hidden" not in listing
        sftp('get "/Pictures/sunset 🌅.jpg" download')
        assert (base / "download").read_bytes() == sample.read_bytes()
        for command in ["put download /Pictures/upload", "mkdir /Pictures/test", "rm /Pictures/0",
                        "get /Pictures/link", "get /Pictures/.hidden", "get /private",
                        "put download /Inbox/outside/private", "put download /Inbox/linked",
                        "get /Inbox/../private", "rename /Inbox /Pictures/replaced"]:
            sftp(command, False)
        assert private.read_text() == "private"
        assert not (pictures / "upload").exists() and (pictures / "0").exists()
        sftp("mkdir /Inbox/sub\nput download /Inbox/sub/item\nrename /Inbox/sub/item /Inbox/item")
        assert (inbox / "item").read_bytes() == sample.read_bytes()
        sftp("rm /Inbox/item\nrmdir /Inbox/sub")
        assert not (inbox / "item").exists() and not (inbox / "sub").exists()
        with concurrent.futures.ThreadPoolExecutor(3) as pool:
            assert all("Pictures" in out for out in pool.map(sftp, ["ls"] * 3))
        stalled = socket.create_connection(("127.0.0.1", int(port)))
        assert stalled.recv(256).startswith(b"SSH-")
    finally:
        server.stdin.close()
        server.wait(5)
    assert server.returncode == 0
    stalled.close()
    server, port, second = start()
    server.stdin.close()
    assert server.wait(5) == 0 and fingerprint == second
    print("SFTP integration tests passed")
