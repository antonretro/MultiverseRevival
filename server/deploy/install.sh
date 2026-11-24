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
[ "$SRC" = "$APP/server" ] && { echo "Run this from a copy outside $APP/server"; exit 1; }
[ -d /etc/nginx/sites-enabled ] || { echo "/etc/nginx/sites-enabled is missing; this kit needs the sites-available/sites-enabled layout"; exit 1; }
[ "$(nginx -T 2>/dev/null | grep -c sites-enabled)" -gt 0 ] || { echo "nginx.conf does not include sites-enabled; the site would be ignored"; exit 1; }

mkdir -p "$APP/data" "$APP/backups"
rm -rf "$APP/server" && mkdir "$APP/server"
cp -r "$SRC"/. "$APP/server/"
rm -rf "$APP/server/tests" "$APP/server/data"
chown -R mvr:mvr "$APP"

sed "s/@PORT@/$PORT/" "$APP/server/deploy/mvr.service" > /etc/systemd/system/mvr.service
cp "$APP/server/deploy/mvr-backup.service" /etc/systemd/system/mvr-backup.service
cp "$APP/server/deploy/mvr-backup.timer" /etc/systemd/system/mvr-backup.timer
systemctl daemon-reload
systemctl enable mvr.service mvr-backup.timer
systemctl restart mvr.service
systemctl start mvr-backup.timer

SITE=/etc/nginx/sites-available/$DOMAIN
# A rerun must not overwrite the site: certbot has added the HTTPS block to it by then.
NEW_SITE=0
if [ ! -e "$SITE" ]; then
  sed "s/@DOMAIN@/$DOMAIN/; s/@PORT@/$PORT/" "$APP/server/deploy/nginx-site.conf" > "$SITE"
  NEW_SITE=1
fi
ln -sf "$SITE" /etc/nginx/sites-enabled/$DOMAIN
if ! nginx -t; then
  rm -f /etc/nginx/sites-enabled/$DOMAIN
  [ "$NEW_SITE" = 1 ] && rm -f "$SITE"
  echo "nginx config test failed, site removed, nothing reloaded"
  exit 1
fi

if ! grep -q limit_req "$SITE"; then
  echo "NOTE: $SITE already existed (certbot may have edited it), so it was left alone and has no rate limit yet."
  echo "      Add 'limit_req_zone \$binary_remote_addr zone=mvr_levels:10m rate=10r/s;' at the top of the file, and in the server"
  echo "      block(s) that proxy to the app: limit_req zone=mvr_levels burst=30 nodelay; limit_req_status 429; client_max_body_size 4m;"
  echo "      (see deploy/nginx-site.conf), then nginx -t && systemctl reload nginx."
fi

ok=0
for i in 1 2 3 4 5 6 7 8 9 10; do
  if curl -fsS "http://127.0.0.1:$PORT/api/health"; then ok=1; echo; break; fi
  sleep 1
done
[ "$ok" = 1 ] || { echo "service did not answer on 127.0.0.1:$PORT; see journalctl -u mvr"; exit 1; }
echo "Service is up on 127.0.0.1:$PORT. Next, when ready:"
echo "  sudo systemctl reload nginx"
echo "  sudo certbot --nginx -d $DOMAIN"
