#!/bin/sh
set -e
cd "$(dirname "$0")/.."
# Jolt links from third_party/jolt/<os>_<arch>, copied out of the module cache
go mod download github.com/bbitechnologies/jolt-go
go run ./internal/joltstage/cmd/stagejolt
CGO_ENABLED=1 go build -o moon ./cmd/moon
CGO_ENABLED=1 go build -o moonsls ./cmd/moonsls
echo "Built moon and moonsls"
