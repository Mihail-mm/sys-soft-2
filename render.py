from pathlib import Path
import subprocess
import sys

folder = Path(sys.argv[1]) if len(sys.argv) > 1 else Path("out")
graphs = sorted(folder.rglob("*.dot"))
if not graphs:
    raise SystemExit(f"No DOT files in {folder}")

for graph in graphs:
    svg = graph.with_suffix(".svg")
    subprocess.run(["dot", "-Tsvg", graph, "-o", svg], check=True)
    print(svg)
