# FluxProxy

FluxProxy is an HTTP reverse proxy and early-stage load balancer written in
C++20. It accepts HTTP requests, matches the request path to a configured route,
and forwards the request to that route's upstream.

> **Project status:** Routing, HTTP forwarding, and server selection strategies
> are implemented. Health checks, retries, and enforcement of the configured
> upstream timeout and proxy buffer size are not implemented yet.

## Features

- YAML-based server, route, and upstream configuration with input validation.
- Asynchronous TCP accept and HTTP request/response forwarding.
- Configurable listener address, port, and maximum active connections.
- Round-robin, least-connections, and random server selection, with separate
  weighted least-connections and weighted-random strategies.
- Four worker threads for the Boost.Asio event loop.
- Graceful shutdown on `Ctrl+C` (SIGINT) or SIGTERM.
- HTTP 404 responses for unmatched routes and HTTP 502 responses when an
  upstream is unavailable or its connection fails.

## Requirements

- CMake 3.20 or newer.
- A C++20 compiler and build tools.
- Boost (header-only Boost.Asio/Beast components).
- yaml-cpp.

The current CMake configuration links Windows networking libraries (`ws2_32`
and `mswsock`), so the documented build targets Windows.

## Build

From a PowerShell terminal with the required dependencies available to CMake:

```powershell
cmake -S . -B build
cmake --build build --config Release
```

## Configuration

FluxProxy reads `config/proxy.yaml` by default. Pass a different YAML file as
the optional first command-line argument:

```powershell
.\build\fluxproxy.exe
.\build\fluxproxy.exe .\config\proxy.yaml
```

The sample configuration listens on `127.0.0.1:8080`, routes `/api` to
`weave-api`, and routes `/reports` to `reports-api`. A route matches its exact
path and subpaths (for example, `/api/items` matches `/api`).

Configuration has four top-level sections:

- `server`: listener `host`, `port`, and `max_connections`.
- `proxy`: `buffer_size`.
- `routes`: a list of path prefixes and the upstream name for each route.
- `upstreams`: named groups of servers, each with a host and port, plus an
  `algorithm` and timeout in seconds. Server `weight` is optional and defaults
  to `0`; weighted algorithms require each server to have a positive weight.

Supported algorithms are `round_robin`, `least_connections`, `random`,
`weighted_least_connections`, and `weighted_random`. The first three ignore
server weights. Least-connections strategies count in-flight upstream requests;
weighted least-connections compares each server's active request count relative
to its configured weight.

## License

This project is licensed under the MIT License. See [LICENSE](./LICENSE) for
the full text.