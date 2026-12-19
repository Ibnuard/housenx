"""Start the real NRO on an AArch64 CPU simulator with in-memory SD and platform stubs."""
import struct,io,zipfile,sys
from pathlib import Path
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM64,UC_MODE_ARM,UC_HOOK_CODE
from unicorn.arm64_const import UC_ARM64_REG_PC as PC,UC_ARM64_REG_SP as SP,UC_ARM64_REG_LR as LR,UC_ARM64_REG_X0 as X0
from pack import root
from fixture import sample_site
public='--public' in sys.argv
build=Path('build/public' if public else 'build')
dist=Path('dist/public' if public else 'dist')
with zipfile.ZipFile(dist/'HouseNX-Launcher.zip') as z:
    files={'sdmc:/'+key:z.read(key) for key in z.namelist()}
site=sample_site()
for name,data in site.items():
    if not name.startswith('games/') and 'empty' not in sys.argv:
        files['sdmc:/switch/HouseNX/'+name]=data
nro=files['sdmc:/switch/HouseNX/HouseNX.nro']
size=struct.unpack_from('<I',nro,24)[0]
ofs,length=struct.unpack_from('<QQ',nro,size+40)
rom=nro[size+ofs:size+ofs+length]
base,count,start=struct.unpack_from('<10Q',rom)[-3:]
p=base
while p<base+count:
    _,_,off,n,_,k=struct.unpack_from('<IIQQII',rom,p)
    files['romfs:/'+rom[p+32:p+32+k].decode()]=rom[start+off:start+off+n]
    p+=32+((k+3)&~3)
assert sorted(k for k in files if k.startswith('romfs:'))==['romfs:/Notices.txt','romfs:/OFL.txt','romfs:/heavy.ttf','romfs:/medium.ttf']
files['sdmc:/switch/HouseNX/config.ini']=b'check_on_start=1\nauto_update=0\n'
installed="installed" in sys.argv
settings="settings" in sys.argv
tree="back" in sys.argv
# L opens Settings. A drills down. B leaves exactly one level.
tree_keys=[1<<6,1,1,2,2,2]
frames=[]
adding="add-game" in sys.argv
mapping="mapping" in sys.argv or adding
filename="arm64-add-game" if adding else "arm64-mapping" if mapping else "arm64-installed" if installed else "arm64-settings" if settings else "arm64"
if installed:
    files['sdmc:/switch/HouseNX/games/fixture/fixture.nro']=site['games/fixture/0.1.2.nro']
with (build/'nx/HouseNX.elf').open('rb') as file:
    elf=ELFFile(file)
    sy={s.name:s['st_value'] for s in elf.get_section_by_name('.symtab').iter_symbols()}
    init=[x[0] for x in struct.iter_unpack('<Q',elf.get_section_by_name('.init_array').data())]
    code=elf.get_section_by_name('.text').data()
    assert code[128:]==nro[128:len(code)] and elf.header.e_machine=="EM_AARCH64"
u=Uc(UC_ARCH_ARM64,UC_MODE_ARM)
u.mem_map(0,0x800000)
u.mem_write(0,nro[:size])
u.mem_map(0x1000000,0xc000000)
u.reg_write(SP,0xcfff000)
heap=0x1000000
sizes={}
def alloc(n):
    global heap
    pos=heap
    heap+=(max(n,16)+15)&~15
    assert heap<0xc000000
    sizes[pos]=n
    return pos
def realloc(a,n,*args):
    b=alloc(n)
    if a and n: u.mem_write(b,bytes(u.mem_read(a,min(n,sizes[a]))))
    return b
def string(ptr):
    return bytes(u.mem_read(ptr,384)).split(b'\0')[0].decode('latin1')
def hook(name,fn):
    def cb(u,pc,sz,opaque):
        r=fn(*(u.reg_read(X0+i) for i in range(5)))
        u.reg_write(X0,r or 0)
        u.reg_write(PC,u.reg_read(LR))
    if name in sy and sy[name]:
        u.hook_add(UC_HOOK_CODE,cb,begin=sy[name],end=sy[name])
handles={}
def fopen(p,mode,*args):
    name=string(p)
    if name not in files:return 0
    h=alloc(512)
    handles[h]=io.BytesIO(files[name])
    return h
def fread(a,n,k,h,*args):
    data=handles[h].read(n*k)
    if data:u.mem_write(a,data)
    return len(data)//n
def seek(h,off,whence,*args):
    handles[h].seek(off,whence)
    return 0
state=alloc(4096)
display=alloc(1280*720*4)
def begin(fb,p,*args):
    u.mem_write(p,struct.pack('<I',5120))
    return display
def clock(ptr,n,*args):
    u.mem_write(ptr,b'18:42\0')
    return 5
done=False
painted=False
def present(*args):
    global done,painted
    if not painted and adding:
        painted=True
        return
    painted=True
    raw=bytes(u.mem_read(display,1280*720*4))
    if tree:
        frames.append(raw)
        if len(frames)<len(tree_keys):return
        assert frames[0]==frames[4] and frames[1]==frames[3]
        assert len(set(frames))==4
        print("ARM64 checked B from action to binding, profile and Home")
        Path("build/arm64-back.rgba").write_bytes(raw)
    else:
        (build/(filename+'.rgba')).write_bytes(raw)
    assert len(set(raw))>100
    if not installed:
        done=True
        u.emu_stop()
def pad(addr,*args):
    if tree:
        u.mem_write(addr+16,struct.pack('<QQ',tree_keys[len(frames)],0))
    elif mapping:
        u.mem_write(addr+16,struct.pack('<QQ',1<<2 if painted else 1<<6,0))
    elif settings:
        u.mem_write(addr+16,struct.pack('<QQ',3<<10,1<<10))
    elif painted:
        u.mem_write(addr+16,struct.pack('<QQ',1,0))
    else:
        # Plus alone must leave Home visible and not exit.
        u.mem_write(addr+16,struct.pack('<QQ',1<<10,0))
def launch(path,argv,*args):
    global done
    assert installed and painted
    assert string(path)==string(argv)=='sdmc:/switch/HouseNX/games/fixture/fixture.nro'
    print("ARM64 passed the installed game path to envSetNextLoad")
    done=True
    u.emu_stop()
hook('opendir',lambda *_:0)
hook('padUpdate',pad)
hook('envHasNextLoad',lambda *_:1)
hook('envSetNextLoad',launch)
for sym in ('_free_r','free','mkdir','fclose','romfsMountSelf','padConfigureInput','padInitializeWithMask','hidInitializeTouchScreen',
            'nwindowGetDefault','framebufferCreate','framebufferMakeLinear','hidGetTouchScreenStates','__register_exitproc','mutexLock','mutexUnlock',
            'rmutexLock','rmutexUnlock','svcSleepThread'):
    hook(sym,lambda *_:0)
hook('malloc',lambda n,*_:alloc(n))
hook('_malloc_r',lambda a,n,*_:alloc(n))
hook('calloc',lambda n,s,*_:alloc(n*s))
hook('_calloc_r',lambda r,n,s,*_:alloc(n*s))
hook('_realloc_r',lambda r,a,n,*_:realloc(a,n))
hook('realloc',realloc)
hook('stat',lambda a,*_:0 if string(a) in files else -1)
hook('fopen',fopen)
hook('fseek',seek)
hook('fread',fread)
hook('ftell',lambda h,*_:handles[h].tell())
hook('__syscall_getreent',lambda *_:state)
hook('socketInitialize',lambda *_:1)
hook('svcSignalProcessWideKey',lambda *_:0)
tls=alloc(4096)
hook('__aarch64_read_tp',lambda *_:tls)
hook('appletMainLoop',lambda *_:1)
hook('time',lambda *_:1797678000)
hook('localtime',lambda *_:state)
hook('strftime',clock)
hook('framebufferBegin',begin)
hook('framebufferEnd',present)
try:
    # Include every launcher translation unit before libstdc++ initialization.
    for entry in init[1:init.index(sy['_GLOBAL__sub_I_eh_alloc.cc'])]+[sy['main']]:
        u.reg_write(LR,0x7ff000)
        u.emu_start(entry,0x7ff000,timeout=60000000)
        assert done or u.reg_read(PC)==0x7ff000
finally:
    if not done:
        for pc in (u.reg_read(PC),u.reg_read(LR)):
            print(hex(pc),max((v,k) for k,v in sy.items() if v<=pc))
        for val in struct.unpack('<96Q',u.mem_read(u.reg_read(SP),768)):
            if 0x2000<val<len(code):print(hex(val),max((v,k) for k,v in sy.items() if v<=val)[1])
assert done
print("HouseNX ARM64 rendered",filename,"using simulated device services")
