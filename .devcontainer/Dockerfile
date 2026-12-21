# Codespaces / devcontainer image for the esp32bt-bridge firmware builder.
# Mirrors the toolchain used by upstream SparkFun CI (arduino-cli + arduino-esp32 core), pinned in /build.sh.
FROM mcr.microsoft.com/devcontainers/base:ubuntu-24.04

ARG ARDUINO_CLI_VERSION=1.6.1

RUN apt-get update \
    && export DEBIAN_FRONTEND=noninteractive \
    && apt-get install -y --no-install-recommends python3 python3-pip python3-serial curl ca-certificates make \
    && apt-get clean && rm -rf /var/lib/apt/lists/*

# arduino-cli on PATH for every user
RUN curl -fsSL https://raw.githubusercontent.com/arduino/arduino-cli/master/install.sh \
    | BINDIR=/usr/local/bin sh -s ${ARDUINO_CLI_VERSION} \
    && arduino-cli version
