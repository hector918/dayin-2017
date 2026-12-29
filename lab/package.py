from pathlib import Path
from zipfile import ZipFile, ZIP_DEFLATED
base = Path(__file__).resolve().parent
out = base.parent / 'out'
with ZipFile(out / 'Dayin-Check.zip', 'w', ZIP_DEFLATED) as z:
    for path in [base/'Dayin-Check.cmd', out/'check32.exe', out/'check64.exe', base/'README.md', base/'check.c']:
        z.write(path, path.name)
