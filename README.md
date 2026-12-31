# BabySharkXML

[![Coverage report](https://img.shields.io/badge/coverage-report-blue)](https://verbreda.github.io/babysharkxml/)

BabySharkXML is a text-based network monitoring and packet-debugging tool
configured by XML parser and view definitions. It is intended for embedded
Linux systems without a display manager or where X11 forwarding is not
desirable. The application captures and displays packets only; packet
transmission is intentionally not supported.

Features:

* XML-defined packet formats, decision chains and view table layouts
* Interface discovery and libpcap capture through the vendored
  `pcap_iface_mgr` library
* Per-interface and per-stream statistics, including bandwidth history charts
* Raw packet hex view and Lst page with hex/decode views
* Log page showing time-stamped application diagnostics by severity and module
* Configurable ncurses themes and colors
* Debian package with a postinst script that grants capture capabilities
* Example formats for Ethernet, VLAN/QinQ, IPv4, IPv6, ARP, MPLS, PTP, AVTP,
  ICMP, IGMP and BPDU

## Building from source

Prerequisites (Debian/Ubuntu package names):

* `cmake`
* `g++`
* `libc6-dev`
* `libpcap-dev` (>= 1.5 for `pcap_set_immediate_mode()`)
* `libncurses-dev` (>= 6.0)
* `libcap2-bin`, `dpkg-dev` and `file` when building the Debian package

The `pcap_iface_mgr` library is vendored as the
`third_party/pcap_iface_mgr` git submodule. Clone with
`git clone --recurse-submodules`, or initialize it in an existing checkout
with:

```bash
git submodule update --init --recursive
```

Build both Debug and Release versions and the Debian package with:

```bash
./build_all.sh
```

The package is written to `build/release/`. A direct CMake build is also
supported:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
cpack --config build/CPackConfig.cmake -G DEB
```

Useful CMake options:

* `BABYSHARK_VERSION` — numeric application/package version (default `1.1`;
  release tags use the tag version without the leading `v`)
* `BABYSHARK_WERROR` — treat compiler warnings as errors (default `OFF`)
* `BABYSHARK_SANITIZE` — build with AddressSanitizer and UBSan (default `OFF`)
* `BABYSHARK_COVERAGE` — build with gcov coverage instrumentation (GCC/Clang,
  default `OFF`)
* `BABYSHARK_DEB_SETCAP` — include the capabilities postinst in the Debian
  package (default `ON`)
* `BUILD_TESTING` — build the regression tests and the vendored
  `pcap_iface_mgr` test suite (default `ON`)

## Building and running tests

The tests use CTest and require no external test framework:

```bash
cmake -S . -B build/debug -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON
cmake --build build/debug --parallel
ctest --test-dir build/debug --output-on-failure
```

The test executables are:

* `packet_regressions` (`tests/packet_tests.cpp`) — parser configuration
  loading/validation, built-in XML configs, packet parsing, IGMPv3 and PTP
  value handling, capture-filter validation, view-regex caching/order,
  duplicate-key and hash handling, and packet builder serialization.
* `core_units` (`tests/core_tests.cpp`) — packet builder auto-fill/decisions/
  defaults/error paths, `PktDataValue` conversions/comparisons/formatting,
  address and bit/hex helpers, colors/themes and appearance XML round-trip,
  `PktStats` counters and SI formatting, `StreamList`/`StreamItem` behavior,
  table geometry, and parser-config error handling.
* `parser_protocols` (`tests/parser_protocol_tests.cpp`) — table-driven decode
  tests for ARP, ICMP, TCP, IGMP, IPv6, MPLS, BPDU, AVTP, 1588v2 PTP and
  802.1Q VLAN frames, plus truncated/oversized/null rejection.
* `signal_shutdown` (`tests/signal_tests.cpp`) — self-pipe installation,
  consumption, repeated install/shutdown, and `SIGTERM`/`SIGHUP`/`SIGINT`.
* `ui_geometry` (`tests/ui_geometry_tests.cpp`) — chart sizing, clamp, and
  auto-scaling behavior on tiny terminals and high-rate series.
* `ui_pages` (`tests/ui_tests.cpp`) — off-screen (`newterm`) drawing and input
  tests for the shared table/chart widgets and every application page.
* `pcap_iface_mgr_packet_stats`, `pcap_iface_mgr_auto_stats`,
  `pcap_iface_mgr_loopback` — the vendored library's own test suite (the
  loopback test is skipped without a loopback device/privileges).

## Coverage

Build and run the suite with gcov instrumentation and produce a line-coverage
report (requires `gcovr`):

```bash
bash scripts/coverage.sh build/coverage
```

The script configures with `BABYSHARK_COVERAGE=ON`, runs CTest, and writes a
Cobertura report to `build/coverage/coverage.xml` and a browsable HTML tree to
`build/coverage/coverage-html/index.html`. It covers `src/`, `pages/src/`, and
`third_party/pcap_iface_mgr/src/`, excluding the vendored `tinyxml2`. When run
in CI the summary is also written to the workflow run page.

On every push to `main` the CI coverage job publishes that HTML tree to GitHub
Pages, so the latest report is browsable at:

<https://verbreda.github.io/babysharkxml/>

Continuous integration also runs a cppcheck static-analysis job, a line
coverage job, and an ASan/UBSan build (see `.github/workflows/ci.yml`).

## Running

```text
babysharkxml [options] [config-file]

Options:
  -h, --help        show this help and exit
  -v, --version     show the version and exit
      --no-color    disable terminal colors
  config-file       optional XML file for themes/appearance (default: ~/babyshark.xml)
```

At startup the application searches for parser format and view table XML
files in:

1. `/usr/share/babysharkxml/configs` (installed location)
2. `./configs` relative to the current working directory (source tree)

All `.xml` files found in those directories are loaded. Parser format files
contain `<format>` elements with `<field>` and `<decision>` children, either
directly under a `<format>` root or grouped inside a `<formats>` wrapper root;
view files contain `<tables>` with `<table>` and `<column>` definitions. The file
passed on the command line (or `~/babyshark.xml`) stores application
appearance: the selected theme and theme colors. Press `L` in the application
to reload parser/view configs (including rebuilding table pages) and `S` to
save that appearance to the file. Capture filters and the selected interface
are per-session state by design and are not written to the config file.

The in-application Help page reads the user guide from
`/usr/share/doc/babysharkxml/help.txt` (installed) or `./help.txt`. CMake also
places a copy of `help.txt` next to the build outputs, so Help works when
running from the build tree without installing.

Variable-length fields take their length from another field with
`lengthField`. The optional `lengthUnit` (`bytes`, the default, or `words32`)
and `lengthAdjust` (a signed offset added to the referenced value before it is
scaled) describe non-byte units and header offsets declaratively, so new
protocols need no parser code changes. For example, the IPv4 options field uses
`lengthField="ipv4.ihl" lengthUnit="words32" lengthAdjust="-5"` and the UDP
payload uses `lengthField="udp.length" lengthAdjust="-8"`.

Errors and status notices are shown briefly in the input line at the bottom of
the screen instead of blocking the UI. The views, capture, and keyboard input
keep running while a notice is displayed.

## Debian package

Install the package with `sudo dpkg -i build/release/babysharkxml_*.deb`. The
package installs:

* the executable at `/usr/sbin/babysharkxml`
* parser and view XML files at `/usr/share/babysharkxml/configs`
* documentation at `/usr/share/doc/babysharkxml`, including `help.txt`, the user
  guide shown by the in-application Help page

The package postinst grants `cap_net_raw,cap_net_admin=eip` to the installed
binary when `libcap2-bin` is available. A local `cmake --install` does not run
the postinst and leaves capabilities unchanged.

## Debugging

Opening raw capture sockets normally requires root. To allow gdb without
entering a password every time, add a sudoers rule with `sudo visudo`:

```text
<username> ALL=(root) NOPASSWD:/usr/bin/gdb
```
