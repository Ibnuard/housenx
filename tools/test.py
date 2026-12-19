"""End-to-end tests of the launcher core against a private loopback HTTPS server."""
from pathlib import Path
from datetime import datetime, timedelta, timezone
from http.server import BaseHTTPRequestHandler,ThreadingHTTPServer
from tempfile import TemporaryDirectory
from threading import Thread
import os,ssl,subprocess,hashlib,json,zipfile,shutil,ipaddress
from cryptography import x509
from cryptography.hazmat.primitives.asymmetric import rsa
from cryptography.hazmat.primitives import serialization, hashes
from cryptography.x509.oid import NameOID
from pack import meta,root,server_url
from fixture import sample_site
import sys

def certificate(tmp):
    key=rsa.generate_private_key(public_exponent=65537,key_size=2048)
    name=x509.Name([x509.NameAttribute(NameOID.COMMON_NAME,"localhost")])
    now=datetime.now(timezone.utc)
    cert=(x509.CertificateBuilder().subject_name(name).issuer_name(name)
          .public_key(key.public_key()).serial_number(x509.random_serial_number())
          .not_valid_before(now-timedelta(hours=1)).not_valid_after(now+timedelta(days=1))
          .add_extension(x509.SubjectAlternativeName([x509.IPAddress(ipaddress.ip_address("127.0.0.1"))]),critical=False)
          .add_extension(x509.BasicConstraints(ca=True,path_length=None),critical=True).sign(key,hashes.SHA256()))
    (tmp/"key.pem").write_bytes(key.private_bytes(serialization.Encoding.PEM,serialization.PrivateFormat.PKCS8,serialization.NoEncryption()))
    (tmp/"cert.pem").write_bytes(cert.public_bytes(serialization.Encoding.PEM))

class Endpoint(BaseHTTPRequestHandler):
    def log_message(self,*args):pass
    def do_GET(self):
        if self.headers.get('Authorization') or self.headers.get("Cookie"):
            self.send_error(403)
            return
        if self.path.startswith('/admin/'):
            self.send_error(401)
            return
        content=site.get(self.path)
        if content is None:
            self.send_error(404)
            return
        offset=0
        if self.headers.get("Range"):
            offset=int(self.headers.get("Range").split("=")[1].split("-")[0])
            ranges.append(offset)
        self.send_response(206 if offset else 200)
        if offset:self.send_header("Content-Range",f"bytes {offset}-{len(content)-1}/{len(content)}")
        self.send_header("Content-Length",str(len(content)-offset))
        self.end_headers()
        self.wfile.write(content[offset:])

public='--public' in sys.argv
exe=root/('build/public' if public else 'build')/'host/HouseNX.exe'
site={"/personal/"+s:data for s,data in sample_site().items()}
folder=root/('dist/public' if public else 'dist')
with zipfile.ZipFile(folder/'HouseNX-Launcher.zip') as z:
    assert z.namelist()==['switch/HouseNX/HouseNX.nro']
    launcher=z.read(z.namelist()[0])
    assert meta(launcher)[0]=='HouseNX'
    assert b'HN_TEST_BASE' not in launcher and b'Server URL' not in launcher
    assert b'Missing file' not in launcher
    if not public and server_url():assert server_url().encode() in launcher
catalog=site['/personal/catalog.json']
entry=json.loads(catalog)['games'][0]
file='/personal/games/{id}/{version}.nro'.format(**entry)
sample=site[file]
assert meta(sample)==(entry['title'],entry['version'])
assert hashlib.sha256(sample).hexdigest()==entry['sha256']
assert len(sample)==entry['bytes']
ranges=[]
with TemporaryDirectory(dir='build') as folder:
    tmp=Path(folder).resolve()
    certificate(tmp)
    http=ThreadingHTTPServer(('127.0.0.1',0),Endpoint)
    tls=ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    tls.load_cert_chain(tmp/'cert.pem',tmp/'key.pem')
    http.socket=tls.wrap_socket(http.socket,server_side=True)
    Thread(target=http.serve_forever,daemon=True).start()
    base=f"https://127.0.0.1:{http.server_port}/personal"
    app=tmp/'switch/HouseNX'
    app.mkdir(parents=True)
    config=app/'config.ini'
    def configure(url=base,auto=0):
        config.write_text(f"server={url}\nauto_update={auto}\n")
    def run(cmd,rc=0,ca=True,endpoint=base):
        env=dict(os.environ,NO_PROXY='127.0.0.1',no_proxy='127.0.0.1')
        env['HN_TEST_BASE']=endpoint
        if ca: env['HN_TEST_CA']='cert.pem'
        r=subprocess.run([exe,cmd],cwd=tmp,env=env,capture_output=True,timeout=25)
        msg=r.stdout.decode('latin1').strip()
        assert r.returncode==rc, (cmd,r.returncode,msg,r.stderr[:400])
        return msg
    expected=(('' if public else server_url())+'/catalog.json')
    assert run('endpoint').splitlines()[0]==expected
    run('profile-flow')
    assert (app/'controls/test6.ini').read_text().splitlines()[1:]==['A=Unbound']
    assert (app/'controls/test11.ini').read_text().splitlines()[1:]==[]
    print('Verified empty and paginated libraries, independent selection, duplicate filtering, removal and re-add')
    assert "failed" in run('sync',4,False)
    assert "Library synced" in run("sync")
    (app/'preset.ini').write_bytes(b"server=https://legacy.invalid\nuser=old\n")
    config.write_bytes(b"server=https://other.invalid\r\nuser=old\r\npassword=old\r\ncheck_on_start=0\r\nauto_update=1\r\n")
    assert run('endpoint').splitlines()[0]==expected
    assert config.read_text()=="check_on_start=0\nauto_update=1\n"
    assert "blocked public" in run('sync',4,endpoint=base.replace('/personal','/admin'))
    assert "Catalog unavailable (404)" in run('sync',4,endpoint=base+'/notfound')
    assert (app/'catalog.json').read_bytes()==catalog
    configure()
    assert "Library synced" in run('sync')
    assert run('endpoint').splitlines()[0]==expected and 'server=' not in config.read_text()
    print('Verified built-in URL without preset, migration of old settings, 404 fallback')
    assert (app/'catalog.json').read_bytes()==catalog
    assert (app/'art'/(entry['art']+'.png')).is_file()
    print('Verified TLS rejection, credential removal, anonymous catalog and art sync')
    malformed=json.loads(catalog)
    malformed['games'][0]['id']='../other'
    site['/personal/catalog.json']=json.dumps(malformed).encode()
    assert "Invalid catalog" in run("sync",4)
    assert (app/'catalog.json').read_bytes()==catalog
    site['/personal/catalog.json']=catalog
    print('Rejected path traversal, kept last valid catalog')
    target=app/'games'/entry['id']/(entry['id']+'.nro')
    target.parent.mkdir()
    save=target.parent/'save.dat'
    save.write_bytes(b'save sentinel')
    assert 'installed=' + entry['version'] in run('install')
    assert target.read_bytes()==sample
    assert 'LAUNCH switch/HouseNX/games/fixture/fixture.nro' in run('play')
    assert 'already installed' in run('install')
    run('controls')
    run('bindings')
    print('Verified Global and per-game focus, B through each level, selection restore and touch')
    assert (app/'controls.ini').read_text().splitlines()[1:]==['A=Right click','Left stick=WASD']
    assert (app/'controls/fixture.ini').read_text().splitlines()[1:]==['A=W','Y=Keyboard']
    print('Verified controller profiles, overrides and reset')
    print('Verified install, controller actions, touch, launch path and reinstallation guard')
    # Reopen with cached metadata but no executable. Leftover saves or folders
    # do not count as an install. A on an online listing must download again.
    profile=app/'controls/fixture.ini'
    previous_profile=profile.read_bytes()
    target.unlink()
    listing=run('endpoint')
    if public or not server_url():
        assert 'fixture installed=' not in listing
        assert 'No games found' in run('play',5)
    else:
        assert 'fixture installed= update=0' in listing
    configure(auto=1)
    assert 'updates installed' not in run('sync') and not target.exists()
    assert 'installed=0.1.2' in run('download')
    assert target.read_bytes()==sample and save.read_bytes()==b'save sentinel'
    assert profile.read_bytes()==previous_profile
    assert 'LAUNCH switch/HouseNX/games/fixture/fixture.nro' in run('play')
    target.parent.rename(tmp/'removed-install')
    assert 'installed=0.1.2' in run('download-detail')
    assert target.read_bytes()==sample and profile.read_bytes()==previous_profile
    assert (app/'catalog.json').read_bytes()==catalog
    (tmp/'removed-install'/save.name).rename(save)
    print('Verified uninstall on reopen, redownload from Home and Details, retained saves and mappings')
    old=bytearray(sample)
    import struct
    n=struct.unpack_from('<I',old,24)[0]
    start=n+struct.unpack_from('<Q',old,n+24)[0]+0x3060
    old[start:start+16]=b"0.0.1".ljust(16,b'\0')
    newer=bytearray(sample)
    newer[start:start+16]=b"1.0.0".ljust(16,b'\0')
    target.write_bytes(newer)
    assert 'installed=1.0.0 update=0 shown=1.0.0' in run('sync')
    assert target.read_bytes()==newer
    target.write_bytes(old)
    site[file]=sample[:-1]+bytes([sample[-1]^1])
    assert 'check failed' in run('install',4)
    assert target.read_bytes()==old
    site[file]=sample
    part=Path(str(target)+'.'+entry['sha256'][:16]+'.part')
    part.write_bytes(sample[:67123])
    configure(auto=1)
    assert 'updates installed' in run('sync')
    assert target.read_bytes()==sample and ranges==[67123] and save.read_bytes()==b'save sentinel'
    assert not part.exists()
    print('Verified corruption rejection, resumed auto-update and save preservation')
    target.rename(str(target)+'.bak')
    http.shutdown()
    http.server_close()
    assert 'LAUNCH' in run('play') and target.read_bytes()==sample
    print('Verified backup recovery and cached launch without a network')
    other=app/'games'/'other.nro'
    other.write_bytes(sample)
    assert 'other installed=0.1.2' in run('endpoint')
    legacy=tmp/'switch'/entry['id']
    legacy.mkdir()
    legacy_nro=legacy/target.name
    legacy_nro.write_bytes(old)
    legacy_save=legacy/'save.dat'
    legacy_save.write_bytes(b'old save')
    assert 'installed=0.1.2' in run('play') and legacy_nro.read_bytes()==old
    assert save.read_bytes()==b'save sentinel'
    target.parent.rename(tmp/'previous')
    assert 'LAUNCH switch/HouseNX/games/fixture/fixture.nro' in run('play')
    assert target.read_bytes()==old and not legacy_nro.exists()
    assert legacy_save.read_bytes()==b'old save'
    (app/'catalog.json').unlink()
    assert 'fixture installed=0.0.1' in run('endpoint')
    target.unlink()
    assert 'LAUNCH switch/HouseNX/games/other.nro' in run('play')
    (app/'games'/'broken.nro').write_bytes(b'invalid')
    (app/'games'/'housenx.nro').write_bytes(sample)
    (app/'games'/'other').mkdir()
    (app/'games'/'other/other.nro').write_bytes(old)
    result=run('play')
    assert 'LAUNCH switch/HouseNX/games/other/other.nro' in result
    assert result.count('other installed=')==1 and 'broken installed=' not in result
    assert 'housenx installed=' not in result
    print('Verified manual discovery, duplicate precedence, migration and old save preservation')
print('HouseNX tests passed')
