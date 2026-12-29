"""Wrap the three checked R2.8 archives for publisher testing, preserving all original files."""
from hashlib import sha256
from pathlib import Path
from shutil import copyfile
from zipfile import ZipFile, ZIP_DEFLATED

source = Path("dists")
target = Path("publisher")
target.mkdir(exist_ok=True)
helper = Path("feedback.exe")
instructions = Path("player/PublisherTest.txt").read_text(encoding="utf-8").replace("\n", "\r\n").encode("utf-8-sig")

def digest(path):
    h = sha256()
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(1024*1024), b""):
            h.update(chunk)
    return h.hexdigest()

expected = {name: checksum for checksum, name in
            (line.split("  ") for line in (source/"SHA256.txt").read_text().splitlines())}
checks = []
for edition in ("01-Core", "02-Offline", "03-Instruments"):
    src = source/f"Dayin-R2.8-{edition}.zip"
    dest = target/f"Dayin-R2.8-P1-{edition}.zip"
    if digest(src) != expected[src.name]:
        raise ValueError(src)
    copyfile(src, dest)
    tag = f"Dayin/support/{edition[:2]}.tag"
    with ZipFile(dest, "a", ZIP_DEFLATED) as z:
        z.writestr("Dayin/出版方测试说明.txt", instructions)
        z.write(helper, "Dayin/测试反馈.exe")
        z.writestr(tag, "R2.8-P1 "+edition)
    with ZipFile(src) as old, ZipFile(dest) as new:
        if len(set(new.namelist())) != len(old.namelist())+3 or new.testzip() is not None:
            raise ValueError(dest)
        for item in old.infolist():
            entry = new.getinfo(item.filename)
            if (entry.CRC, entry.file_size) != (item.CRC, item.file_size):
                raise ValueError(item.filename)
    checks.append(digest(dest)+"  "+dest.name+"\n")
    print(dest, dest.stat().st_size)
(target/"sources").mkdir(exist_ok=True)
archive = "liblouis_3.24.0.orig.tar.gz"
if digest(source/"sources"/archive) != "02360230cf5c1fe7dcec59c41a3e74bc283548b0de637963760fa8fad9cd0c39":
    raise ValueError(archive)
copyfile(source/"sources"/archive, target/"sources"/archive)
(target/"SHA256.txt").write_text("".join(checks), encoding="ascii")
(target/"出版方测试说明.txt").write_bytes(instructions)
