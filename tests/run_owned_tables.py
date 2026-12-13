"""Run the fixture with licensed local game data. No assets are written or redistributed."""
import argparse
import os
from pathlib import Path
import subprocess
import sys

PROJECT = Path(__file__).resolve().parents[1]
ROOT = PROJECT.parents[1]
sys.path.insert(0, str(ROOT / "tools" / "endemic_names"))
import mhw_chunk

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("chunk_dir", type=Path)
    args = parser.parse_args()
    leaves = ("em104_limit_break.em104lb", "em104_wp_custom.em104wcd", "em104_wp_upgrade.em104wud")
    import re
    all_resources = mhw_chunk.collect(str(args.chunk_dir), "(?:" + "|".join(re.escape(leaf) for leaf in leaves) + ")$")
    by_leaf = {entry[0].replace(chr(92), "/").split("/")[-1].lower(): entry for entry in all_resources.values()}
    raw = []
    for leaf in leaves:
        _, reader, offset, size = by_leaf[leaf]
        raw.append(reader.read(offset, size))
    env = dict(os.environ)
    env.setdefault("MHW_TEXT_BIN", str(ROOT / "mhw_semantic" / "index_final" / "text_1523.bin"))
    subprocess.run([str(PROJECT / "build" / "test_awakening.exe"), "--owned-tables"], cwd=PROJECT, env=env, input=b"".join(raw), timeout=60, check=True)

if __name__ == "__main__":
    main()
