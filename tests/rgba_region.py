"""実インタープリターでタイルを転送。自作PNG入力と独立に用意した画素列を照合する。"""
import struct
import subprocess
import sys
import tempfile
import zlib
from pathlib import Path

plugin=Path(__file__).resolve().parents[1]/"hajimu_image.hjp"
runtime=Path(sys.argv[1]).resolve()
def chunk(tag,data):
    return struct.pack(">I",len(data))+tag+data+struct.pack(">I",zlib.crc32(tag+data))
def dump(expr):
    return f'''var region_buf = {expr}
var byte_ix = 0
while byte_ix < len(region_buf):
    print(region_buf[byte_ix])
    byte_ix+=1
end
'''
def rows(vals):
    return [str(n) for n in vals]
with tempfile.TemporaryDirectory() as td:
    root=Path(td)
    w,h=4,3
    pixels=[bytes([20*i,255-4*i,10+i,255]) for i in range(w*h)]
    raw=b"".join(b"\0"+b"".join(pixels[j*w:j*w+w]) for j in range(h))
    png=b"\x89PNG\r\n\x1a\n"+chunk(b"IHDR",struct.pack(">IIBBBBB",w,h,8,6,0,0,0))+chunk(b"IDAT",zlib.compress(raw))+chunk(b"IEND",b"")
    (root/"fixture.png").write_bytes(png)
    src=root/"tile.jp"
    top=bytes([255,100,0,128, 13,14,15,255])
    bottom=bytes([200,3,1,64, 9,0,6,255])
    # 書込時のパディングは読み捨て、返却時はゼロにする。
    padded=bottom+bytes([255,255,255,255])+top+bytes([1,2,3,4])
    src.write_text(f'''取り込む "{plugin}" として I
var pic = I["load"]("fixture.png")
'''+dump('I["RGBA領域読込"](pic,1,1,2,2,12,"bottom")')+f'''
print(I["write_rgba_region"](pic,1,1,2,2,12,"bottom",{list(padded)}))
print(I["RGBA領域更新"](pic,1,1,2,2,12,"bottom",[1,2]))
print(I["write_rgba_region"](pic,1,1,1,1,0,"top",[1,-1,3,4]))
print(I["read_rgba_region"](pic,3,2,2,2,0,"top"))
print(I["read_rgba_region"](pic,0,0,1,2,4194304,"top"))
print(I["read_rgba_region"](pic,0,0,1,1,3,"bottom"))
print(I["read_rgba_region"](pic,0,0,1,1,0,"side"))
'''+dump('I["read_rgba_region"](pic,1,1,2,2,0,"top")')+'''
print(I["save"](pic,"out.png"))
var again = I["load"]("out.png")
'''+dump('I["read_rgba_region"](again,0,0,4,3,0,"top")')+'''
var tile_buf = I["read_rgba_region"](pic,1,1,2,2,0,"top")
print(I["write_rgba_region"](again,1,1,2,2,0,"top",tile_buf))
print(I["convert_color"](again,"linear-rgb"))
print(I["read_rgba_region"](again,0,0,1,1,0,"top"))
''',encoding="utf8")
    proc=subprocess.run([runtime,src],cwd=root,check=True,capture_output=True,text=True,timeout=30)
    expected=rows(pixels[9]+pixels[10]+bytes(4)+pixels[5]+pixels[6]+bytes(4))
    expected+=["真"]+["null"]*6+rows(top+bottom)+["真"]
    pixels[5:7]=[top[:4],top[4:]]; pixels[9:11]=[bottom[:4],bottom[4:]]
    expected+=rows(b"".join(pixels))+["真","真","null"]
    assert proc.stdout.splitlines()==expected and not proc.stderr,(proc.stdout,proc.stderr,expected)
    try:
        from PIL import Image
    except ImportError:
        print("SKIP optional independent Pillow PNG decoder")
    else:
        with Image.open(root/"out.png") as im:
            assert im.convert("RGBA").tobytes()==b"".join(pixels)
        print("PASS independent Pillow decode of all patched and untouched texels")
print("PASS padded and inverted RGBA tiles, straight alpha, bounds, typed input and PNG roundtrip")
