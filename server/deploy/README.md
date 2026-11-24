# Deploying the level server (Ubuntu VPS)

You need: a small Ubuntu 22.04/24.04 VPS (1 GB RAM is plenty), a domain name, SSH access.

1. **DNS.** Add an `A` record, e.g. `levels.yourdomain.com` -> the VPS IP. Wait until `ping levels.yourdomain.com` shows that IP.
2. **Copy the server.** From your PC, in the repo root:
   `scp -r server root@VPS_IP:/root/mvr-server`
3. **Run setup.** On the VPS:
   `sudo bash /root/mvr-server/deploy/setup.sh levels.yourdomain.com`
   It installs python3, sqlite3, caddy and ufw, creates the `mvr` user, puts the code in `/opt/mvr`, starts the service, turns on the
   nightly backup, and opens only ports 22, 80 and 443.
4. **Check.** `curl https://levels.yourdomain.com/api/health` should print `{"ok": true}` (Caddy fetches the certificate on first use; wait a minute if it fails).
5. **Point the game at it** (base URL `https://levels.yourdomain.com`).

## Everyday
| Task | Command |
|---|---|
| Logs | `journalctl -u mvr -f` |
| Restart | `sudo systemctl restart mvr` |
| Update code | copy `server` again, rerun `setup.sh <domain>` (data and backups are kept) |
| List levels and bans | `sudo -u mvr python3 /opt/mvr/server/admin.py --db /opt/mvr/data/levels.db list` |
| Hide / unhide a level | `... admin.py --db ... hide 12` / `unhide 12` |
| Ban an uploader | `... ban-ip 1.2.3.4` or `ban-creator Name` (`unban-ip`, `unban-creator` undo) |
| Backups | `/opt/mvr/backups/levels-YYYY-MM-DD.db.gz`, 14 days kept. Restore: stop `mvr`, `gunzip -k` the file over `/opt/mvr/data/levels.db`, start `mvr`. |
| Run a backup now | `sudo systemctl start mvr-backup` |

Limits: 20 uploads per day per IP, 2M characters per code, 6 MB per request (Caddy and the server). The service listens only on
127.0.0.1; `--trust-proxy` makes it read the visitor IP from Caddy, so never expose port 8080 directly.
To allow only your own web page, add `--origin https://your.site` to `ExecStart` in `/etc/systemd/system/mvr.service`.
