"""Builds props: python run.py <Category|Name,Name|all> [--draft] [--jobs N] [--sheet file.png]
--draft skips baking and export (fast look at the shape). A sheet shows, per row: 4 iso facings, front, top."""
import subprocess, sys, json, os, argparse, time
from PIL import Image, ImageDraw
HERE = os.path.dirname(os.path.abspath(__file__))
BLENDER = os.environ.get("BLENDER", r"C:/Program Files/Blender Foundation/Blender 5.0/blender.exe")
ap = argparse.ArgumentParser(); ap.add_argument("what"); ap.add_argument("--draft", action="store_true")
ap.add_argument("--jobs", type=int, default=2); ap.add_argument("--threads", type=int, default=2)
ap.add_argument("--materials", default="materials"); ap.add_argument("--sheet"); ap.add_argument("--out", default=HERE + "/out")
a = ap.parse_args()
spec = json.load(open(HERE + "/spec.json"))["props"]
names = list(spec) if a.what == "all" else [n for n in spec if spec[n]["category"] == a.what] or a.what.split(",")
t = time.time(); jobs = min(a.jobs, len(names)); procs = []
for i in range(jobs):
    cmd = [BLENDER, "-b", "--factory-startup", "--python-exit-code", "1", "--python", HERE + "/build.py", "--", ",".join(names[i::jobs]), "--threads", str(a.threads), "--materials", a.materials, "--out", a.out]
    procs.append(subprocess.Popen(cmd + (["--draft"] if a.draft else []), stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, encoding="utf-8", errors="replace"))
bad = 0
for p in procs:
    out = p.communicate()[0]; lines = [x[3:] for x in out.splitlines() if x.startswith("@@")]
    print("\n".join(lines) if lines else out[-2000:]); bad |= p.returncode
if a.sheet:
    tags = ["iso0", "iso1", "iso2", "iso3", "front", "top"]; w = 220
    im = Image.new("RGB", (w*6, (w+14)*len(names)), (20, 20, 24)); d = ImageDraw.Draw(im)
    for r, n in enumerate(names):
        d.text((4, r*(w+14)+1), n, fill=(255, 255, 255))
        for c, g in enumerate(tags):
            f = f"{a.out}/views/{n}_{g}.png"
            if os.path.exists(f): im.paste(Image.open(f).convert("RGB").resize((w, w)), (c*w, r*(w+14)+14))
    im.save(a.sheet)
print(f"{len(names)} props in {time.time()-t:.0f}s"); sys.exit(bad)
