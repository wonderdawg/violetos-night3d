#!/usr/bin/env python3
"""Compares the built game with every held picture and sound of the pinned reference.
  compare.py OUT           OUT is the folder `kit.py mac . OUT` built. Results go to OUT/compare.
The pinned pictures end below the status icons and miss some short moments. So the reference's own full720 program is built again into
OUT/tall, drawing 72 more rows above the same picture, and frames.mjs draws every held frame with it, once, in a few minutes. Its rows
below the icons are checked against the pinned pictures; those behind the icons are the reference for ours. More moments: all four lift
rides, lamps behind doors, blood in front of the agent, lines and flat cuts in torch light.
Four runs of each session: `plain`, the art as the reference's full720 pictures have it; `page`, as shipped, with the page's
brightness; `whole`, as shipped but with people and ink drawn over the whole screen, to prove the shipped masks miss nothing;
`blind`, without drawing, as the reference recorded its sound. Drawing decides where a tap during a hit lands, so it can change a sound."""
import os, re, shutil, subprocess as sp, sys, wave
from concurrent.futures import ThreadPoolExecutor as Pool
from pathlib import Path
import numpy as np
from PIL import Image
from prepare import CLANG, REFERENCE, swap

SESSIONS = "contract", "hard", "loss"
LOOKS = {"plain": {"NIGHT_PLAIN": "1"}, "page": {}, "whole": {"NIGHT_EVERYWHERE": "1"}, "blind": {"NIGHT_BLIND": "1"}}
FULL = REFERENCE / "run1/full720"
ICONS = 72  # rows
span = lambda a, b, step=1: list(range(a, b + 1, step))
MORE = {"contract": [635, *span(996, 1016), *span(1040, 1057), 1578, 1660, *span(1978, 1997), *span(2021, 2037), *span(3320, 3338), *span(3362, 3378), 3792,
                     *span(4352, 4370), *span(4394, 4410), 5679, 5700, 5710, 5725],
        "hard": [*span(596, 625), 703, 719], "loss": [362, 560, 950]}


def pixels(path):
    return np.asarray(Image.open(path).convert("RGB")).astype(np.int16)


def held(session, out):
    shots = {int(re.search(r"_f(\d+)$", p.stem)[1]): p for p in (FULL / session).glob("*.png")}
    if session == "hard":
        for p in (FULL / "hard/motion").glob("*.png"):
            shots.setdefault(int(p.stem[1:]), p)
    for f in MORE[session]:
        shots.setdefault(f, tall(out, session, f))
    return dict(sorted(shots.items()))


def tall(out, session, frame):
    return out / "tall" / session / f"{frame:05d}.ppm"


def build_tall(out):
    """As the reference's harness/build_hd.sh does, from a copy whose picture begins 72 rows higher; camera, lettering, grain and vignette stay."""
    src, wasm = out / "tall/source", out / "tall/tall.wasm"
    shutil.rmtree(src, ignore_errors=True)
    shutil.copytree(REFERENCE / "source-hd", src)
    edits = {
        "engine.c": (("static int W=1024,H=552,level;", "static int W=1024,H=552,up,level;"), ("return H*.5f+(sy(", "return (H+up)*.5f+(sy("),
                     (" W=w*2;H=h*2;zoom=z*2;", " W=w*2;H=h*2+72;up=72;zoom=z*2;"), (" W=w;H=h;zoom=z;", " W=w;H=h;up=0;zoom=z;"), (" W=w*2;H=h*2;\n", " W=w*2;H=h*2+72;\n")),
        "hud.h": (("frame[j*W*2+i]=c", "frame[(j+72)*W*2+i]=c"),),
        "impression.h": (("ih=2.f/H;", "ih=2.f/(H-up);"), ("float v=sq(y*ih-1);", "float v=sq((y-up)*ih-1);"), ("(y*ih-1)*source.z", "((y-up)*ih-1)*source.z"), ("hash((U)k*", "hash((U)(k-up*W)*")),
    }
    for name, pairs in edits.items():
        (src / name).write_text(swap((src / name).read_text(), *pairs))
    render = (src / "render.h").read_text()
    (src / "render.h").write_text(re.sub(r"\bH\*(f\*)?\.5f", r"(H+up)*\1.5f", render))
    sp.run([CLANG, "-target", "wasm32", "-ffreestanding", "-fno-builtin", "-O3", "-ffast-math", "-fno-math-errno", "-fno-strict-aliasing", "-fwrapv", "-DBAKE=2", "-c", "engine.c", "-o", "tall.o"], cwd=src, check=True)
    names = "boot restore advance pixels contact size density pauseGame togglePause toggleSound status audio".split()
    sp.run([CLANG.with_name("lld"), "-flavor", "wasm", "--no-entry", "--strip-all", "--export-memory", *(f"--export={n}" for n in names), src / "tall.o", "-o", wasm, f"--Map={wasm}.map"], check=True)
    return wasm


def play(out, look, session):
    folder = out / "compare" / look / session
    folder.mkdir(parents=True, exist_ok=True)
    build = REFERENCE / "build" / session
    r = sp.run([out / "run", f"{build}.txt", f"{build}.state", folder, *map(str, held(session, out))], env={**os.environ, **LOOKS[look]}, capture_output=True, text=True)
    if r.returncode:
        raise SystemExit(f"{session} {look}: {r.stdout}{r.stderr}")
    return r.stdout


def measure(job):
    """One held picture: difference from full720, change since the last motion picture on both sides, brightness against the page."""
    out, session, frame, path = job
    name, at = f"{session}/{frame:05d}.ppm", out / "compare"
    whole, plain, page = pixels(tall(out, session, frame)), pixels(at / "plain" / name), pixels(at / "page" / name)
    mask = int((np.abs(page - pixels(at / "whole" / name)) > 3).any(2).sum())
    top = np.abs(plain[:ICONS] - whole[:ICONS])
    want, plain, page = pixels(path)[-1528:], plain[ICONS:], page[ICONS:]
    same = int((whole[ICONS:] != want).any(2).sum())
    d = np.abs(plain - want)
    coarse = REFERENCE / "run1/raster360" / session / path.name
    if path.parent.name == "motion":
        coarse = coarse.parent / "motion" / path.name
    soft = lambda a, n=4: a[: a.shape[0] // n * n].reshape(-1, n, a.shape[1] // n, n, 3).mean((1, 3))
    local = np.abs(soft(plain - whole[ICONS:], 8)).max(2)  # averages hide a small part drawn wrong; a lamp behind the icons shines below them, which only the taller reference has
    y, x = np.unravel_index(local.argmax(), local.shape)
    before = path.parent.name == "motion" and path.with_name(f"f{frame - 3:04d}.png")
    moved = None
    if before and before.exists():
        moved = np.abs(soft(want - pixels(before)) - soft(plain - pixels(at / "plain" / f"{session}/{frame - 3:05d}.ppm")[ICONS:])).mean(), np.abs(want - pixels(before)).mean()
    return dict(session=session, frame=frame, name=path.stem, mean=d.mean(), far=(d.max(2) > 24).mean() * 100, soft=np.abs(soft(plain - want)).mean(), local=local.max(), at=(int(x) * 8, int(y) * 8), moved=moved,
                page=page.mean() - pixels(coarse).mean() if coarse.exists() else None, full=want.mean() - pixels(coarse).mean() if coarse.exists() else None,
                mask=mask, same=same, top=top.mean(), top_far=(top.max(2) > 24).mean() * 100, top_soft=np.abs(soft(pixels(at / "plain" / name)[:ICONS] - whole[:ICONS])).mean())


def sound(out, session):
    with wave.open(str(REFERENCE / "sound" / f"{session}.wav")) as w:
        want = np.frombuffer(w.readframes(w.getnframes()), np.int16).astype(int)
    said = []
    for look, name in (("blind", "not drawing"), ("page", "drawing")):
        ours = np.fromfile(out / "compare" / look / session / "sound.pcm", np.int16).astype(int)
        d = np.abs(want - ours) if len(want) == len(ours) else np.array([32767])
        said.append(f"{name}, {(d != 0).sum()} differ (by at most {d.max()} of 32767)")
    return f"sound {session}, {len(want)} samples: " + "; ".join(said)


def main():
    out = Path(sys.argv[1]).resolve()
    missing = [s for s in SESSIONS if not all(tall(out, s, f).exists() for f in held(s, out))]
    wasm = missing and build_tall(out)
    drawing = [sp.Popen(["node", Path(__file__).with_name("frames.mjs"), REFERENCE, wasm, s, out / "tall", *map(str, held(s, out))]) for s in missing]
    if any(p.wait() for p in drawing):
        raise SystemExit("cannot draw the taller reference pictures")
    with Pool(4) as pool:
        said = dict(zip([(l, s) for l in LOOKS for s in SESSIONS], pool.map(lambda a: play(out, *a), [(l, s) for l in LOOKS for s in SESSIONS])))
        rows = list(pool.map(measure, [(out, s, f, p) for s in SESSIONS for f, p in held(s, out).items()]))
    for s in SESSIONS:
        print(f"{s}: {said['page', s].splitlines()[0]}\n{sound(out, s)}")
    with open(out / "compare/pictures.txt", "w") as f:
        for r in rows:
            f.write("{session} {frame} {name}: mean {mean:.2f} far {far:.2f}% soft {soft:.2f} worst 8x8 {local:.0f} at {at} masks {mask} behind the icons: mean {top:.2f} far {top_far:.2f}% soft {top_soft:.2f} reference below them differs in {same}".format(**r) + (f" page {r['page']:+.2f}" if r["page"] is not None else "") + "\n")
    for title, part in (("held pictures", [r for r in rows if "_f" in r["name"]]), ("motion pictures", [r for r in rows if re.fullmatch(r"f\d+", r["name"])]),
                        ("more pictures", [r for r in rows if r["name"].isdigit()])):
        v = {k: [r[k] for r in part if r[k] is not None] for k in ("mean", "far", "soft", "page", "full", "mask", "same", "top", "top_far", "top_soft")}
        worst = max(part, key=lambda r: r["mean"])
        print(f"{len(part)} {title}, against full720: mean difference {np.mean(v['mean']):.2f} of 255 (worst {worst['mean']:.2f}, {worst['session']} frame {worst['frame']}); "
              f"pixels more than 24 away {np.mean(v['far']):.2f}% (worst {max(v['far']):.2f}%); averaged over 4x4 {np.mean(v['soft']):.2f}")
        high = max(part, key=lambda r: r["top"])
        print(f"  behind the icons: mean difference {np.mean(v['top']):.2f} (worst {high['top']:.2f}, {high['session']} frame {high['frame']}); more than 24 away {np.mean(v['top_far']):.2f}% (worst {max(v['top_far']):.2f}%); "
              f"averaged over 4x4 {np.mean(v['top_soft']):.2f}. Pixels below them where the taller reference is not the pinned one: {sum(v['same'])}")
        print(f"  pixels the masks change by more than 3: {sum(v['mask'])}")
        if v["page"]:
            print(f"  brightness against the page: ours {np.mean(v['page']):+.2f} (widest {max(v['page'], key=abs):+.2f}), full720 {np.mean(v['full']):+.2f}")
    print("largest differences of an 8x8 block:", "; ".join("{local:.0f} {session} {frame} at {at}".format(**r) for r in sorted(rows, key=lambda r: -r["local"])[:8]))
    moved = np.array([r["moved"] for r in rows if r["moved"]])
    print(f"motion, {len(moved)} steps of 3 frames: the picture changes by {moved[:, 1].mean():.2f} a step; ours changes the same within {moved[:, 0].mean():.2f} (worst {moved[:, 0].max():.2f}), averaged over 4x4")


if __name__ == "__main__":
    main()
