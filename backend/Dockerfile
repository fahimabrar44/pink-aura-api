# syntax=docker/dockerfile:1.7

FROM ubuntu:24.04 AS build

ENV DEBIAN_FRONTEND=noninteractive

RUN apt-get update \
    && apt-get install -y --no-install-recommends \
        build-essential \
        gcc-14 \
        cmake \
        git \
        pkg-config \
        ca-certificates \
        libpq-dev \
        libssl-dev \
        libargon2-dev \
        libcurl4-openssl-dev \
        libjson-c-dev \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /src
COPY . .

RUN set -eux; \
    if [ -f CMakeLists.txt ]; then SRC=.; \
    elif [ -f backend/CMakeLists.txt ]; then SRC=backend; \
    else echo "CMakeLists.txt not found" >&2; find . -maxdepth 3 -name CMakeLists.txt >&2; exit 1; fi; \
    cmake -S "$SRC" -B /build \
        -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_C_COMPILER=gcc-14 \
        -DCC_BUILD_TESTS=OFF; \
    cmake --build /build --parallel; \
    mkdir -p /out; \
    find /build -maxdepth 2 -name crosscart-api -type f -exec cp {} /out/crosscart-api \;

FROM ubuntu:24.04 AS runtime

ENV DEBIAN_FRONTEND=noninteractive

RUN set -eux; \
    for attempt in 1 2 3; do \
        if apt-get -o Acquire::Retries=3 update \
            && apt-get -o Acquire::Retries=3 install -y --no-install-recommends \
                ca-certificates \
                curl \
                libpq5 \
                libssl3t64 \
                libargon2-1 \
                libcurl4t64 \
                libjson-c5; then \
            break; \
        fi; \
        if [ "$attempt" = "3" ]; then exit 1; fi; \
        sleep 5; \
    done; \
    rm -rf /var/lib/apt/lists/*

COPY --from=build /out/crosscart-api /usr/local/bin/crosscart-api

USER 10001:10001
EXPOSE 8080

HEALTHCHECK --interval=30s --timeout=5s --start-period=10s --retries=3 \
    CMD ["curl", "-fsS", "http://127.0.0.1:8080/health"]

ENTRYPOINT ["/usr/local/bin/crosscart-api"]
