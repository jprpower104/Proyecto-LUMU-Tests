# HTTP Traffic Monitor

Lumu Technologies C++ developer test (see [`00-prueba-lumu/Cpp_ Developer_Test.md`](00-prueba-lumu/Cpp_%20Developer_Test.md)):
a command-line program that monitors HTTP activity on the machine for a
given number of seconds and prints a summary -- total requests seen, and an
ASCII histogram of the top 10 most-requested hosts.

```
=== HTTP Monitor Summary ===
Total HTTP requests detected: 58
Distinct hosts requested:     14

Top 10 requested hosts:
domain1.com   12  **************************************************
domain2.com    9  **************************************
domain3.com    7  *****************************
...
```

## Building

Requires a C++17 compiler, CMake >= 3.16, and [Conan](https://conan.io/) 2.x
(used to fetch PcapPlusPlus and GTest -- see "Third-party software" below).

```bash
conan install . -of build -s build_type=Release --build=missing
cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE=build/conan_toolchain.cmake -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

This produces `build/http_monitor`. It also builds `build/core_tests`, a
[GTest](https://github.com/google/googletest)-based suite covering the
argument-parsing and histogram logic (independent of PcapPlusPlus):

```bash
./build/core_tests          # or: ctest --test-dir build
```

If you only want to build `http_monitor` itself skipped (e.g. to iterate on
just the core logic), pass `-DLUMU_BUILD_MONITOR=OFF` to the `cmake -S ...
-B ...` step above; `conan install` is still needed either way, since
`core_tests` depends on GTest.

## Usage

```
http_monitor [/L:<log file path>] <monitor time in seconds>
```

- `<monitor time in seconds>` -- required. In live mode, how long to sniff
  traffic for. In offline mode (see `/L:`), the time window to analyze,
  measured from the timestamp of the first packet in the file.
- `/L:<log file path>` -- optional. Instead of sniffing live traffic, reads
  packets from an existing `.pcap`/`.pcapng` file (e.g. one captured earlier
  with `tcpdump -w capture.pcap`).

Examples:

```bash
# Live: monitor this machine's HTTP traffic for 60 seconds (needs root, see below)
sudo ./build/http_monitor 60

# Offline: analyze the first 120 seconds of a previously captured file
./build/http_monitor /L:capture.pcap 120
```

**Live capture needs elevated privileges** (raw sockets), same as `tcpdump`
or Wireshark:

```bash
sudo ./build/http_monitor 60
# or, to run without sudo each time:
sudo setcap cap_net_raw,cap_net_admin=eip ./build/http_monitor
```

### Trying it without root

A small script generates a synthetic `.pcap` fixture with known,
hand-computed expected output, so the offline path can be exercised without
any capture privileges:

```bash
python3 tests/generate_sample_pcap.py
./build/http_monitor /L:tests/fixtures/sample.pcap 120
```

The script prints the expected total/top-10 alongside the numbers it baked
into the fixture, so the output is easy to eyeball-verify.

## How it works

- Capture and packet delivery: [PcapPlusPlus](https://pcapplusplus.github.io/)
  (`pcpp::PcapLiveDevice` for live capture, `pcpp::IFileReaderDevice` for
  offline `.pcap` replay), the library suggested by the exercise.
- TCP reassembly: `pcpp::TcpReassembly`, so an HTTP request whose headers
  are split across multiple TCP segments is still recognized once
  complete, instead of only inspecting single packets.
- HTTP parsing: hand-rolled. Once a connection's accumulated bytes contain
  `\r\n\r\n`, the buffered header block is scanned for a recognized HTTP
  method (`GET`, `POST`, `HEAD`, ...) and a `Host:` header (falling back to
  the request-target's host for absolute-form/proxy-style requests). Only a
  BPF filter of `tcp port 80` is captured live, so only plaintext HTTP is
  visible.
- Histogram: `HostHistogram` counts requests per host in a hash map and
  extracts the top N with a bounded min-heap (see "Algorithmic complexity"
  below).

Source layout:

| File | Responsibility |
|---|---|
| `src/ArgParser.*` | Parses `[/L:<path>] <seconds>` |
| `src/HostHistogram.*` | Per-host counting, top-N ranking, ASCII rendering |
| `src/HttpMonitor.*` | PcapPlusPlus capture, TCP reassembly, HTTP/Host parsing |
| `src/main.cpp` | Wires the above together, prints the summary |
| `tests/test_core.cpp` | GTest tests for `ArgParser`/`HostHistogram` |
| `tests/generate_sample_pcap.py` | Builds a synthetic `.pcap` fixture for testing offline mode without root |

## Algorithmic complexity

Let `n` = number of HTTP requests observed, `d` = number of **distinct**
hosts among them, `k` = 10 (the fixed top-N size).

- **Counting** (`HostHistogram::recordRequest`): one hash-map
  lookup-or-insert per request, O(1) amortized. Building the full histogram
  from `n` requests is **O(n)**.
- **Top-10 extraction** (`HostHistogram::topHosts`): rather than sorting all
  `d` distinct hosts (which would be O(d log d)), it streams the `d`
  `(host, count)` entries through a fixed-size (`k` = 10) min-heap: push
  while the heap has room, and thereafter swap the heap's weakest element
  out only when a stronger candidate arrives. Each of the `d` entries does
  O(log k) heap work, so this step is **O(d log k)**, i.e. effectively
  **O(d)** since `k` is a constant. This matters because `d` can grow much
  larger than `k` (e.g. a machine that talks to hundreds of distinct
  hosts) -- sorting everything to keep the top 10 would waste work on the
  vast majority of entries that are immediately going to be discarded.
- **Overall**: **O(n + d log k) = O(n)**, since `d <= n`. Space is O(d) for
  the histogram plus O(k) for the ranking.
- **ASCII rendering**: O(k), just formatting the already-ranked entries.

### Bar scale

Bars use a fixed scale, not one relative to the current dataset's max count:
1 star for any count from 1 to 20, then one more star for every additional
10 requests past that (21-30 -> 2 stars, 31-40 -> 3, ...); the boundary
value itself (20, 30, 40, ...) stays in the lower tier, only going *past*
it adds a star. This exactly reproduces the exercise's own example
(`domain1.com 110` -> 10 stars, `domain2.com 82` -> 8 stars, `domain3.com
51` -> 5 stars).

Tie-breaking (equal counts) is by hostname ascending, applied consistently
both when deciding what stays in the top-10 heap and in the final sort, so
output is deterministic regardless of hash-map iteration order.

TCP reassembly and HTTP header scanning are O(1) amortized per byte of
captured payload: each byte is appended to its flow's buffer once and
scanned at most a small constant number of times before being consumed
(erased) once a complete request is recognized.

## Third-party software

- **[PcapPlusPlus](https://pcapplusplus.github.io/)** 23.09 -- packet
  capture (live + offline) and TCP stream reassembly. This is the library
  the exercise explicitly suggested.
- **[libpcap](https://www.tcpdump.org/)** -- PcapPlusPlus's own capture
  backend; pulled in transitively.
- **[GoogleTest](https://github.com/google/googletest)** 1.15.0 -- test
  framework for `tests/test_core.cpp`. Only linked into `core_tests`, never
  into `http_monitor` itself.
- **[Conan](https://conan.io/)** 2.x -- C/C++ package manager, used only to
  fetch the libraries above as prebuilt binaries from ConanCenter. Not
  linked into the program itself. `conanfile.txt` is committed so the exact
  dependency versions are reproducible.
- **Why Conan instead of building PcapPlusPlus from its GitHub source
  directly (the more common approach)**: this was developed in a sandboxed
  environment with outbound network access to most of the internet but
  with `github.com`/`raw.githubusercontent.com`/`codeload.github.com`
  specifically blocked -- PcapPlusPlus's only source distribution channel.
  ConanCenter's package index isn't hosted on GitHub, so `conan install`
  works there without needing GitHub access at all. On a machine with
  normal GitHub access, building PcapPlusPlus from source (or via its own
  CMake `FetchContent` integration) would work exactly as well; Conan was
  the pragmatic choice for *this* environment, not a hard dependency of the
  design.

No other third-party code is used; argument parsing, the histogram/ranking,
and the HTTP header scanning are all original for this exercise.

## Limitations

- **Plaintext HTTP only.** HTTPS traffic is encrypted at the TCP payload
  level, so the `Host` cannot be read this way (would require TLS
  interception/SNI inspection, out of scope here).
- **IPv4 only.** IPv6 traffic isn't parsed.
- **No sequence-number-based out-of-order handling beyond what
  `pcpp::TcpReassembly` itself provides.** It buffers and reorders segments
  for a connection, but this program doesn't attempt to recover from
  packet loss (missing bytes are simply skipped by the underlying
  library).
- **Per-flow buffers are capped at 64 KB** and cleared if no complete
  request header is found by then, to bound memory use on non-HTTP or
  response-direction traffic sharing port 80. A legitimate request with
  headers larger than 64 KB (unusual) would be dropped.
- **Host:port is collapsed to just the hostname** in the histogram (e.g.
  `example.com:8080` counts as `example.com`), except for IPv6 literal
  hosts (`[::1]:8080`), which are left as-is since disambiguating the
  literal's colons from the port separator wasn't worth the added
  complexity for this exercise.
- **Live capture requires elevated privileges** (root, or
  `cap_net_raw`/`cap_net_admin` capabilities), inherent to raw packet
  capture on Linux -- not specific to this implementation.
- **Offline mode's time window doesn't pre-filter by port** the way live
  mode's BPF filter does, since `pcpp::IFileReaderDevice` doesn't expose
  filtering through its base interface; instead every packet in the file is
  fed through TCP reassembly and the HTTP heuristic discards anything that
  isn't a recognized request. This has no effect on correctness, only on
  how much of a large, broadly-scoped capture file gets processed.
- Verified two ways: (1) against the synthetic fixture (see "Trying it
  without root" above) covering multi-segment reassembly, pipelined
  requests, and top-10 tie-breaking; (2) against real live traffic with
  `sudo ./build/http_monitor 30` on a machine with a normal network
  interface -- correctly reported 0 requests on windows with only HTTPS
  traffic, and correctly counted requests to http://neverssl.com (a site
  built specifically to stay plain HTTP) when visited during the capture
  window.
