"""Nightly consistent copy of the database (stdlib only, no sqlite3 CLI needed). Keeps 14 days."""
import gzip
import os
import shutil
import sqlite3
import sys
import time

DB = sys.argv[1] if len(sys.argv) > 1 else "/opt/mvr/data/levels.db"
OUT = sys.argv[2] if len(sys.argv) > 2 else "/opt/mvr/backups"
tmp = os.path.join(OUT, "tmp.db")
src = sqlite3.connect(DB)
dst = sqlite3.connect(tmp)
src.backup(dst)
dst.close()
src.close()
final = os.path.join(OUT, time.strftime("levels-%Y-%m-%d.db.gz"))
with open(tmp, "rb") as a, gzip.open(final, "wb") as b:
    shutil.copyfileobj(a, b)
os.remove(tmp)
for f in os.listdir(OUT):
    p = os.path.join(OUT, f)
    if f.startswith("levels-") and f.endswith(".db.gz") and time.time() - os.path.getmtime(p) > 14 * 86400:
        os.remove(p)
print("backup", final)
