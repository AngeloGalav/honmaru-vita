"""honmaru's two guards on this repository: its tree check (no game data, no decompiler output) and its search for the program's own code.
Usage: python3 -I tools/check.py <disc image>      exit 0: clean"""
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TOOLS = os.path.join(ROOT, "honmaru", "tools")
OURS = re.compile(r"^vita/sce_sys/[\w./]+\.png: binary file$")  # the pictures of the console's home screen, drawn by tools/livearea.py

tree = subprocess.run([sys.executable, "-I", os.path.join(TOOLS, "check_tree.py"), ROOT], capture_output=True, text=True)
found = [l for l in tree.stdout.splitlines() if not l.startswith("check_tree:") and not OURS.match(l)]
if tree.returncode not in (0, 3):
    sys.exit(tree.stderr)
code = subprocess.run([sys.executable, "-I", os.path.join(TOOLS, "check_program_code.py"), ROOT, sys.argv[1]], capture_output=True, text=True)
if code.returncode:
    found += (code.stdout + code.stderr).splitlines()
print("\n".join(found + ["check: %d finding(s)" % len(found)]))
sys.exit(1 if found else 0)
