#!/bin/sh
# Run from the repository root. No published ports or GPU required.
set -eu
image=${1:-tailremote-deskduet:test}
docker build -f linux/packaging/deskduet/Dockerfile -t "$image" .
id=$(docker run -d --rm --shm-size=512m -e WEB_PASSWORD="$(openssl rand -hex 24)" "$image")
trap 'docker stop -t 3 "$id" >/dev/null' EXIT
for i in $(seq 1 60); do
    if docker exec -u ubuntu "$id" sh -ec '
        test -S /tmp/runtime-ubuntu/wayland-0
        test "$(wc -c </tmp/runtime-ubuntu/tailremote.token)" -eq 64
        test "$(stat -c %a /tmp/runtime-ubuntu/tailremote.token)" = 600
        test "$(curl -s -o /dev/null -w %{http_code} http://127.0.0.1:7442/api/host)" = 401
        curl -fsS http://127.0.0.1:7442/ | grep -qi TailRemote
    ' 2>/dev/null; then
        if docker logs "$id" 2>&1 | grep -Eq 'Auth Token:|Viewer URL:'; then
            echo 'Private link printed in container logs' >&2
            exit 1
        fi
        echo 'TailRemote started on the DeskDuet labwc desktop.'
        exit 0
    fi
    sleep 1
done
echo 'TailRemote did not start' >&2
exit 1
