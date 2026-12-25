# BabySharkXML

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
* `xxd`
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

* `BABYSHARK_VERSION` — numeric application/package version (default `1.0`;
  release tags use the tag version without the leading `v`)
* `BABYSHARK_WERROR` — treat compiler warnings as errors (default `OFF`)
* `BABYSHARK_SANITIZE` — build with AddressSanitizer and UBSan (default `OFF`)
* `BABYSHARK_DEB_SETCAP` — include the capabilities postinst in the Debian
  package (default `ON`)
* `BUILD_TESTING` — build the packet and signal regression tests (default `ON`)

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
* `signal_shutdown` (`tests/signal_tests.cpp`) — self-pipe installation and
  consumption of termination signals.
* `ui_geometry` (`tests/ui_geometry_tests.cpp`) — chart sizing, clamp, and
  auto-scaling behavior on tiny terminals and high-rate series.

Continuous integration also runs a cppcheck static-analysis job and an
ASan/UBSan build (see `.github/workflows/ci.yml`).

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
contain `<format>` elements with `<field>` and `<decision>` children; view
files contain `<tables>` with `<table>` and `<column>` definitions. The file
passed on the command line (or `~/babyshark.xml`) stores the selected theme
and theme colors. Press `L` in the application to reload parser/view configs
(including rebuilding table pages) and `S` to save the theme selection to that
file.

Errors and status notices are shown briefly in the input line at the bottom of
the screen instead of blocking the UI. The views, capture, and keyboard input
keep running while a notice is displayed.

## Debian package

Install the package with `sudo dpkg -i build/release/babysharkxml_*.deb`. The
package installs:

* the executable at `/usr/sbin/babysharkxml`
* parser and view XML files at `/usr/share/babysharkxml/configs`
* documentation at `/usr/share/doc/babysharkxml`

The package postinst grants `cap_net_raw,cap_net_admin=eip` to the installed
binary when `libcap2-bin` is available. A local `cmake --install` does not run
the postinst and leaves capabilities unchanged.

## Debugging

Opening raw capture sockets normally requires root. To allow gdb without
entering a password every time, add a sudoers rule with `sudo visudo`:

```text
<username> ALL=(root) NOPASSWD:/usr/bin/gdb
```
