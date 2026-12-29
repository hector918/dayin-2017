FROM debian:bookworm-slim
RUN dpkg --add-architecture i386 && apt-get update && DEBIAN_FRONTEND=noninteractive apt-get -o Acquire::Retries=3 install -y --no-install-recommends wine wine64 wine32:i386 gcc-mingw-w64-x86-64-posix gcc-mingw-w64-i686-posix xvfb xauth fonts-wqy-zenhei && rm -rf /var/lib/apt/lists/*
ENV WINEDEBUG=-all HOME=/tmp/dayin
WORKDIR /lab
