#!/usr/bin/env python3
"""Regenerate the embedded factual ROM name/core catalogue from pinned upstream lists."""
import json
import re
import unicodedata
from pathlib import Path
from urllib.request import urlopen

SOURCES = [
    ("fbalpha2012","0ce31536bef3162fe7e69ff5f555334ec4913cef","svn-current/trunk/gamelist-gx.txt","ARCADE_FBA"),
    ("fbalpha2012_neogeo","e092097037d494c50d17c5144a2758d68538061b","gamelist.txt","ARCADE_NEOGEO"),
    ("fbalpha2012_cps1","5542c1848ef81e92db311193b01dc349bc29d7cc","gamelist.txt","ARCADE_CPS1"),
    ("fbalpha2012_cps2","e3f3ae46f120228b74d41e2b2862f1fbf1d7eb5b","gamelist.txt","ARCADE_CPS2"),
]

def cleanup(title):
    title = unicodedata.normalize("NFKD", title)
    title = re.sub(r"[\u0300-\u036f]", "", title)
    title = re.sub(r"[^\x20-\x7e]", " ", title)
    title = re.sub(r" +", " ", title).strip()
    if title.rfind("(") > title.rfind(")"):
        title = title[:title.rfind("(")].strip()
    return title

def main():
    entries = {}
    for repo, rev, filename, core in SOURCES:
        with urlopen(f"https://raw.githubusercontent.com/libretro/{repo}/{rev}/{filename}") as response:
            source = response.read().decode("utf-8", errors="replace")
        for line in source.splitlines():
            if not line.startswith("|"):
                continue
            fields = [part.strip() for part in line.split("|")[1:-1]]
            if len(fields) != 8:
                raise ValueError(f"Unexpected gamelist row: {line}")
            name, status, title = fields[:3]
            name = name.lower()
            if not re.fullmatch(r"[a-z0-9_+-]+", name):
                continue
            variant = "ARCADE_UNSUPPORTED" if status else core
            if name not in entries or variant != "ARCADE_UNSUPPORTED" or entries[name][1] == "ARCADE_UNSUPPORTED":
                entries[name] = (cleanup(title) or name, variant)
    path = Path(__file__).resolve().parents[2] / "cube/swiss/source/arcade_catalog.c"
    old = path.read_text()
    start = old.index("static const arcade_entry_t arcade_games[] = {\n") + len("static const arcade_entry_t arcade_games[] = {\n")
    end = old.index("\n};", start)
    data = "\n".join(f"    {{{json.dumps(name)}, {json.dumps(title)}, {core}}}," for name, (title, core) in sorted(entries.items()))
    path.write_text(old[:start] + data + old[end:])
    print(f"Generated {len(entries)} entries")

if __name__ == "__main__":
    main()
