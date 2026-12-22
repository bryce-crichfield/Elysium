"""python run_char.py <Name> [--draft] [--view turn,poses,head,game] [--out dir] [--threads N]
Builds one character from characters/<module>.py (lower-case name). --draft: no bake, no export.
Views: turn (bind pose, then idle from the game's angles), poses (5 moments of every clip, one clip per row), head, game (actual size on screen)."""
import subprocess, sys, os
HERE = os.path.dirname(os.path.abspath(__file__)); BLENDER = os.environ.get("BLENDER", r"C:/Program Files/Blender Foundation/Blender 5.0/blender.exe")
name = sys.argv[1]; p = subprocess.run([BLENDER, "-b", "--factory-startup", "--python-exit-code", "1", "--python", HERE + "/build_char.py", "--", name, name.lower()] + sys.argv[2:], capture_output=True, text=True, encoding="utf-8", errors="replace")
out = [l[3:] for l in p.stdout.splitlines() if l.startswith("@@")]; print("\n".join(out) or (p.stdout+p.stderr)[-2500:]); sys.exit(p.returncode)
