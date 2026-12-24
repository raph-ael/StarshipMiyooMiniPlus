# pack.py <folder> <zip> [subfolder...]   Same content gives the same ZIP: fixed order and date
import os
import sys
import zipfile

root, out, *parts = sys.argv[1:]
if os.path.exists(out):
    os.remove(out)
with zipfile.ZipFile(out, 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as z:
    for part in parts or ['.']:
        for d, dirs, names in os.walk(os.path.join(root, part)):
            dirs.sort()
            for n in sorted(names):
                p = os.path.join(d, n)
                i = zipfile.ZipInfo(os.path.relpath(p, root), (2026, 1, 1, 0, 0, 0))
                i.compress_type = zipfile.ZIP_DEFLATED
                i.external_attr = (0o100755 if os.access(p, os.X_OK) else 0o100644) << 16
                with open(p, 'rb') as f:
                    z.writestr(i, f.read())
