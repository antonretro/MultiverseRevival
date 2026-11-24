#!/usr/bin/env bash
# Install the level server next to an existing nginx. Run as root: sudo bash install.sh [domain] [port]
# Does NOT touch ufw, apt, Caddy, or any other site. Does NOT reload nginx or run certbot (it prints those two commands).
set -euo pipefail
DOMAIN="${1:-levels.antonretro.com}"
PORT="${2:-8091}"
APP=/opt/mvr
SRC="$(cd "$(dirname "$0")/.." && pwd)"

command -v python3 >/dev/null || { echo "python3 missing"; exit 1; }
command -v nginx >/dev/null || { echo "nginx missing"; exit 1; }
if ss -ltn "( sport = :$PORT )" | grep -q LISTEN && ! systemctl is-active --quiet mvr; then
  echo "Port $PORT is already in use by something else. Pick another: install.sh $DOMAIN <port>"; exit 1
fi

id mvr >/dev/null 2>&1 || useradd --system --home "$APP" --shell /usr/sbin/nologin mvr
mkdir -p "$APP/data" "$APP/backups" "$APP/server"
cp -r "$SRC"/. "$APP/server/"
rm -rf "$APP/server/tests" "$APP/server/data"
chown -R mvr:mvr "$APP"

sed "s/@PORT@/$PORT/" "$APP/server/deploy/mvr.service" > /etc/systemd/system/mvr.service
cp "$APP/server/deploy/mvr-backup.service" /etc/systemd/system/mvr-backup.service
cp "$APP/server/deploy/mvr-backup.timer" /etc/systemd/system/mvr-backup.timer
systemctl daemon-reload
systemctl enable --now mvr.service mvr-backup.timer

SITE=/etc/nginx/sites-available/$DOMAIN
sed "s/@DOMAIN@/$DOMAIN/; s/@PORT@/$PORT/" "$APP/server/deploy/nginx-site.conf" > "$SITE"
ln -sf "$SITE" /etc/nginx/sites-enabled/$DOMAIN
nginx -t

curl -fsS "http://127.0.0.1:$PORT/api/health" && echo
echo "Service is up on 127.0.0.1:$PORT. Next, when ready:"
echo "  sudo systemctl reload nginx"
echo "  sudo certbot --nginx -d $DOMAIN"
