FROM gcc:14-bookworm AS builder
RUN apt-get update && apt-get install -y --no-install-recommends cmake ninja-build git libsqlite3-dev \
    && rm -rf /var/lib/apt/lists/*
WORKDIR /src
COPY . .
RUN cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build build --parallel && strip build/clean_service

FROM debian:bookworm-slim
RUN apt-get update && apt-get install -y --no-install-recommends libsqlite3-0 ca-certificates \
    && rm -rf /var/lib/apt/lists/* && useradd -u 1000 -m appuser
WORKDIR /app
COPY --from=builder /src/build/clean_service /app/clean_service
USER 1000:1000
ENV APP_ENV=production APP_PORT=8080 SQLITE_PATH=/tmp/service.db
EXPOSE 8080
STOPSIGNAL SIGTERM
ENTRYPOINT ["/app/clean_service"]
