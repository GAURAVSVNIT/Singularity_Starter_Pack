FROM rust:1-slim
WORKDIR /app
COPY . .
RUN cargo build --release --locked --manifest-path starters/rust/Cargo.toml
