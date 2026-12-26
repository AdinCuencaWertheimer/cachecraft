# CacheCraft

A Windows in-memory key-value database built in C++17, with a native console, Python client and React/TypeScript dashboard. The database listens only on IPv4 loopback. The monitoring page shows aggregate counters and never displays keys or values.

![Dashboard under a synthetic workload](preview.png)

## Running the Windows package

Extract the complete Windows ZIP to a writable folder. Keep the ui directory beside cachecraft.exe. No separate Python or Node installation is required to run the packaged server or native console.

1. Run **Start server.cmd**. Keep the server window open.
2. Run **Open console.cmd**. Try the commands below.
3. For the optional monitor, enter http://127.0.0.1:7481/ in your browser while the server is running.
4. Use EXIT in the console. Use SAVE before ending a session and Ctrl+C in the server to request a final checkpoint.

~~~text
PING
SET greeting "hello world"
GET greeting
SET flash "temporary" 30000
TTL flash
GET missing
STATS
SAVE
DEL greeting
EXIT
~~~

GET returns VALUE followed by the stored text, or NIL on a miss. SET replaces any existing value and clears its old expiration unless a new one is specified. TTL returns remaining milliseconds, −1 for a persistent key or −2 for an absent key. DEL returns the number removed. STATS returns JSON. Each command is atomic. Multi-command sequences are not transactions.

## Build from source

Windows x64, Zig 0.13.0 and Node.js with npm. From the repository root run the commands below or use build.ps1. The compiled dashboard is included. To build only the native component, use just the third command.

~~~powershell
npm.cmd ci
npm.cmd run build
zig c++ -std=c++17 -O1 src/server.cpp -lws2_32 -o cachecraft.exe
.\cachecraft.exe
~~~

Optional arguments are port, maximum keys and snapshot path. Example for an isolated instance with 100 keys and a different file:

~~~powershell
.\cachecraft.exe 7482 100 sandbox.snapshot
.\cachecraft.exe --cli 7482
~~~

Use separate terminals. Never share a snapshot file between running instances. Default settings are port 7481, 10,000 keys and cache.snapshot in the working directory. Limits are key-count based. The payload display counts key and value bytes only, excluding allocator and index overhead.

## Design

- **Storage** uses a hash table for average constant-time key lookup. A linked list stores most-recent to least-recent order. GET hits promote items using splice. New keys evict the tail when full.
- **Expiration** uses a deadline-ordered multimap and stored iterators. The server checks overdue entries before commands and on its polling loop. Deadlines use absolute system time, so changes to the system clock affect expiration.
- **Persistence** writes least-recent keys first, with quoted fields and absolute deadlines. The server closes a temporary snapshot and renames it over the previous one. Saving holds the store mutex, so large saves pause operations. Pending changes are checkpointed approximately every five seconds. A crash may lose recent writes. There is no write-ahead log, disk flush guarantee or replication. Snapshots are plaintext.
- **Concurrency** uses a worker thread per connection with a limit of 64 connections including monitor requests. A shared mutex serializes database operations. Idle sockets time out after 15 seconds. The native console reconnects per command. The Python Client supports persistent connections.
- **Protocol** uses newline-delimited text. First send CACHECRAFT 1 and wait for OK. Keys are 1–256 bytes, values at most 16,384 bytes. Use double quotes for spaces and backslashes to escape inside quotes. Newlines are unsupported. TTL ranges from 1 to 31,536,000,000 ms. The read-only HTTP routes are /, /app.js and /stats.
- **Scope** is a local learning project. No authentication, encryption, production durability or Redis protocol compatibility. Other local processes can read or change data. Only use disposable, non-sensitive values.

## Tests and benchmark

With Python 3.12 and a compiled executable, run:

~~~powershell
python -m unittest discover -s tests -v
python benchmark.py
python client.py
~~~

The first two commands use disposable local instances. The third requires a running server. Optional preview.py uses Playwright with installed Chrome to check the dashboard on desktop and mobile widths and capture sample traffic.

| Concurrent clients | Commands | Operations/s | Median round trip | p95 round trip |
|---:|---:|---:|---:|---:|
| 1 | 2,000 | 10,151 | 82.8 µs | 161.6 µs |
| 4 | 8,000 | 25,903 | 139.4 µs | 248.8 µs |
| 8 | 16,000 | 24,766 | 285.6 µs | 604.3 µs |

These are single short runs on one Windows host, using persistent loopback sockets, 500 preloaded keys per worker, 64-byte values, 80% GET hits and 20% SET overwrites. Each client waits for the reply before the next command. Throughput includes worker startup and excludes preloading. The timed intervals were under a second and do not establish sustained performance during checkpoints. See benchmark.json for durations.

## Repository guide

- src/cache.hpp — storage, LRU, timers, command parser and snapshots
- src/server.cpp and src/console.hpp — Winsock service and native client
- ui/main.tsx and ui/index.html — monitoring interface
- tests/test_cache.py — integration tests
- client.py and benchmark.py — Python API and load generator

Developed with AI assistance. The Windows binaries are unsigned.
