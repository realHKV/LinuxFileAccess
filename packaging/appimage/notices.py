"""Collect copyright files and matching source package references for bundled Debian libraries."""
from pathlib import Path
import shutil
import subprocess
import sys
from urllib.parse import quote

doc = Path(sys.argv[1])
files = {Path(path).resolve() for path in sys.argv[2:]}
packages = set()
# Bookworm packages may record /lib or /usr/lib paths on a merged /usr.
for listing in Path("/var/lib/dpkg/info").glob("*.list"):
    for line in listing.read_text().splitlines():
        if ".so" not in line:
            continue
        candidate = Path("/usr" + line if line.startswith("/lib/") else line)
        if candidate in files:
            files.remove(candidate)
            packages.add(listing.stem)
if files:
    raise SystemExit(f"Missing package records for {files}")
manifest = doc / "lantern-share" / "libraries.tsv"
with manifest.open("w") as output:
    print("Package", "Version", "Source", "Source version", "Source files", sep="\t", file=output)
    for package in sorted(packages):
        name = package.split(":")[0]
        dest = doc / name
        dest.mkdir(exist_ok=True)
        shutil.copyfile(Path("/usr/share/doc") / name / "copyright", dest / "copyright")
        fields = subprocess.check_output(
            ["dpkg-query", "-W", "-f=${Version}\t${source:Package}\t${source:Version}", package],
            text=True,
        )
        version, source, source_version = fields.split("\t")
        url = f"https://snapshot.debian.org/package/{source}/{quote(source_version)}/"
        print(package, version, source, source_version, url, sep="\t", file=output)
