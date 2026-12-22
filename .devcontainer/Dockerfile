# Codespaces / devcontainer image for esp32bt-bridge.
# Provides arduino-cli, Python (esptool), g++ (host tests) and make. The pinned ESP32 core 3.0.7 and libraries are
# installed by ./build.sh --setup when the container is created (see devcontainer.json).
FROM mcr.microsoft.com/devcontainers/base:ubuntu-24.04

ARG ARDUINO_CLI_VERSION=1.6.1

RUN apt-get update \
    && export DEBIAN_FRONTEND=noninteractive \
    && apt-get install -y --no-install-recommends python3 python3-pip python3-serial curl ca-certificates make g++ \
    && apt-get clean && rm -rf /var/lib/apt/lists/*

# arduino-cli on PATH for every user
RUN curl -fsSL https://raw.githubusercontent.com/arduino/arduino-cli/master/install.sh \
    | BINDIR=/usr/local/bin sh -s ${ARDUINO_CLI_VERSION} \
    && arduino-cli version
