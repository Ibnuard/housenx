from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
import argparse,hashlib,os,sys,subprocess,shutil,re,tempfile,zipfile
from pack import pack,root,server_url

dkp=Path(os.environ.get('DEVKITPRO','C:/devkitPro'))
if not dkp.is_dir(): dkp=Path('C:/devkitPro')
os.environ['DEVKITPRO']=dkp.as_posix()
port=dkp/'portlibs/switch'
nx=dkp/'libnx'
def run(*args):
    subprocess.run([str(p).replace(chr(92),"/") for p in args],check=True)

def build(target,version,public=False):
    switch=target=='nx'
    output=(Path('build/public') if public else Path('build'))/target
    output.mkdir(parents=True,exist_ok=True)
    header=output/'hn_server.hpp'
    endpoint='' if public else server_url()
    content=(f'inline constexpr char serverBase[] = "{endpoint}";\n'
             f'inline constexpr char launcherVersion[] = "{version}";\n')
    if not header.exists() or header.read_text()!=content:
        header.write_text(content)
    gxx=dkp/'devkitA64/bin/aarch64-none-elf-g++' if switch else 'g++'
    flags=['-std=c++17','-fno-rtti','-O3','-Isrc','-I',output,'-isystem','vendor','-Wall','-Wextra','-Wno-missing-field-initializers']
    if switch:
        flags+=['-march=armv8-a+crc+crypto','-mtune=cortex-a57','-mtp=soft','-fPIE','-D__SWITCH__',
                '-ffunction-sections','-fdata-sections','-isystem',nx/'include','-isystem',port/'include']
    else:flags+=['-idirafter',port/'include']
    def compile(src):
        o=output/(src.stem+'.o')
        deps=[src,Path(__file__),header,*Path('src').glob('*.hpp'),*Path('vendor').glob('*.h')]
        if not o.exists() or any(f.stat().st_mtime>o.stat().st_mtime for f in deps):
            run(gxx,*flags,'-c',src,'-o',o.with_suffix('.tmp'))
            o.with_suffix('.tmp').replace(o)
        return o
    with ThreadPoolExecutor(max_workers=3) as pool:
        objs=list(pool.map(compile,sorted(Path("src").glob("*.cpp"))))
    if switch:
        elf=output/'HouseNX.elf'
        run(gxx,*flags,f'-specs={nx}/switch.specs',f'-L{port}/lib',f'-L{nx}/lib',*objs,
            '-lcurl','-lz','-lnx','-o',elf)
        nacp=output/'HouseNX.nacp'
        run(dkp/'tools/bin/nacptool','--create','HouseNX','HouseNX',version,nacp)
        # Never pass an entire project or user asset directory to elf2nro.
        with tempfile.TemporaryDirectory(dir=output) as stage:
            for name in ('heavy.ttf','medium.ttf','Notices.txt','OFL.txt'):
                shutil.copyfile(Path('assets')/name,Path(stage)/name)
            run(dkp/'tools/bin/elf2nro',elf,output/'HouseNX.nro',f'--nacp={nacp}',
                '--icon=docs/icon.jpg',f'--romfsdir={stage}')
        if public:
            dest=Path('dist/public')
            dest.mkdir(parents=True,exist_ok=True)
            nro=dest/'HouseNX.nro'
            shutil.copyfile(output/'HouseNX.nro',nro)
            archive=dest/'HouseNX-Launcher.zip'
            with zipfile.ZipFile(archive,'w',zipfile.ZIP_DEFLATED) as z:
                z.write(nro,'switch/HouseNX/HouseNX.nro')
            hashes=''.join(f'{hashlib.sha256(f.read_bytes()).hexdigest()}  {f.name}\n' for f in [nro,archive])
            (dest/'SHA256SUMS').write_bytes(hashes.encode())
    else:
        msys=dkp/'msys2/usr/bin'
        libs=[msys/'msys-curl-4.dll',msys/'msys-crypto-3.dll'] if os.name=='nt' else ['-lcurl','-lcrypto']
        run(gxx,*objs,*libs,'-o',output/'HouseNX.exe')
        run(output/'HouseNX.exe','icon')

if __name__=='__main__':
    cli=argparse.ArgumentParser()
    cli.add_argument('target',choices=['all','host','nx'],default='all',nargs='?')
    cli.add_argument('--version',default=Path('VERSION').read_text().strip())
    cli.add_argument('--public',action='store_true',help='Build an offline launcher isolated from local inputs')
    args=cli.parse_args()
    if not re.fullmatch(r'[0-9]{1,5}\.[0-9]{1,5}\.[0-9]{1,5}',args.version) or len(args.version)>15:
        cli.error('Version must fit the NACP display version field')
    if args.target in ('all','host'):build('host',args.version,args.public)
    if args.target in ('all','nx'):
        build('nx',args.version,args.public)
        if not args.public:
            if Path('server/games.json').is_file():pack()
            else:
                from pack import archive
                archive("HouseNX-Launcher.zip",{"switch/HouseNX/HouseNX.nro":Path("build/nx/HouseNX.nro").read_bytes()})
