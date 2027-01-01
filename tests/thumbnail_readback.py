"""Actual interpreter + Magick + optional actual GPU provider. Synthetic mosaic only."""
import json,os,shutil,subprocess,sys,tempfile
from pathlib import Path
runtime=Path(sys.argv[1]).resolve()
plugin=Path(__file__).resolve().parents[1]/"hajimu_image.hjp"
system=Path(sys.argv[2]).resolve() if len(sys.argv)>2 else None
render=Path(sys.argv[3]).resolve() if len(sys.argv)>3 else None
def quote(path):return json.dumps(str(path),ensure_ascii=False)
check='''function verify(ok,label):
    if not ok:
        print(label)
        exit(1)
    end
end
'''
gpu=''
if render:
    gpu=f'''
import {quote(render)} as E
E["オフスクリーン作成"](64,64)
var target=E["描画先作成"](64,48)
verify(target>0,"target")
verify(E["描画先開始"](target,0,0,0,0),"begin")
verify(E["矩形群塗潰"]([0,0,32,24,1,0,0,1, 32,0,32,24,0,1,0,0.5, 0,24,32,24,0,0,1,0.25, 32,24,32,24,1,1,0,1]),"draw")
verify(E["描画先終了"](),"end")
var raw=E["描画先画素"](target,0,0,64,48)
var buf=E["描画先共有RGBA"]({quote(system)},target,0,0,64,48)
verify(buf>0,"GPU owned")
var n=0
while n < 12288:
    verify(S["buffer_get"](buf,n)==raw[n],"GPU-vs-legacy byte")
    n=n+1
end
var pic=I["from_rgba_buffer"]({quote(system)},buf)
verify(pic>0,"GPU-to-Magick")
verify(S["buffer_close"](buf),"caller closes GPU handle")
var old=I["from_rgba"](64,48,raw)
verify(I["save"](pic,"actual.png") and I["save"](old,"old.png"),"save PNG")
verify(E["描画先共有RGBA"]({quote(system)},target,60,44,8,8)==null,"out of bounds")
E["ウィンドウ削除"]()
'''
else:
    gpu='var pic=I["create"](64,48,"#bb9933")\n'
if system:
    addon=f'''
var owned1=I["thumbnail_buffer"]({quote(system)},pic,32,32)
verify(owned1>0,"owned thumbnail")
var owned2=I["thumbnail_buffer"]({quote(system)},pic,32,32)
verify(owned2>owned1,"two independent outputs")
var old_thumb=I["clone"](pic)
verify(I["fit"](old_thumb,32,32),"old fit")
var old_rgba=I["to_rgba"](old_thumb)
var j=0
while j < len(old_rgba):
    verify(S["buffer_get"](owned1,j)==old_rgba[j] and S["buffer_get"](owned2,j)==old_rgba[j],"resize equivalence")
    j=j+1
end
var made=I["from_rgba_buffer"]({quote(system)},owned2)
verify(made>0,"second import")
verify(S["buffer_close"](owned2),"close caller output")
verify(I["save"](made,"thumb.png") and I["save"](old_thumb,"thumb-old.png"),"save thumbnail")
verify(I["close"](old_thumb) and I["close"](made),"image close")
var stats=I["thumbnail_stats"]()
verify(stats[0]==1 and stats[1]==3072 and stats[2]==1 and stats[3]==1,"cache exact counters")
var wrong=I["from_rgba_buffer"]({quote(system)},owned2)
verify(wrong==null,"closed buffer")
var bad=S["buffer_new"]("i32",4,"le")
verify(I["from_rgba_buffer"]({quote(system)},bad)==null,"wrong dtype")
verify(S["buffer_close"](bad),"bad closed")
var raw_bad=S["buffer_new"]("u8",16,"le")
var shaped_input=S["buffer_reshape"](raw_bad,[2,2,4])
var transposed_input=S["buffer_transpose"](shaped_input,[1,0,2])
verify(I["from_rgba_buffer"]({quote(system)},transposed_input)==null,"wrong stride")
verify(S["buffer_update"](raw_bad,0,[1,2,3,4]),"release rejected lease")
verify(S["buffer_close"](transposed_input) and S["buffer_close"](shaped_input) and S["buffer_close"](raw_bad),"release temp")
var first=S["buffer_get"](owned1,0)
verify(I["fill_rectangle"](pic,0,0,64,48,"#123456"),"edit source")
verify(I["thumbnail_stats"]()[0]==0,"mutation invalidates")
var changed=I["thumbnail_buffer"]({quote(system)},pic,32,32)
verify(S["buffer_get"](owned1,0)==first,"previous output still independent")
verify(S["buffer_get"](changed,0)==18,"new content")
verify(S["buffer_close"](owned1) and S["buffer_close"](changed),"close thumbnails")
'''
else:
    addon='var t=I["thumbnail_rgba"](pic,32,32)\nverify(len(t)==3072,"RGBA thumbnail")\n'
with tempfile.TemporaryDirectory() as td:
    root=Path(td)
    def run(code):
        p=root/"check.jp";p.write_text(code,encoding="utf-8")
        result=subprocess.run([runtime,p],cwd=root,capture_output=True,text=True,timeout=120)
        assert result.returncode==0 and "thumbnail: PASS" in result.stdout,(result.returncode,result.stdout,result.stderr)
        return result.stdout, result.stderr
    start=f'import {quote(plugin)} as I\n'+check
    if system: start+=f'verify(I["from_rgba_buffer"]({quote(system)},1)==null,"not imported")\nimport {quote(system)} as S\n' 
    script=start+gpu+addon+'''
verify(I["close"](pic),"close original")
verify(I["thumbnail_stats"]()[0]==0,"close evicts")
verify(I["thumbnail_clear"](),"reset")
var large=I["create"](1200,1200,"#345678")
var i=1024
while i > 1019:
    var data=I["thumbnail_rgba"](large,i,i)
    verify(len(data)==i*i*4,"large geometry")
    data=null
    i=i-1
end
verify(I["thumbnail_stats"]()[0]<=4 and I["thumbnail_stats"]()[1]<=16777216,"LRU resident budget")
verify(I["close"](large),"close large")
verify(I["thumbnail_stats"]()[0]==0,"cache bytes reclaimed")
var pic2=I["create"](4,4,"#123456")
i=1
while i <= 65:
    var data=I["thumbnail_rgba"](pic2,i,i)
    i=i+1
end
verify(I["thumbnail_stats"]()[0]==64,"entry bound")
verify(I["convert_color"](pic2,"linear-rgb"),"linear RGB")
verify(I["thumbnail_stats"]()[0]==0,"color invalidates")
var copy2=I["clone"](pic2)
verify(I["convert_color"](copy2,"srgb"),"old display conversion")
var direct=I["thumbnail_rgba"](pic2,4,4)
var reference=I["to_rgba"](copy2)
i=0
while i < 64:
    verify(direct[i]==reference[i],"RGB thumbnail conversion")
    i+=1
end
verify(I["close"](copy2),"color clone closed")
verify(I["set_dpi"](pic2,180,180),"DPI change")
verify(I["thumbnail_stats"]()[0]==0,"DPI invalidates")
verify(I["close"](pic2),"close")
verify(I["thumbnail_stats"]()[1]==0,"close all cached")
print("thumbnail: PASS")
'''
    stdout,stderr=run(script)
    if render:
        from PIL import Image
        with Image.open(root/"actual.png") as a,Image.open(root/"old.png") as b:
            got=a.convert("RGBA").tobytes()
            assert got==b.convert("RGBA").tobytes()
            expected=bytearray()
            for y in range(48):
                for x in range(64):
                    expected.extend((255,0,0,255) if x<32 and y<24 else
                                    (0,255,0,128) if x>=32 and y<24 else
                                    (0,0,255,64) if x<32 else (255,255,0,255))
            assert got==expected
        with Image.open(root/"thumb.png") as a,Image.open(root/"thumb-old.png") as b:
            assert a.size==(32,24) and a.convert("RGBA").tobytes()==b.convert("RGBA").tobytes()
        print("PASS independent PNG decode 12,288 GPU/source RGBA bytes, 3,072 fitted thumbnail bytes")
        if os.environ.get("THUMB_PROOF_DIR"):
            out=Path(os.environ["THUMB_PROOF_DIR"])
            out.mkdir(exist_ok=False)
            for name in ("actual.png","old.png","thumb.png","thumb-old.png"):
                shutil.copyfile(root/name,out/name)
    print("PASS: lease/typed layout, immutable thumbnail snapshots, mutation + close invalidation, 16MiB and 64-entry LRU limits")
