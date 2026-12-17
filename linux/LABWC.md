# Run TailRemote on an existing labwc desktop

Use a Linux session with a running labwc compositor. The host uses the existing
Wayland output, virtual keyboard and virtual pointer. Do not pass `--headless`:
that option creates a Hyprland monitor. Hyprland monitor management and
window-specific drop targets are not available on labwc.

On Ubuntu 26.04, run these commands from the repository root. The optional
software encoder uses x264 after NVENC and VA-API. It supports H.264, not HEVC.

```sh
sudo apt-get install build-essential cmake pkg-config libssl-dev libwayland-dev \
  wayland-protocols libx264-dev libswscale-dev libavutil-dev libxkbcommon0 labwc
cmake -S linux -B build-labwc -DTAILREMOTE_X264=ON -DTEST_LABWC=ON
cmake --build build-labwc -j4
ctest --test-dir build-labwc --output-on-failure
```

For a local test, run the host as the desktop user. Inside DeskDuet, set
`XDG_RUNTIME_DIR=/tmp/runtime-$USER` and `WAYLAND_DISPLAY=wayland-0` for
that user. Do not use a different user's socket.

```sh
XDG_CURRENT_DESKTOP=labwc ./build-labwc/tailremote up --web-dir "$PWD/web" --no-serve --allow-local
```

Open `http://127.0.0.1:7442` in a browser on the same host. Inside Docker,
loopback belongs to the container. For a browser outside the container, use
`--direct` instead of `--allow-local` only on a trusted private network. It
listens on all interfaces and uses HTTP. Keep the generated link private.
The browser must reach the container's UDP address for WebRTC; publishing
only the HTTP port is not sufficient.

## Run the DeskDuet image on a Tailscale host

The image adds TailRemote to DeskDuet 8.1.0 (Ubuntu 26.04, labwc). DeskDuet
starts and supervises TailRemote as `ubuntu`. Keep the default `USER`. The
image does not need a GPU, a Tailscale login inside Docker, or host networking.

From the repository root, build the image and test startup without publishing
ports. The test removes its container when it finishes.

```sh
sh linux/tests/test_deskduet.sh tailremote-deskduet:labwc
```

On a Linux host with Tailscale connected, run this temporary desktop in Bash.
The address check prevents Docker from publishing on all interfaces if
Tailscale has no IPv4 address. Allow only trusted clients in your Tailnet
access rules. HTTP runs inside the encrypted Tailscale connection. Do not
publish these ports on a public address.

```bash
ip=$(tailscale ip -4) && test -n "$ip" && \
docker run -d --rm --name tr-desktop --shm-size=512m \
  -e WEB_PASSWORD="$(openssl rand -hex 24)" -e TAILREMOTE_DIRECT_IP="$ip" \
  -p "$ip:17442:7442/tcp" -p "$ip:17443-17450:17443-17450/udp" \
  tailremote-deskduet:labwc
```

After startup, print the private viewer link on the host. Anyone who can
reach these ports and has this link can control the desktop. Do not share it.

```bash
token=$(docker exec -u ubuntu tr-desktop cat /tmp/runtime-ubuntu/tailremote.token) && \
  printf 'http://%s:17442/?token=%s\n' "$(tailscale ip -4)" "$token"
unset token
```

The TCP port serves the page. The UDP ports carry WebRTC video and input.
`TAILREMOTE_DIRECT_IP` sets `--direct-ip` so the browser connects to the
host instead of Docker's private address. Keep the same UDP port numbers on
both sides. Without this setting, TailRemote uses its local addresses and
chooses a free UDP port as usual.

If Chrome stays on “Connecting to host”, check that the browser allows
WebRTC over UDP. In Playwright on macOS, Chrome needed the launch argument
`--webrtc-ip-handling-policy=default` in a separate test profile. Do not
change a managed browser policy. The test did not require microphone access.

Run `docker stop tr-desktop` to remove the container, its token and all files
in this temporary desktop. A TailRemote process restart alone keeps the token.
