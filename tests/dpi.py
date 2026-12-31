from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import zlib
import json

plugin=Path(__file__).resolve().parents[1]/"hajimu_image.hjp"
runtime=Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory() as tmp:
    root=Path(tmp);src=root/"dpi.jp"
    def chunk(tag,data):
        return struct.pack(">I",len(data))+tag+data+struct.pack(">I",zlib.crc32(tag+data))
    signature=bytes.fromhex("89504e470d0a1a0a")
    (root/"unknown.png").write_bytes(signature+chunk(b"IHDR",struct.pack(">IIBBBBB",1,1,8,6,0,0,0))+chunk(b"IDAT",zlib.compress(bytes([0,255,255,255,255])))+chunk(b"IEND",b""))
    src.write_text(f'''取り込む "{plugin}" として I
var image_id = I["from_rgba"](2,1,[255,0,0,128,0,20,255,255])
print(I["解像度DPI設定"](image_id,300,150))
print(I["解像度DPI"](image_id))
print(I["set_dpi"](image_id,0,150))
print(I["set_dpi"](image_id,300,2401))
print(I["get_dpi"](image_id))
print(I["size"](image_id))
print(I["save"](image_id,"dpi.png"))
print(I["save_quality"](image_id,"dpi.jpg",95))
var reopened = I["load"]("dpi.png")
print(I["get_dpi"](reopened))
print(I["pixel"](reopened,0,0))
var unknown = I["load"]("unknown.png")
print(I["get_dpi"](unknown))
''',encoding="utf8")
    r=subprocess.run([runtime,src],cwd=root,check=True,capture_output=True,text=True,timeout=20)
    lines=r.stdout.splitlines();assert not r.stderr and lines[:8]==["真","[300, 150]","null","null","[300, 150]","[2, 1]","真","真"],r
    x,y=json.loads(lines[8]);assert abs(x-300)<0.02 and abs(y-150)<0.02 and lines[9:]==["[255, 0, 0, 128]","null"],lines
    data=(root/"dpi.png").read_bytes();off=8;dpi=None
    while off<len(data):
        n,tag=struct.unpack_from(">I4s",data,off);b=data[off+8:off+8+n]
        if tag==b"pHYs":dpi=struct.unpack(">IIB",b)
        off+=12+n
    assert dpi and dpi[2]==1 and abs(dpi[0]*0.0254-300)<0.02 and abs(dpi[1]*0.0254-150)<0.02,dpi
    jpg=(root/"dpi.jpg").read_bytes();i=jpg.index(b"JFIF\0")
    assert jpg[i+7]==1 and struct.unpack_from(">HH",jpg,i+8)==(300,150)
print("PASS independent PNG pHYs, JPEG JFIF density and RGBA/physical size separation")
