"""Bench cold vs warm same owned output, equality outside timing."""
from pathlib import Path
import json,statistics,subprocess,sys,tempfile
rt,sp=map(lambda x:Path(x).resolve(),sys.argv[1:3])
im=Path(__file__).resolve().parents[1]/"hajimu_image.hjp"
q=lambda x:json.dumps(str(x),ensure_ascii=False)
code=f'''import {q(im)} as I
import {q(sp)} as S
var source=I["create"](1024,768,"#2876be")
I["fill_rectangle"](source,0,0,512,384,"#f08b30")
I["fill_rectangle"](source,512,384,512,384,"rgba(45,180,85,0.5)")
var n=0
while n < 33:
    I["thumbnail_clear"]()
    var start_time=S["monotonic_ms"]()
    var cold=I["thumbnail_buffer"]({q(sp)},source,128,128)
    print(S["monotonic_ms"]()-start_time)
    start_time=S["monotonic_ms"]()
    var warm=I["thumbnail_buffer"]({q(sp)},source,128,128)
    print(S["monotonic_ms"]()-start_time)
    if cold==null or warm==null:
        exit(1)
    end
    if n==0 or n==32:
        var k=0
        while k < 49152:
            if S["buffer_get"](cold,k)!=S["buffer_get"](warm,k):
                exit(1)
            end
            k=k+1
        end
    end
    S["buffer_close"](cold)
    S["buffer_close"](warm)
    n=n+1
end
I["close"](source)
'''
with tempfile.TemporaryDirectory() as td:
    f=Path(td)/"bench.jp";f.write_text(code,encoding="utf8")
    p=subprocess.run([rt,f],capture_output=True,text=True,check=True,timeout=120)
rows=[float(s) for s in p.stdout.splitlines()]
assert len(rows)==66
c=sorted(rows[4::2]);w=sorted(rows[5::2])
print(json.dumps(dict(source=[1024,768],output=[128,96],runs=len(c),confirmedBytes=49152*2,
         coldP50ms=statistics.median(c),warmP50ms=statistics.median(w),coldP95ms=c[29],warmP95ms=w[29])))
