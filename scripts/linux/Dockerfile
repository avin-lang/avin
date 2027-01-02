# Linux as Avin is built and tested on: a stock Debian 13, its clang, and the Sysl release for the
# image's architecture. `run.zsh` builds it and runs commands in it.
FROM debian:13

RUN apt-get update \
 && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
      ca-certificates clang curl git libc6-dev libjemalloc2 libsqlite3-dev libssl-dev lld llvm pkg-config procps tzdata \
      zlib1g-dev zsh \
 && rm -rf /var/lib/apt/lists/*

# Sysl, checked against the sums its release gives.
ARG SYSL_VERSION=0.28.0
ARG SYSL_SHA256_ARM64=8e1184206058442ea9094c73d3d868c37491087ea4459aedf7803ac469e3e1f1
ARG SYSL_SHA256_X86_64=3fa48338d9592035142d9b594e230ba72343190cdf55dfa3528ed50a75e36870
RUN set -eu; \
    case "$(uname -m)" in \
      aarch64) arch=arm64; sum=$SYSL_SHA256_ARM64 ;; \
      x86_64) arch=x86_64; sum=$SYSL_SHA256_X86_64 ;; \
      *) echo "no Sysl for $(uname -m)" >&2; exit 1 ;; \
    esac; \
    curl -fsSL -o /tmp/sysl.tar.gz "https://github.com/sysl-lang/sysl/releases/download/v$SYSL_VERSION/sysl-$SYSL_VERSION-linux-$arch.tar.gz"; \
    echo "$sum  /tmp/sysl.tar.gz" | sha256sum -c -; \
    tar -xzf /tmp/sysl.tar.gz -C /usr/local --no-same-owner; \
    rm /tmp/sysl.tar.gz; \
    sysl --version

# Commands run as a user who is not root, for whom a file's permissions mean what they say.
# `/cache` is the caches' volume and `/work` the copied sources. The user's number is fixed, since the
# volume outlives the image and its files keep their owner.
RUN useradd --uid 1001 --create-home --shell /usr/bin/zsh avin \
 && install -d -o avin -g avin /cache /work
USER avin
ENV XDG_CACHE_HOME=/cache LANG=C.UTF-8
VOLUME /cache
WORKDIR /work
