"""Fetch the pinned SDL runtime, license and build headers for Windows x86."""
import hashlib
from pathlib import Path
import tarfile
import urllib.request
import zipfile

VERSION = "3.4.22"
SOURCE = "60311d7eb782ba4db8dcf29c01c25e04071973a464a31dd96016dcdbe3ec9427"
WINDOWS = "e6b549abf20568a9c841fe75bc8a44452620ce1d464707de344a9a7de1d9828b"


def archive(folder, name, digest):
    path = folder / name
    if not path.exists():
        url = f"https://github.com/libsdl-org/SDL/releases/download/release-{VERSION}/{name}"
        with urllib.request.urlopen(url, timeout=90) as response:
            data = response.read()
        if hashlib.sha256(data).hexdigest() != digest:
            raise ValueError(f"Unexpected download for {name}")
        path.write_bytes(data)
    elif hashlib.sha256(path.read_bytes()).hexdigest() != digest:
        raise ValueError(f"Unexpected local version of {name}")
    return path


def prepare(folder, output):
    folder.mkdir(parents=True, exist_ok=True)
    include = output / "include" / "SDL3"
    include.mkdir(parents=True, exist_ok=True)
    prefix = f"SDL3-{VERSION}/"
    with tarfile.open(archive(folder, f"SDL3-{VERSION}.tar.gz", SOURCE)) as tar:
        for member in tar:
            if member.isfile() and member.name.startswith(prefix + "include/SDL3/") and member.name.endswith(".h"):
                (include / Path(member.name).name).write_bytes(tar.extractfile(member).read())
        (output / "Elpestis-SDL3-LICENSE.txt").write_bytes(tar.extractfile(prefix + "LICENSE.txt").read())
    with zipfile.ZipFile(archive(folder, f"SDL3-{VERSION}-win32-x86.zip", WINDOWS)) as package:
        (output / "Elpestis-SDL3.dll").write_bytes(package.read("SDL3.dll"))
