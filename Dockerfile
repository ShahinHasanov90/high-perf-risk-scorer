# Dockerfile -- Multi-stage build for the High-Performance Risk Scorer.
#
# Build:  docker build -t risk-scorer .
# Run:    docker run -v $(pwd)/data:/data risk-scorer -i /data/input.csv -o /data/output.csv

# --------------------------------------------------------------------------
# Stage 1: Build
# --------------------------------------------------------------------------
FROM gcc:13 AS builder

RUN apt-get update && apt-get install -y cmake && rm -rf /var/lib/apt/lists/*

WORKDIR /build

# Copy source files
COPY CMakeLists.txt .
COPY include/ include/
COPY src/ src/
COPY tests/ tests/
COPY config/ config/

# Build release binary
RUN mkdir build && cd build \
    && cmake -DCMAKE_BUILD_TYPE=Release .. \
    && make -j$(nproc)

# Run tests to verify build
RUN cd build && ./test_runner

# --------------------------------------------------------------------------
# Stage 2: Runtime
# --------------------------------------------------------------------------
FROM debian:bookworm-slim AS runtime

RUN apt-get update && apt-get install -y --no-install-recommends \
    libm-dev 2>/dev/null || true \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /app

# Copy binary and default config
COPY --from=builder /build/build/risk_scorer /app/risk_scorer
COPY --from=builder /build/config/default_rules.conf /app/config/default_rules.conf

# Create data directory for volume mounts
RUN mkdir -p /data

ENTRYPOINT ["/app/risk_scorer", "-c", "/app/config/default_rules.conf"]
CMD ["-h"]
