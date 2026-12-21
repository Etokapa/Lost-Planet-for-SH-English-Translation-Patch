FROM golang:1.26-alpine AS build
WORKDIR /src
COPY go.mod go.sum ./
RUN go mod download
COPY . .
RUN CGO_ENABLED=0 go build -trimpath -ldflags="-s -w" -o /lpsh-server ./cmd/lpsh-server

FROM gcr.io/distroless/static-debian12:nonroot
COPY --from=build /lpsh-server /lpsh-server
EXPOSE 8080 27020 27021
ENTRYPOINT ["/lpsh-server"]
