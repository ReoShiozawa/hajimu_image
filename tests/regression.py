"""はじむ v1.5.2 の公開 API を一時ディレクトリでテストする。"""
import pathlib
import subprocess
import sys
import textwrap
import tempfile
ROOT = pathlib.Path(__file__).resolve().parents[1]
RUNTIME = pathlib.Path(sys.argv[1]).resolve()
PLUGIN = pathlib.Path(sys.argv[2]).resolve() if len(sys.argv) > 2 else ROOT / "hajimu_image.hjp"


def run(cwd, source, expected, *, env=None):
    program = cwd / "regression.jp"
    program.write_text(f'取り込む "{PLUGIN.as_posix()}" として P\n' + textwrap.dedent(source), encoding="utf-8")
    r = subprocess.run([RUNTIME, program], cwd=cwd, env=env,
                       capture_output=True, encoding="utf-8", timeout=60)
    assert not r.returncode and r.stdout.splitlines() == expected, (r.stdout, r.stderr, expected)


with tempfile.TemporaryDirectory() as tmp:
    d = pathlib.Path(tmp)
    # A leading @, percent escapes and markup must all be ordinary glyphs.
    for contents in ("", "X"*200):
        (d/"secret.txt").write_text(contents)
        run(d, """
        var pic=P["create"](320,48,"white")
        print(P["文字描画"](pic,0,0,"@secret.txt",20,"black"))
        print(P["draw_text"](pic,140,0,"%w<b>日本</b>",16,"red"))
        var buf=P["to_rgba"](pic)
        var left=0
        var right=0
        var i=0
        while i<len(buf):
            if buf[i]<255:
                left+=1
            end
            if buf[i+1]<buf[i]:
                right+=1
            end
            i+=4
        end
        print(left>0)
        print(right>0)
        print(P["save"](pic,"text.png"))
        P["close"](pic)
        """, ["真"]*5)
        # Compare raw pixels rather than PNG timestamps.
        (d/"text.png").rename(d/("full.png" if contents else "empty.png"))
    run(d, """
    var pic=P["load"]("full.png")
    var other=P["load"]("empty.png")
    var a=P["to_rgba"](pic)
    var b=P["to_rgba"](other)
    var i=0
    var diff=0
    while i<len(a):
        if a[i]!=b[i]:
            diff+=1
        end
        i+=1
    end
    print(diff)
    P["close"](pic)
    P["close"](other)
    """, ["0"])
    run(d, """
    var pic=P["create"](30,20,"red")
    print(P["任意回転"](pic,-35.5,"none"))
    var dims=P["size"](pic)
    print(dims[0]>30)
    print(dims[1]>20)
    print(P["pixel"](pic,0,0)[3])
    P["close"](pic)
    var ramp=P["from_rgba"](2,1,[80,80,80,255,190,190,190,255])
    print(P["二値化"](ramp,127))
    print(P["to_rgba"](ramp)[0])
    print(P["to_rgba"](ramp)[4])
    P["close"](ramp)
    var gray=P["create"](12,12,"#808080")
    print(P["convert_color"](gray,"linear-rgb"))
    print(P["pixel"](gray,0,0)[0])
    print(P["色空間変換"](gray,"sRGB"))
    print(P["pixel"](gray,0,0)[0])
    P["fill_rectangle"](gray,6,0,6,12,"white")
    print(P["輪郭抽出"](gray,1))
    print(P["pixel"](gray,6,5)[0]>P["pixel"](gray,9,5)[0])
    P["close"](gray)
    """, ["真","真","真","0","真","0","255","真","55","真","128","真","真"])
    for call in ['"draw_text"](pic,0,0,"a",0,"red")','"edge"](pic,11)',
                 '"threshold"](pic,-1)','"convert_color"](pic,"unknown")',
                 '"rotate_free"](pic,45,"not-a-color")','"rotate"](pic,45)']:
        run(d, f'''
        var pic=P["create"](4,4,"red")
        P[{call}
        print(P["last_error"]()!="")
        print(P["size"](pic))
        P["close"](pic)
        ''', ["真","[4, 4]"])
    run(d, """
    var pic=P["画素配列作成"](2,1,[1,2,3,128,255,0,0,255])
    var buf=P["to_rgba"](pic)
    print(len(buf))
    var other=P["from_rgba"](2,1,buf)
    var png=P["配列保存"](other,"PNG")
    P["閉じる"](other)
    var decoded=P["load_bytes"](png)
    print(P["画素"](decoded,0,0))
    print(P["画素配列"](decoded)[4])
    var jpeg=P["encode_quality"](pic,"jpg",85)
    var photo=P["配列読込"](jpeg)
    print(P["size"](photo))
    P["close"](pic)
    P["close"](photo)
    P["close"](decoded)
    """, ["8","[1, 2, 3, 128]","255","[2, 1]"])
    run(d, """
    var pic=P["create"](32,32,"white")
    P["grayscale"](pic)
    print(P["塗り矩形"](pic,1,1,8,8,"red"))
    print(P["line"](pic,0,11,30,11,"blue",2))
    print(P["矩形"](pic,1,15,8,9,"black",2))
    print(P["circle"](pic,20,20,8,"blue",2))
    print(P["塗り円"](pic,20,20,4,"red"))
    print(P["pixel"](pic,3,3))
    print(P["pixel"](pic,4,11))
    print(P["pixel"](pic,1,18))
    print(P["pixel"](pic,20,20))
    print(P["pixel"](pic,28,20))
    P["close"](pic)
    """, ["真"]*5+["[255, 0, 0, 255]","[0, 0, 255, 255]","[0, 0, 0, 255]",
                   "[255, 0, 0, 255]","[0, 0, 255, 255]"])
    for call in ['"from_rgba"](1,1,[1,2,3])','"from_rgba"](1,1,[0,0,0,256])',
                 '"配列読込"]([1,2,3])','"line"](pic,1,1,3,2,"red",1)',
                 '"encode"](pic,"gif")','"円"](pic,1,1,1,"red",0)']:
        run(d, f'''
        var pic=P["作成"](3,3,"white")
        P[{call}
        print(P["エラー"]()!="")
        print(P["close"](pic))
        ''', ["真","真"])
    # 自作の4x4の赤一色、印刷用の4チャネルJPEG。実写を使わない。
    # 作成: magick -size 4x4 xc:red -colorspace CMYK -quality 100 red-cmyk.jpg
    from shutil import copyfile
    copyfile(ROOT / "tests" / "red-cmyk.jpg", d / "cmyk.jpg")
    run(d, """
    var pic = P["load"]("cmyk.jpg")
    var rgba = P["pixel"](pic,1,1)
    print(rgba[0]>245)
    print(rgba[1]<10)
    print(rgba[2]<10)
    P["grayscale"](pic)
    print(P["set_pixel"](pic,1,1,"red"))
    print(P["pixel"](pic,1,1))
    print(P["save"](pic,"out.png"))
    var loaded=P["load"]("out.png")
    print(P["pixel"](loaded,1,1))
    P["close"](pic)
    P["close"](loaded)
    """, ["真"] * 4 + ["[255, 0, 0, 255]", "真", "[255, 0, 0, 255]"])
print("PASS public API regressions")
