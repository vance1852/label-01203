# ===========================================
# System Monitor API - Multi-arch Dockerfile
# Supports: linux/amd64, linux/arm64
# ===========================================

# Build stage
FROM --platform=$BUILDPLATFORM alpine:3.19 AS builder

ARG TARGETPLATFORM
ARG BUILDPLATFORM

# Install build dependencies
RUN apk add --no-cache \
    build-base \
    cmake \
    git \
    linux-headers

# Set working directory
WORKDIR /app

# Copy source code
COPY CMakeLists.txt .
COPY include/ include/
COPY src/ src/

# Build application
RUN echo "Building for $TARGETPLATFORM on $BUILDPLATFORM" && \
    mkdir -p build && \
    cd build && \
    cmake -DCMAKE_BUILD_TYPE=Release \
          -DCMAKE_EXE_LINKER_FLAGS="-static" \
          .. && \
    cmake --build . -j$(nproc) --verbose

# Verify build output
RUN ls -la /app/build/ && \
    file /app/build/system_monitor

# ===========================================
# Runtime stage
# ===========================================
FROM --platform=$TARGETPLATFORM alpine:3.19 AS runtime

# Install minimal runtime dependencies
RUN apk add --no-cache \
    libstdc++ \
    libgcc \
    curl \
    && adduser -D -s /bin/false appuser

WORKDIR /app

# Copy binary from builder
COPY --from=builder /app/build/system_monitor .

# Set ownership
RUN chown appuser:appuser /app/system_monitor && \
    chmod +x /app/system_monitor

# Switch to non-root user
USER appuser

# Expose port
EXPOSE 8080

# Environment variables
ENV HOST=0.0.0.0
ENV PORT=8080

# Health check
HEALTHCHECK --interval=30s --timeout=3s --start-period=5s --retries=3 \
    CMD curl -f http://localhost:${PORT}/api/health || exit 1

# Run application
CMD ["./system_monitor"]
