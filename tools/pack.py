"""Package a personal library of self-contained NROs. Inputs stay local."""
from pathlib import Path
import argparse, hashlib, json, os, re, struct, zipfile

root=Path(__file__).resolve().parents[1]
os.chdir(root)
out=Path("dist")
out.mkdir(exist_ok=True)

def server_url():
    # Build-time input only. Never ship the INI or any login details with the NRO.
    path=Path("server/private.ini")
    if not path.exists(): return ""
    lines=path.read_text(encoding="utf-8-sig").splitlines()
    value=next((s[7:].strip().rstrip("/") for s in lines if s.startswith("server=")), "")
    if len(value)>220 or not re.fullmatch(r"https://[a-zA-Z0-9.-]+(?::[0-9]{1,5})?(?:/[a-zA-Z0-9._~-]+)*",value):
        raise ValueError(f"Expected an HTTPS base address in {path}")
    return value

def archive(name, files):
    path=out/name
    tmp=path.with_suffix(".tmp")
    with zipfile.ZipFile(tmp,"w",zipfile.ZIP_DEFLATED,compresslevel=6) as z:
        for dest,data in files.items():
            z.writestr(dest,data)
    tmp.replace(path)
    print(name, path.stat().st_size, "bytes",flush=True)

def meta(nro):
    if len(nro)<128 or nro[16:20]!=b'NRO0': raise ValueError('Invalid NRO')
    size=struct.unpack_from('<I',nro,24)[0]
    if size<128 or size+56>len(nro) or nro[size:size+4]!=b'ASET': raise ValueError('Missing NRO assets')
    off,length=struct.unpack_from('<QQ',nro,size+24)
    if not 56<=off<16*1024*1024 or length<0x3070 or size+off+length>len(nro):
        raise ValueError('Invalid NACP range')
    nacp=nro[size+off:size+off+length]
    title=nacp[:512].split(b'\0')[0].decode('ascii')
    version=nacp[0x3060:0x3070].split(b'\0')[0].decode('ascii')
    if not 1<=len(title)<=60 or not re.fullmatch(r'\d{1,5}\.\d{1,5}\.\d{1,5}',version):
        raise ValueError('Expected an English NACP title and three-part version')
    return title,version

def make_site(book):
    site={}
    entries=[]
    for record in json.loads(book.read_text(encoding='utf8')):
        slug=record['id']
        if not re.fullmatch('[a-z0-9_-]{1,40}',slug) or slug=='housenx' or any(g['id']==slug for g in entries):
            raise ValueError('Unsafe or duplicate game id')
        source=book.parent/record['nro']
        if source.stat().st_size>512*1024*1024:raise ValueError('NRO exceeds 512 MiB')
        nro=source.read_bytes()
        title,version=meta(nro)
        if title=='HouseNX' or not title.isprintable():raise ValueError('Expected a game title')
        g=dict(id=slug,title=title,version=version,bytes=len(nro),sha256=hashlib.sha256(nro).hexdigest(),art='')
        for k,cap in [('year',4),('genre',28),('description',240)]:
            value=record.get(k,'')
            if len(value)>cap or not value.isascii() or any(ord(c)<32 or ord(c)>126 for c in value):
                raise ValueError(k)
            g[k]=value
        if record.get('art'):
            art=(book.parent/record['art']).read_bytes()
            if not art.startswith(b'\x89PNG\r\n\x1a\n') or len(art)>6*1024*1024: raise ValueError('PNG expected, 6 MiB maximum')
            w,h=struct.unpack_from('>II',art,16)
            if min(w,h)<1 or max(w,h)>512: raise ValueError('Icons must fit within 512x512')
            g['art']=hashlib.sha256(art).hexdigest()
            site['art/'+g['art']+'.png']=art
        site['games/'+slug+'/'+version+'.nro']=nro
        entries.append(g)
    if not 1<=len(entries)<=100: raise ValueError('1 to 100 games needed')
    site['catalog.json']=(json.dumps(dict(schema=1,games=entries),indent=2)+'\n').encode()
    return site,entries

def pack(book=Path("server/games.json"), *, library_only=False):
    site,entries=make_site(book)
    files={'switch/HouseNX/'+name:data for name,data in site.items() if not name.startswith('games/')}
    if library_only:
        for game in entries:
            slug=game['id']
            files[f'switch/HouseNX/games/{slug}/{slug}.nro']=site[f"games/{slug}/{game['version']}.nro"]
        archive("HouseNX-Library.zip",files)
        return
    archive('HouseNX-VPS-private.zip',site)
    nro=Path("build/nx/HouseNX.nro")
    if nro.exists():
        sd={'switch/HouseNX/HouseNX.nro':nro.read_bytes()}
        archive('HouseNX-Launcher.zip',sd)
        sd.update(files)
        archive('HouseNX-SD.zip',sd)
        if len(entries)==1:
            game=entries[0]
            slug=game["id"]
            demo=sd.copy()
            demo[f'switch/HouseNX/games/{slug}/{slug}.nro']=site[f"games/{slug}/{game['version']}.nro"]
            archive(f"HouseNX-{slug.capitalize()}-SD-private.zip",demo)

if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--library",type=Path,help="Build a personal SD library from a JSON manifest")
    args=parser.parse_args()
    if args.library:pack(args.library,library_only=True)
    elif Path("server/games.json").exists():pack()
    else:parser.error("Supply --library path/to/games.json")
