# syntax=docker/dockerfile:1
FROM --platform=$BUILDPLATFORM golang:1.27-alpine AS build
WORKDIR /src
COPY go.mod go.sum ./
RUN go mod download
COPY . .
ARG TARGETOS TARGETARCH
ARG VERSION=dev
RUN CGO_ENABLED=0 GOOS=$TARGETOS GOARCH=$TARGETARCH \
    go build -trimpath -ldflags "-s -w -X main.version=${VERSION}" -o /out/doormutex-hub ./cmd/doormutex-hub \
 && mkdir -p /out/data

FROM gcr.io/distroless/static-debian12:nonroot
LABEL org.opencontainers.image.source="https://github.com/padalton/doormutex" \
      org.opencontainers.image.description="DoorMutex hub: rule engine, API, MQTT and Home Assistant discovery"
COPY --from=build /out/doormutex-hub /usr/local/bin/doormutex-hub
# Licences of what is linked into the binary (packaging/notices.go).
COPY --from=build /src/LICENSE-THIRD-PARTY.txt /usr/share/licenses/doormutex-hub/LICENSE-THIRD-PARTY.txt
COPY --from=build --chown=nonroot:nonroot /out/data /data
VOLUME ["/data"]
EXPOSE 8080
HEALTHCHECK --interval=30s --timeout=5s --start-period=10s CMD ["doormutex-hub", "healthcheck"]
ENTRYPOINT ["doormutex-hub"]
CMD ["serve"]
