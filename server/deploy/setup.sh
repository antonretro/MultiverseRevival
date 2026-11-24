#!/usr/bin/env bash
# Ubuntu 22.04/24.04 setup. Run as root: sudo bash setup.sh levels.example.com
set -euo pipefail
DOMAIN="${1:?usage: setup.sh <domain>}"
APP=/opt/mvr
SRC="$(cd "$(dirname "$0")/.." && pwd)"

apt-get update
apt-get install -y python3 sqlite3 caddy ufw rsync
id mvr >/dev/null 2>&1 || useradd --system --home "$APP" --shell /usr/sbin/nologin mvr
mkdir -p "$APP/data" "$APP/backups"
rsync -a --delete --exclude data --exclude backups --exclude __pycache__ --exclude tests "$SRC/" "$APP/server/"
chown -R mvr:mvr "$APP"

cp "$APP/server/deploy/mvr.service" /etc/systemd/system/mvr.service
cp "$APP/server/deploy/mvr-backup.service" /etc/systemd/system/mvr-backup.service
cp "$APP/server/deploy/mvr-backup.timer" /etc/systemd/system/mvr-backup.timer
sed "s/levels.example.com/$DOMAIN/" "$APP/server/deploy/Caddyfile" > /etc/caddy/Caddyfile

systemctl daemon-reload
systemctl enable --now mvr.service mvr-backup.timer
systemctl restart caddy

ufw allow OpenSSH
ufw allow 80/tcp
ufw allow 443/tcp
ufw --force enable
echo "Done. Check: curl https://$DOMAIN/api/health"
