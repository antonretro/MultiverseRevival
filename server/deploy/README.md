# Deploying the level server next to nginx (Ubuntu)

Plan: `levels.antonretro.com` -> nginx (already on 80/443) -> the level server on `127.0.0.1:<port>`; certbot for HTTPS.
The kit installs **no packages, no Caddy, and changes no firewall rules**. Nothing runs until the owner says go.

Before starting (owner): SSH key on the server, A record `levels.antonretro.com -> <droplet IP>`, a free port (default 8091, check `ss -tlnp`).

1. Copy: `scp -r server <user>@<droplet>:/tmp/mvr-server`
2. Install (checks python3, nginx and that the port is free; creates the `mvr` user, `/opt/mvr`, the systemd service and the nightly backup timer, writes the nginx site, runs `nginx -t`, curls `/api/health` on localhost):
   `sudo bash /tmp/mvr-server/deploy/install.sh levels.antonretro.com 8091`
3. Reload nginx (reload, not restart): `sudo systemctl reload nginx`
4. HTTPS: `sudo certbot --nginx -d levels.antonretro.com`
5. Smoke test from outside: `curl https://levels.antonretro.com/api/health`, then upload, fetch, search, like (see `docs/server_api.md`), hide the test level
   with the admin command, and delete the test data.

The service listens only on 127.0.0.1 and runs with `--trust-proxy`: it takes the visitor IP from the last `X-Forwarded-For` entry,
which is the one nginx appends. Never expose the port directly.

## Everyday
| Task | Command |
|---|---|
| Logs | `journalctl -u mvr -f` |
| Restart | `sudo systemctl restart mvr` |
| Update code | copy `server` again, rerun `install.sh` (restarts the service, replaces the code, keeps data, backups and the existing nginx site/certbot block) |
| List levels and bans | `sudo -u mvr python3 /opt/mvr/server/admin.py --db /opt/mvr/data/levels.db list` |
| New levels waiting / reported ones | `... admin.py --db ... pending` / `review`, then `approve 12`, `hide 12`, `remove 12` |
| Hide / unhide | `... admin.py --db ... hide 12` / `unhide 12` |
| Ban | `... ban-ip 1.2.3.4` or `ban-creator Name` (`unban-ip`, `unban-creator`) |
| Backups | `/opt/mvr/backups/levels-YYYY-MM-DD.db.gz`, nightly 03:15, 14 days kept. Restore: stop `mvr`, `gunzip -c` the file to `/opt/mvr/data/levels.db`, `chown mvr:mvr`, start `mvr`. |
| Backup now | `sudo systemctl start mvr-backup` |
| Remove | `systemctl disable --now mvr mvr-backup.timer`, delete the two nginx files for the site, `nginx -t && systemctl reload nginx` |

Limits: see `docs/server_api.md` (5 uploads/hour and 20/day per IP, 40 tries/hour, 60 code lookups/min with a brute-force guard), 4 MB per request (nginx and the app), 10 requests/second per visitor at nginx. Restrict browser origins with `--origin https://your.site` in `mvr.service`.
Not in the server yet: a "report" endpoint (the API has no report call; use admin hide).
