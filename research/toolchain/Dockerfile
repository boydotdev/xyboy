FROM node:22-bookworm@sha256:363e1587494626837fa7f9a23bdb453d13b0ff3c67c705c2805cfc69c2d2fad7
RUN apt-get update && apt-get install -y --no-install-recommends flex bison texinfo libmpfr-dev libmpc-dev && rm -rf /var/lib/apt/lists/*
ARG REV=e4408a15b9be6cd911283f103a1a3f69e9a6b8c0
RUN mkdir /src && curl -fLsS --retry 5 --speed-time 30 --speed-limit 1024 https://codeload.github.com/deanm1278/blackfin-plus-gnu/tar.gz/${REV} | tar xz --strip-components=1 -C /src
COPY build-linux.sh /build-linux.sh
COPY patches /patches
RUN /build-linux.sh && rm -rf /src /build
ENV PATH="/opt/bfin/bin:${PATH}"
WORKDIR /work
