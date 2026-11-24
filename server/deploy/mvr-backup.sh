#!/usr/bin/env bash
# Consistent nightly copy of the database; keeps 14 days.
set -euo pipefail
OUT=/opt/mvr/backups/levels-$(date +%F).db
sqlite3 /opt/mvr/data/levels.db ".backup '$OUT'"
gzip -f "$OUT"
find /opt/mvr/backups -name 'levels-*.db.gz' -mtime +14 -delete
