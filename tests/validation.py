"""Exercise the embedded Samba helper without privileges or listening sockets."""

import copy
import runpy
import unittest
from unittest.mock import MagicMock, patch

helper = runpy.run_path("src/smb_session.py")
validate = helper["validate"]
sample = {
    "interface": "lan0",
    "name": "LANTERN-2",
    "username": "device",
    "password": "temporary-test-only",
    "address": "192.168.77.2/24",
    "folders": [{"path": "/home/example/Family Photos", "write": False}],
}


def interface(_sock, request, _buffer):
    address = {0x8915: bytes([192, 168, 77, 2]), 0x891B: bytes([255, 255, 255, 0])}
    return bytes(20) + address[request]


@patch("socket.socket", new=MagicMock())
@patch("fcntl.ioctl", new=interface)
class Validation(unittest.TestCase):
    def test_network(self):
        self.assertEqual(str(validate(sample).network), "192.168.77.0/24")
        for address in ("192.168.77.3/24", "192.168.77.2/8", "127.0.0.1/8", "203.0.113.2/24"):
            with self.subTest(address=address), self.assertRaises(ValueError):
                validate(dict(sample, address=address))

    def test_login(self):
        for key, values in {
            "username": ["", "root", "Guest", "NOBODY", "a b", "a" * 33],
            "password": ["short", "x" * 129, "test\npassword", "test\0password"],
            "interface": ["", "lan0/1"],
            "name": ["", "LANTERN-0022"],
            "folders": [[]],
        }.items():
            for value in values:
                with self.subTest(key=key, value=value), self.assertRaises(ValueError):
                    validate(dict(sample, **{key: value}))

    def test_folders(self):
        for path in (
            "/", "/etc", "/proc/files", "relative", "/home", "/tmp/.hidden", "/tmp/../etc",
            "/data/IPC$", "/tmp/GLOBAL", "/tmp/homes", "/tmp/family photos", "/tmp/bad\nname",
            "/tmp/[profile]", "/tmp/" + "a" * 81,
        ):
            data = copy.deepcopy(sample)
            data["folders"].append({"path": path, "write": True})
            with self.subTest(path=path), self.assertRaises(ValueError):
                validate(data)
        data = copy.deepcopy(sample)
        data["folders"][0]["write"] = "yes"
        with self.assertRaises(ValueError):
            validate(data)


if __name__ == "__main__":
    unittest.main()
