FROM ubuntu:24.04 AS build

RUN apt-get update \
    && apt-get install -y --no-install-recommends build-essential cmake \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /src
COPY . .

RUN cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF \
    && cmake --build build -j


FROM ubuntu:24.04

RUN useradd -m -u 10001 appuser

WORKDIR /app
COPY --from=build /src/build/logforge /usr/local/bin/logforge
COPY samples /app/samples

EXPOSE 8080
USER appuser

# One-command demo defaults: serve Prometheus metrics and re-parse the same file
ENTRYPOINT ["logforge"]
CMD ["--serve", "--in", "/app/samples/nginx_access_demo.log", "--top", "10", "--port", "8080", "--refresh-ms", "2000"]
