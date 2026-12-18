"""Build the Taffer's Engine download: dist/tfengine-<version>.zip

The zip mirrors the game folder, so players unpack it straight into it:
    dxgi.dll                         the engine (build it first: README.md, Building)
    mods/tfengine.kpf                its menu pages (enable TFENGINE in Extras > Mods)
    Taffer's Engine README.txt

The version is tfengine/modinfo.json's. Nothing is written to the game folder. Run: python -I package.py
"""
import io
import json
import os
import sys
import zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, 'tfengine')
DATE = (2026, 12, 16, 0, 0, 0)


def kpf_bytes():
    """tfengine.kpf: the folder's files, art_src/ left out, in a fixed order and date (the same bytes every build)."""
    buf = io.BytesIO()
    with zipfile.ZipFile(buf, 'w', zipfile.ZIP_DEFLATED) as z:
        for dirpath, dirs, files in os.walk(ROOT):
            dirs[:] = sorted(d for d in dirs if d != 'art_src')
            for f in sorted(files):
                ap = os.path.join(dirpath, f)
                rel = os.path.relpath(ap, ROOT).replace(os.sep, '/')
                info = zipfile.ZipInfo(rel, date_time=DATE)
                info.compress_type = zipfile.ZIP_DEFLATED
                z.writestr(info, open(ap, 'rb').read())
    return buf.getvalue()


def main():
    info = json.load(open(os.path.join(ROOT, 'modinfo.json'), encoding='utf-8'))
    dll = os.path.join(HERE, 'dxgi.dll')
    if not os.path.exists(dll):
        sys.exit('dxgi.dll missing: build it first (README.md, Building)')
    import re   # v54: the version dxgi.dll reports (TFE_VERSION) has to be modinfo.json's
    m = re.search(r'#define TFE_VERSION "([^"]+)"', open(os.path.join(HERE, 'tfe_core.c'), encoding='utf-8').read())
    if not m or m.group(1) != info['version']:
        sys.exit(f"tfe_core.c TFE_VERSION {m.group(1) if m else '?'} != modinfo.json {info['version']}")
    newest = max(os.path.getmtime(os.path.join(HERE, f)) for f in os.listdir(HERE) if f.startswith('tfe_') and f[-2:] in ('.c', '.h'))
    if os.path.getmtime(dll) < newest:
        sys.exit('dxgi.dll is older than the sources: build it again')
    out_dir = os.path.join(HERE, 'dist')
    os.makedirs(out_dir, exist_ok=True)
    out = os.path.join(out_dir, f"tfengine-{info['version']}.zip")
    with zipfile.ZipFile(out, 'w', zipfile.ZIP_DEFLATED) as z:
        z.write(dll, 'dxgi.dll')
        z.writestr(zipfile.ZipInfo('mods/tfengine.kpf', date_time=DATE), kpf_bytes())
        z.write(os.path.join(ROOT, 'README.txt'), "Taffer's Engine README.txt")
    with zipfile.ZipFile(out) as z:
        assert z.testzip() is None
        print(out, [(i.filename, i.file_size) for i in z.infolist()])


if __name__ == '__main__':
    main()
