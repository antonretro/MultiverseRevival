# Multiverse Revival level server. Build from the `server` folder:
#   docker build -t mvr-server .
#   docker run -d --name mvr -p 8080:8080 -v mvr-data:/data mvr-server
# The image has no dependencies (Python standard library only). Data (database, version.json) lives in the /data volume.
FROM python:3.12-slim

RUN useradd --system --create-home --home-dir /app mvr && mkdir /data && chown mvr:mvr /data
WORKDIR /app
COPY --chown=mvr:mvr . /app
RUN rm -rf /app/tests /app/data /app/deploy
USER mvr
VOLUME /data
EXPOSE 8080

# Behind HTTPS (compose file, Caddy, nginx) the proxy adds X-Forwarded-For; without a proxy run with `--trust-proxy` removed:
#   docker run ... mvr-server python run_server.py --data /data --public --port 8080
ENV PYTHONUNBUFFERED=1
HEALTHCHECK --interval=30s --timeout=5s --start-period=5s CMD python -c "import urllib.request,sys; sys.exit(0 if urllib.request.urlopen('http://127.0.0.1:8080/api/health', timeout=4).status == 200 else 1)"
CMD ["python", "run_server.py", "--data", "/data", "--public", "--port", "8080"]
