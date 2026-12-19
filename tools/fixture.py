"""Build inert parser input in a temporary folder. No executable instructions or game data."""
from pathlib import Path
from tempfile import TemporaryDirectory
import base64,json,struct
from pack import make_site

def sample_site():
    with TemporaryDirectory() as temp:
        d=Path(temp)
        offset=128*1024
        buf=bytearray(offset+56+0x4000)
        struct.pack_into('<4s4xI',buf,16,b'NRO0',offset)
        struct.pack_into('<4s20xQQ',buf,offset,b'ASET',56,0x4000)
        struct.pack_into('7s',buf,offset+56,b'Fixture')
        struct.pack_into('5s',buf,offset+56+0x3060,b'0.1.2')
        (d/'fixture.nro').write_bytes(buf)
        pixel='iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAQAAAC1HAwCAAAAC0lEQVR42mNk+A8AAQUBAScY42YAAAAASUVORK5CYII='
        (d/'pixel.png').write_bytes(base64.b64decode(pixel))
        book=d/'games.json'
        book.write_text(json.dumps([dict(id="fixture",nro="fixture.nro",art="pixel.png")]))
        return make_site(book)[0]
