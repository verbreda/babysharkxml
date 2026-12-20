# BabyShark

BabyShark is a text-based GUI network monitoring and debug tool. It is designed
to be used on embedded linux systems where a display manager is not supported
or X11 forwarding is too much of a pain or insecure. It fills the gap between
a full featured WireShark and an overly complicated command line tool like TShark
or TCPDump.

The primary goal of BabyShark is to monitor specific packet "streams" (same source, destination MAC, IP, and UDP port, VLAN, and PCP value).

BabyShark supports the following features:

* VLAN-tagged Ethernet frame monitoring
* IPv4 monitoring
* Raw packet hex view
* ARP monitoring
* Supports both wired and wireless (WiFi) Ethernet
* Supports bluetooth monitoring
* Test packet generation / transmittal
  * Packet definitions stored in XML file
* NCurses colorization
* Per-stream data and wired bandwidth statistics.


## Building from source

The following prerequites must be installed:

* cmake
* g++
* libc6-dev
* libpcap-dev (>=1.0)
* libncurses-dev (>=6.0)
* xxd

Run the `build_all.sh` script to build both the debug and release versions as well as the .deb installer.

The `pcap_iface_mgr` library is vendored as the `third_party/pcap_iface_mgr`
git submodule. Clone with `git clone --recurse-submodules`, or initialize it in
an existing checkout with:

```bash
git submodule update --init --recursive
```

## Building and running tests

The packet parser regression tests are built with CTest; no extra test
framework is required:

```bash
cmake -S . -B build/debug -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON
cmake --build build/debug
ctest --test-dir build/debug --output-on-failure
```

The tests cover dynamic byte-array serialization, IPv4 options lengths, invalid
header lengths, truncated packets, and packet-buffer lifetime across copies.


Since this program requires root (sudo) access to open raw sockets, gdb needs to 
be run as root when debugging. One way to enable this without entering a password
every time is to enable it with visudo. Run `sudo visudo` and add the following
line:

```bash

<username> ALL=(root) NOPASSWD:/usr/bin/gdb

```
