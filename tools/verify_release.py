"""Check the exact public payload before handing it to GitHub Releases."""
import hashlib
from pathlib import Path
import struct
import sys
import zipfile

from pack import meta
from release_version import parse, select

def verify(version,with_forwarder=False):
    folder=Path("dist/public")
    data=(folder/"HouseNX.nro").read_bytes()
    assert meta(data)==("HouseNX",version), "Wrong launcher version"
    with zipfile.ZipFile(folder/"HouseNX-Launcher.zip") as archive:
        assert archive.namelist()==["switch/HouseNX/HouseNX.nro"]
        assert archive.read(archive.namelist()[0])==data
    names=["HouseNX.nro","HouseNX-Launcher.zip"]
    if with_forwarder:
        from forwarder import NSP, verify_stage, verify_nsp
        verify_stage(version)
        verify_nsp((folder/NSP).read_bytes(), version)
        names.append(NSP)
    expected="".join(hashlib.sha256((folder/name).read_bytes()).hexdigest()+"  "+name+"\n"
                     for name in names)
    assert (folder/"SHA256SUMS").read_text()==expected
    header=(Path("build/public/nx")/"hn_server.hpp").read_text()
    assert 'char serverBase[] = "";' in header
    assert b"HN_TEST_BASE" not in data
    asset=struct.unpack_from("<I",data,24)[0]
    icon,n,_,_,offset,length=struct.unpack_from("<6Q",data,asset+8)
    assert data[asset+icon:asset+icon+n]==Path("docs/icon.jpg").read_bytes()
    image=data[asset+offset:asset+offset+length]
    assert len(image)==length and asset+offset+length==len(data)
    dirsize=struct.unpack_from("<10Q",image)[4]
    assert dirsize==24, "RomFS contains a subdirectory"
    start,size,content=struct.unpack_from("<10Q",image)[-3:]
    pos=start
    found={}
    while pos<start+size:
        parent,_,offset,n,_,k=struct.unpack_from("<IIQQII",image,pos)
        name=image[pos+32:pos+32+k].decode()
        assert parent==0 and name not in found
        found[name]=image[content+offset:content+offset+n]
        pos+=32+((k+3)&~3)
    assert sorted(found)==["Notices.txt","OFL.txt","heavy.ttf","medium.ttf"]
    for name,payload in found.items():
        assert payload==(Path("assets")/name).read_bytes(),name
    assert select((1,1,2),[],[])==(1,1,2)
    assert select((1,1,2),[(1,1,9)],[])==(1,1,10)
    assert select((1,1,2),[(1,1,9)],[(1,1,3)])==(1,1,3)
    assert select((2,0,0),[(1,1,9)],[])==(2,0,0)
    print("Verified launcher",version,"with only the logo, two fonts and license notices")

if __name__=="__main__":
    if not __debug__:raise SystemExit("Verification requires Python assertions")
    version=sys.argv[1] if len(sys.argv)>1 else Path("VERSION").read_text().strip()
    parse(version)
    verify(version,with_forwarder="--with-forwarder" in sys.argv)
