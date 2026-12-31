from pathlib import Path
import argparse,hashlib,shutil,zipfile
root=Path(__file__).resolve().parents[1]
args=argparse.ArgumentParser()
args.add_argument('--use-built',action='store_true',help='Stage freshly compiled plugins before packaging')
options=args.parse_args()
tree=root/'dist/Aegis-V6.8.1'
if options.use_built:
    for source,target in [('build/Riptide.asi','mods/Riptide.asi'),('native/plugins/CompanionParts.asi','plugins/CompanionParts.asi'),('build/AegisWardrobe.asi','plugins/AegisWardrobe.asi')]:
        src=root/source
        if not src.is_file():raise SystemExit(f'Missing build output {source}')
        shutil.copy2(src,tree/target)
    shutil.copytree(root/'native/plugins/companion-parts',tree/'plugins/companion-parts',dirs_exist_ok=True)
out=root/'release'
out.mkdir(exist_ok=True)
archive=out/'Aegis-V6.8.1-full.zip'
files=sorted(p for p in tree.rglob('*') if p.is_file())
assert all((tree/p).is_file() for p in ['mods/Riptide.asi','plugins/CompanionParts.asi','plugins/AegisWardrobe.asi','plugins/companion-parts/characters/aegis/aegis.costume'])
hashes={p.relative_to(tree).as_posix():hashlib.sha256(p.read_bytes()).hexdigest() for p in files}
with zipfile.ZipFile(archive,'w',zipfile.ZIP_DEFLATED,compresslevel=6) as z:
    for p in files:z.write(p,p.relative_to(tree).as_posix())
with zipfile.ZipFile(archive) as z:
    assert set(z.namelist())==set(hashes)
    for name,digest in hashes.items():assert hashlib.sha256(z.read(name)).hexdigest()==digest,name
(out/'FILES-SHA256.txt').write_text(''.join(f'{v}  {k}\n' for k,v in hashes.items()),encoding='utf8')
(out/'SHA256SUMS.txt').write_text(f'{hashlib.sha256(archive.read_bytes()).hexdigest()}  {archive.name}\n',encoding='utf8')
print(f'Verified {len(files)} files in {archive.name}')
