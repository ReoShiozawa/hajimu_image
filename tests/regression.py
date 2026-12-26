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
