#!/usr/bin/env python3
"""Make Night Shift's generated sources from the pinned browser reference.

  prepare.py OUT

VIOLET_NIGHT_SHIFT names the captured reference folder. OUT gets:
  sim-mac.s, sim-phone.s  the game's own C with its pixel loops replaced by draw.h, compiled with the
                          reference's exact settings so every number matches the browser's WebAssembly
  art-mac.s, art-phone.s  the building kit, compiled the same way: how many bricks a wall gets hangs on the last bit
  art.h                   the ink wash, for bake.c
  cast.h                  the character meshes"""
import hashlib
import os
from pathlib import Path
import re
import subprocess as sp
import sys

HERE = Path(__file__).resolve().parent
SCRATCH = Path(os.environ.get("VIOLET_SCRATCH", Path.home() / ".gemini/antigravity/scratch"))
REFERENCE = Path(os.environ.get("VIOLET_NIGHT_SHIFT", SCRATCH / "VioletOS-w4-memory-trial/clock-evidence/arr-sampling/exp-test/claude-launch/ports/night-shift/reference"))
CLANG = Path(os.environ.get("VIOLET_AGENT_APP", "/Applications/Violet Agent.app")) / "Contents/Resources/toolchain/bin/clang"
SOURCES = ["engine.c", "vectors.h", "building.h", "acoustics.h", "plans.h", "play.h", "effects.h", "patrols.h", "action.h", "actors.h",
           "parts.h", "cast.h", "strides.h", "pose.h", "render.h", "print.h", "impression.h", "hud.h", "letters.h", "tally.h", "audio.h", "foley.h"]
PINNED = "af1b2f556e7cf0abefd69c0ac0ef8cf9903520ab758a3c2749d08ee8d20f2eaf"  # sha256 over the hashes of the files above


def function(text, name):
    """The span of a top-level definition, and where its body starts."""
    m = re.search(rf"^(?:static |inline )*[\w*]+ ?\*?{name}\([^;{{]*\)\{{", text, re.M)
    if not m:
        raise SystemExit(f"reference has no function {name}")
    depth, at = 1, m.end()
    while depth:
        depth += {"{": 1, "}": -1}.get(text[at], 0)
        at += 1
    return m.start(), m.end() - 1, at


def cut(text, *names, declare=False):
    for name in names:
        start, body, end = function(text, name)
        text = text[:start] + (text[start:body].replace("inline ", "") + ";" if declare else "") + text[end:]
    return text


def swap(text, *pairs):
    for old, new in pairs:
        if text.count(old) != 1:
            raise SystemExit(f"reference changed: {old[:60]!r} found {text.count(old)} times")
        text = text.replace(old, new)
    return text


def between(text, first, last, new):
    a = text.index(first)
    return text[:a] + new + text[text.index(last, a):]


def whole(text, skip=()):
    """The program as one text, like its own unity build."""
    return re.sub(r'^#include "(\w+\.h)"\n', lambda m: "" if m[1] in skip else whole((REFERENCE / "source" / m[1]).read_text() + "\n", skip), text, flags=re.M)


def rules():
    text = whole((REFERENCE / "source/engine.c").read_text(), ("cast.h", "print.h", "impression.h"))
    text = between(text, "void* memset(", "#else\n", "#define memset __builtin_memset\n#define memcpy __builtin_memcpy\n")
    # No picture in memory: every pixel loop goes, and draw.h records what it would have drawn.
    text = swap(text, ("static U scene[MW*MH],frame[LIM];\nstatic int16_t alt[MW*MH],dep[LIM];\n", ""), ("static int16_t surfaceDepth[LIM];\n", ""),
                ("memset(scene,0,sizeof scene);memset(alt,0,sizeof alt);", ""), (" illuminate();baking=0;", " baking=0;"),
                ("static U albedo[LIM];\nstatic uint8_t material[LIM],partID;\n", ""))
    text = between(text, " Screen p=project(Q(r,y+h,b)),a=delta(project(Q(l", " if( h>.025f){", "")
    text = between(text, "typedef struct {int16_t x,y,z;int8_t nx,ny,nz;} Weighted;", "static const int16_t motion[2]", "")
    text = cut(text, "illuminate", "vertex", "tri", "place", "direction", "skin", "sides", "sweep", "taper", "oval", "torch", "line3", "weather", "pairBlend",
               "drawScene", "tapRipples", "showSelection", "pixels")
    text = cut(text, "quad", "penumbra", "glow", "stamp", declare=True)
    text = between(text, "static Vertex meshBuffer[2400];", "static void castShadows(Actor*g);", "")
    # The rest of drawPerformer drew meshes and the things in each hand.
    text = between(text, " if(guard){SKIN(uniform);}", "#ifdef POSE_CHECK", " equip(g,id,q,ahead,side,up);\n}\n")
    text = swap(text, ("static void drawPerformer(Actor*g,int id){", "static void equip(Actor*,int,Performance*,Vec,Vec,Vec);\nstatic void drawPerformer(Actor*g,int id){"))
    text = swap(text, ("  fill=.427f;\n", "  fill=.427f;doorway();\n"), ("static void joinery(void){", "static void doorway(void);\nstatic void gate(float);\nstatic void joinery(void){"),
                ("  float w=1.167f*(1-gap);\n", "  float w=1.167f*(1-gap);gate(w);\n"))
    # The next floor's path graph takes milliseconds and nobody walks before the lift has arrived: spread it over the ride.
    text = swap(text, ("static void navigation(void){\n numNodes=0;\n for(int i=0;i<nr;i++)for(int k=0;k<4;k++){", "static int surveyed;\n"
                       "static void navigation(int until){\n if(surveyed>nr)return;\n for(int i=surveyed;i<nr&&i<until;i++)for(int k=0;k<4;k++){"),
                (" int q[NODES],head=0,tail=0;\n", " surveyed=until;if(until<=nr)return;\n int q[NODES],head=0,tail=0;\n"),
                ("build(floor);navigation();", "build(floor);numNodes=surveyed=0;if(mode!=UP)navigation(nr+1);"),
                (" if(t>=2.45f&&t-dt<2.45f){sound(DING", " if(arriving)navigation(t>=3.73f?nr+1:surveyed+2);\n if(t>=2.45f&&t-dt<2.45f){sound(DING"))
    # A path only asks whether a wall is in the way, thousands of times for a tap on nowhere: stop at the first one, and try the last one first.
    a, b = text.index("static int reachable(V v){"), text.index("static void guard(V a")
    text = text[:a] + """static int passes(V a,V b){
 static int wall;
 V u=sub(b,a);
 float invx=absf(u.x)<.000001f?1e8f:1/u.x,invz=absf(u.z)<.000001f?1e8f:1/u.z;
 if(wall>=nr)wall=0;
 for(int n=-1;n<nr;n++){
  int i=n<0?wall:n;Rect r=obs[i];
  float x1=(r.l-BODY-a.x)*invx,x2=(r.r+BODY-a.x)*invx;
  float z1=(r.t-BODY-a.z)*invz,z2=(r.b+BODY-a.z)*invz;
  float t=max(min(x1,x2),min(z1,z2)),b=min(max(x1,x2),max(z1,z2));
  if(t<=b&&b>=0&&t<=.9999f){wall=i;return 0;}
 }
 return 1;
}
""" + re.sub(r"\bclear\((.*?),BODY,0\)", r"passes(\1)", text[a:b]) + text[b:]
    return f'/* Generated by prepare.py from the pinned reference. */\n{text}\n#include "draw.h"\n'


def art():
    text = (REFERENCE / "source/engine.c").read_text()
    text = text[:text.index('#include "vectors.h"')] + '/* KIT */\n#include "building.h"\n'
    text = whole(text)
    text = swap(text, ("#define SC 44\n#define MW 2272\n#define MH 1856\n", "#define SC 88\n#define MW 4544\n#define MH 3712\n"),
                ("static U scene[MW*MH],frame[LIM];\nstatic int16_t alt[MW*MH],dep[LIM];\n", ""), ("static int16_t surfaceDepth[LIM];\n", ""),
                ("memset(scene,0,sizeof scene);memset(alt,0,sizeof alt);", ""), (" illuminate();baking=0;", " baking=0;"),
                # Tiles are shaded alone, several at a time: positions come from the caller, not from one big picture.
                ("static U press(U pigment,", "static U press(const U*scene,const int16_t*alt,int level,int K,U pigment,"),
                ("hash((U)k*0x9e3779b9u)", "hash((U)K*0x9e3779b9u)"),
                (" int side=k%MW;\n if(side&&side+1<MW&&k+MW<MW*MH&&k>=MW){", " {"), ("k+MW*2+2<MW*MH&&", ""),
                ("static inline U moon(U c,int type,float close,int h){", "static inline U moon(const U tintTable[3][256],int level,U c,int type,int h){"),
                # The light around the agent is the only part of the night tone that moves. The shader multiplies it in.
                (" float near=.89f*(.739f+.373f*close);\n", " float near=1;\n"), ("h<8204?6.f:0", "h<8204?7.3f:0"))
    a, _, b = function(text, "press")
    text = text[:a] + re.sub(r"\bMW\b", "STEP", text[a:b]) + text[b:]
    text = cut(text, "illuminate")
    text = cut(text, "quad", declare=True)
    kit = text.index('/* KIT */')
    head = "/* Generated by prepare.py from the pinned reference. */\n"
    return head + cut(text[:kit], "box").replace("static void quad(Screen p,Screen u,Screen v,U c);\n", "") + "#define LIT 0x8000000\n", head + cut(text, "press") + '\n#include "kit.h"\n'


def put(path, text):
    if not path.exists() or path.read_text() != text:
        path.write_text(text)
        return True


def compile_exact(out, name, needs):
    """harness/exact.sh of the reference: optimise as wasm32, drop the fast-math permissions, then only select instructions."""
    def run(*cmd):
        sp.run([str(c) for c in cmd], check=True)
    inputs = b"".join(p.read_bytes() for p in (out / f"{name}.c", *(HERE / n for n in needs), Path(__file__)))
    key, stamp = hashlib.sha256(inputs).hexdigest(), out / f"{name}.txt"
    if stamp.exists() and stamp.read_text() == key:
        return
    ir = out / f"{name}.ll"
    run(CLANG, "-target", "wasm32", "-ffreestanding", "-fno-builtin", "-O3", "-ffast-math", "-fno-math-errno", "-fno-strict-aliasing", "-fwrapv",
        f"-I{HERE}", "-S", "-emit-llvm", out / f"{name}.c", "-o", ir)
    s = ir.read_text()
    s = re.sub(r"^target (datalayout|triple).*\n", "", s, flags=re.M)
    s = re.sub(r"\b(fadd|fsub|fmul|fdiv|fneg|fcmp|call|select|phi|frem|fptrunc|fpext)\b((?: (?:fast|nnan|ninf|nsz|arcp|contract|afn|reassoc)\b)+)", r"\1", s)
    drop = r'"(target-cpu|target-features|no-infs-fp-math|no-nans-fp-math|no-signed-zeros-fp-math|unsafe-fp-math|approx-func-fp-math|wasm[^"]*)"="[^"]*"'
    s = re.sub(r"^attributes #(\d+) = \{([^}]*)\}", lambda m: f"attributes #{m[1]} = {{{re.sub(drop, '', m[2])}}}", s, flags=re.M)
    ir.write_text(s)
    for host, target in (("mac", ["--target=arm64-apple-macos14"]), ("phone", ["--target=aarch64-linux-musl", "-mcpu=cortex-a53", "-mno-outline-atomics", "-fPIE"])):
        run(CLANG, *target, "-O1", "-ffp-contract=off", "-S", ir, "-o", out / f"{name}-{host}.s")
    put(out / f"{name}.S", f'#ifdef __APPLE__\n#include "{name}-mac.s"\n#else\n#include "{name}-phone.s"\n#endif\n')
    stamp.write_text(key)


def main():
    out = Path(sys.argv[1])
    digest = hashlib.sha256(b"".join(hashlib.sha256((REFERENCE / "source" / n).read_bytes()).digest() for n in SOURCES)).hexdigest()
    if digest != PINNED:
        raise SystemExit(f"the reference is not the pinned one: {digest}")
    put(out / "sim.c", rules())
    wash, kit = art()
    put(out / "art.h", wash)
    put(out / "art.c", kit)
    put(out / "cast.h", (REFERENCE / "source/cast.h").read_text())
    (floor, frames), *events = (line.split() for line in (REFERENCE / "build/hard.txt").read_text().splitlines() if line.strip())
    put(out / "demo.h", f"enum {{ DEMO_FLOOR = {floor}, DEMO_FRAMES = {frames}, DEMO_EVENTS = {len(events)} }};\n"
        "static const struct { short frame, kind; float x, y; } demo_events[] = {\n" + "".join(f"  {{{f}, {k}, {x}, {y}}},\n" for f, k, x, y in events) + "};\n")
    compile_exact(out, "sim", ("draw.h", "view.h"))
    compile_exact(out, "art", ("kit.h",))


if __name__ == "__main__":
    main()
