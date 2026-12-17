FROM ubuntu:26.04 AS build
RUN apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
    build-essential cmake pkg-config libssl-dev libwayland-dev wayland-protocols \
    libx264-dev libswscale-dev libavutil-dev
WORKDIR /src
COPY shared shared
COPY tailrtc tailrtc
COPY linux linux
RUN cmake -S linux -B /build -DTAILREMOTE_X264=ON -DCMAKE_BUILD_TYPE=Release && \
    cmake --build /build --target tailremote -j4

FROM ghcr.io/fcwu/deskduet:8.1.0-ubuntu-26.04-labwc
ENV USER=ubuntu AGENT_API=false
COPY --from=build /build/tailremote /usr/local/bin/tailremote
COPY web /opt/tailremote/web
COPY --chmod=755 linux/packaging/deskduet/start /usr/local/bin/start-tailremote
COPY linux/packaging/deskduet/tailremote.conf /etc/supervisor/conf.d/tailremote.conf
RUN tailremote --version
