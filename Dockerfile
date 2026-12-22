FROM debian:bookworm-slim AS tools
RUN apt-get update && apt-get install -y --no-install-recommends gcc make libc6-dev libssl-dev libncurses-dev clang-format && rm -rf /var/lib/apt/lists/*
WORKDIR /app
FROM tools
COPY . .
RUN make
ENTRYPOINT ["./run.sh"]
