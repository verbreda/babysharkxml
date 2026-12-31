// Table-driven protocol parser tests. Each case loads the checked-in XML
// configs, builds a raw Ethernet frame, parses it, and verifies that the
// expected protocol fields were decoded. Malformed/truncated frames are also
// checked to make sure the parser rejects them instead of reading past the
// packet.
#include "pkt_data.h"
#include "pkt_parser.h"
#include "pkt_parser_cfg.h"

#include <cstdint>
#include <filesystem>
#include <initializer_list>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

namespace
{

std::vector<std::string> g_failures;

void Expect(bool condition, const std::string &message)
{
    if (!condition)
    {
        g_failures.push_back(message);
    }
}

void AppendBytes(std::vector<uint8_t> &out,
    std::initializer_list<uint8_t> bytes)
{
    out.insert(out.end(), bytes.begin(), bytes.end());
}

void Append16(std::vector<uint8_t> &out, uint16_t value)
{
    out.push_back(static_cast<uint8_t>(value >> 8));
    out.push_back(static_cast<uint8_t>(value & 0xff));
}

void Append32(std::vector<uint8_t> &out, uint32_t value)
{
    out.push_back(static_cast<uint8_t>((value >> 24) & 0xff));
    out.push_back(static_cast<uint8_t>((value >> 16) & 0xff));
    out.push_back(static_cast<uint8_t>((value >> 8) & 0xff));
    out.push_back(static_cast<uint8_t>(value & 0xff));
}

std::vector<uint8_t> EthFrame(std::initializer_list<uint8_t> dstMac,
    std::initializer_list<uint8_t> srcMac,
    uint16_t etherType,
    const std::vector<uint8_t> &body)
{
    std::vector<uint8_t> frame;
    AppendBytes(frame, dstMac);
    AppendBytes(frame, srcMac);
    Append16(frame, etherType);
    frame.insert(frame.end(), body.begin(), body.end());
    return frame;
}

std::unique_ptr<PktData> Parse(const PktParserCfg &cfg,
    const std::vector<uint8_t> &frame)
{
    return PktParser::ParsePkt(&cfg,
        0,
        frame.data(),
        static_cast<uint32_t>(frame.size()));
}

std::string Field(const PktData *pData, const std::string &name)
{
    if (pData == nullptr)
    {
        return "<no-packet>";
    }
    try
    {
        return pData->StringAt(name);
    }
    catch (const std::exception &error)
    {
        return std::string("<error:") + error.what() + ">";
    }
}

void ExpectField(const PktData *pData,
    const std::string &name,
    const std::string &expected,
    const std::string &context)
{
    const std::string actual = Field(pData, name);
    Expect(actual == expected,
        context + ": field " + name + " expected [" + expected + "] got [" +
            actual + "]");
}

std::vector<uint8_t> Ipv4Header(uint8_t protocol,
    uint16_t totalLength,
    std::initializer_list<uint8_t> src,
    std::initializer_list<uint8_t> dst)
{
    std::vector<uint8_t> hdr;
    hdr.push_back(0x45); // version 4, IHL 5
    hdr.push_back(0x00); // DSCP/ECN
    Append16(hdr, totalLength);
    Append16(hdr, 0);    // identification
    Append16(hdr, 0);    // flags/fragment offset
    hdr.push_back(64);   // TTL
    hdr.push_back(protocol);
    Append16(hdr, 0);    // header checksum
    AppendBytes(hdr, src);
    AppendBytes(hdr, dst);
    return hdr;
}

} // namespace

int main()
{
    PktParserCfg builtin;
    for (const auto &entry:
        std::filesystem::directory_iterator(BABYSHARK_CONFIG_DIR))
    {
        if (entry.is_regular_file() && entry.path().extension() == ".xml")
        {
            Expect(builtin.LoadFile(entry.path().string()) == 0,
                "failed to load config " + entry.path().string());
        }
    }
    Expect(builtin.ProcessConfig() == 0, "built-in config failed validation");

    const std::initializer_list<uint8_t> srcMac =
        {0x00, 0x11, 0x22, 0x33, 0x44, 0x55};
    const std::initializer_list<uint8_t> dstMac =
        {0x00, 0xaa, 0xbb, 0xcc, 0xdd, 0xee};

    // ARP
    {
        std::vector<uint8_t> arp;
        Append16(arp, 1);      // hw-type
        Append16(arp, 0x0800); // prot-type
        arp.push_back(6);      // hw-size
        arp.push_back(4);      // prot-size
        Append16(arp, 1);      // opcode
        AppendBytes(arp, {0xaa, 0xbb, 0xcc, 0xdd, 0xee, 0xff});
        AppendBytes(arp, {192, 168, 1, 1});
        AppendBytes(arp, {0x00, 0x11, 0x22, 0x33, 0x44, 0x55});
        AppendBytes(arp, {192, 168, 1, 2});

        auto frame = EthFrame(dstMac, srcMac, 0x0806, arp);
        auto parsed = Parse(builtin, frame);
        Expect(parsed != nullptr, "ARP frame failed to parse");
        ExpectField(parsed.get(), "arp.opcode", "1", "ARP");
        ExpectField(parsed.get(), "arp.src-ip", "192.168.1.1", "ARP");
        ExpectField(parsed.get(), "arp.dst-ip", "192.168.1.2", "ARP");
        ExpectField(parsed.get(), "arp.src-mac", "aa-bb-cc-dd-ee-ff", "ARP");

        frame.resize(20); // truncate inside the ARP body
        Expect(Parse(builtin, frame) == nullptr,
            "truncated ARP frame was accepted");
    }

    // ICMP over IPv4
    {
        std::vector<uint8_t> icmp;
        icmp.push_back(8);                           // echo request
        icmp.push_back(0);
        Append16(icmp, 0x1234);                      // checksum
        AppendBytes(icmp, {0x00, 0x01, 0x00, 0x02}); // id/seq

        std::vector<uint8_t> body = Ipv4Header(1,
            static_cast<uint16_t>(20 + icmp.size()),
            {10, 0, 0, 1},
            {10, 0, 0, 2});
        body.insert(body.end(), icmp.begin(), icmp.end());

        auto frame = EthFrame(dstMac, srcMac, 0x0800, body);
        auto parsed = Parse(builtin, frame);
        Expect(parsed != nullptr, "ICMP frame failed to parse");
        ExpectField(parsed.get(), "icmp.type", "8", "ICMP");
        ExpectField(parsed.get(), "icmp.code", "0", "ICMP");
        ExpectField(parsed.get(), "ipv4.protocol", "1", "ICMP");
        ExpectField(parsed.get(), "ipv4.src-address", "10.0.0.1", "ICMP");
    }

    // TCP over IPv4
    {
        std::vector<uint8_t> tcp;
        Append16(tcp, 0x1234);          // src-port
        Append16(tcp, 80);              // dst-port
        Append32(tcp, 0);               // seq
        Append32(tcp, 0);               // ack
        tcp.push_back(0x50);            // data offset 5
        tcp.push_back(0x02);            // SYN
        Append16(tcp, 0x0100);          // window
        Append16(tcp, 0);               // checksum
        Append16(tcp, 0);               // urgent pointer
        AppendBytes(tcp, {0xde, 0xad}); // payload

        std::vector<uint8_t> body = Ipv4Header(6,
            static_cast<uint16_t>(20 + tcp.size()),
            {10, 0, 0, 1},
            {10, 0, 0, 2});
        body.insert(body.end(), tcp.begin(), tcp.end());

        auto frame = EthFrame(dstMac, srcMac, 0x0800, body);
        auto parsed = Parse(builtin, frame);
        Expect(parsed != nullptr, "TCP frame failed to parse");
        ExpectField(parsed.get(), "tcp.src-port", "4660", "TCP");
        ExpectField(parsed.get(), "tcp.dst-port", "80", "TCP");
        ExpectField(parsed.get(), "tcp.syn", "1", "TCP");
        ExpectField(parsed.get(), "tcp.data-offset", "5", "TCP");
    }

    // IGMP v2 query. IGMP version 3 reports are covered by the packet
    // regression suite; this exercises the non-report decision branch.
    {
        std::vector<uint8_t> igmp;
        igmp.push_back(0x11);              // membership query
        igmp.push_back(0);                 // max response time
        Append16(igmp, 0xabcd);            // checksum
        AppendBytes(igmp, {224, 0, 0, 1}); // group address

        std::vector<uint8_t> body = Ipv4Header(2,
            static_cast<uint16_t>(20 + igmp.size()),
            {10, 0, 0, 1},
            {224, 0, 0, 1});
        body.insert(body.end(), igmp.begin(), igmp.end());

        auto frame = EthFrame(dstMac, srcMac, 0x0800, body);
        auto parsed = Parse(builtin, frame);
        Expect(parsed != nullptr, "IGMP query frame failed to parse");
        ExpectField(parsed.get(), "igmp.type", "17", "IGMP");
        ExpectField(parsed.get(),
            "igmp-body.group-address",
            "224.0.0.1",
            "IGMP");
    }

    // IPv6
    {
        std::vector<uint8_t> ip6;
        ip6.push_back(0x60); // version 6
        ip6.push_back(0x00);
        ip6.push_back(0x00);
        ip6.push_back(0x00);
        Append16(ip6, 4);  // payload length
        ip6.push_back(59); // next header: no next
        ip6.push_back(64); // hop limit
        AppendBytes(ip6,
            {0x20, 0x01, 0x0d, 0xb8, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1});
        AppendBytes(ip6,
            {0x20, 0x01, 0x0d, 0xb8, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2});
        AppendBytes(ip6, {0xde, 0xad, 0xbe, 0xef});

        auto frame = EthFrame(dstMac, srcMac, 0x86dd, ip6);
        auto parsed = Parse(builtin, frame);
        Expect(parsed != nullptr, "IPv6 frame failed to parse");
        ExpectField(parsed.get(), "ipv6.src-address", "2001:db8::1", "IPv6");
        ExpectField(parsed.get(), "ipv6.dst-address", "2001:db8::2", "IPv6");
        ExpectField(parsed.get(), "ipv6.next-header", "59", "IPv6");
    }

    // MPLS label followed by an IPv4 header. The bottom-of-stack bit routes
    // the parser out of the mpls[] array.
    {
        const uint32_t labelWord = (16u << 12) | (0u << 9) | (1u << 8) | 64u;
        std::vector<uint8_t> mpls;
        Append32(mpls, labelWord);

        std::vector<uint8_t> ipv4 =
            Ipv4Header(99, 20, {10, 1, 1, 1}, {10, 1, 1, 2});
        mpls.insert(mpls.end(), ipv4.begin(), ipv4.end());

        auto frame = EthFrame(dstMac, srcMac, 0x8847, mpls);
        auto parsed = Parse(builtin, frame);
        Expect(parsed != nullptr, "MPLS frame failed to parse");
        ExpectField(parsed.get(), "mpls.label", "16", "MPLS");
        ExpectField(parsed.get(), "mpls.s", "1", "MPLS");
        ExpectField(parsed.get(), "ipv4.protocol", "99", "MPLS");
    }

    // BPDU (identified by the STP multicast destination address).
    {
        std::vector<uint8_t> bpdu;
        Append16(bpdu, 0x0000);                      // protocol id
        bpdu.push_back(0);                           // version
        bpdu.push_back(0);                           // bpdu type (config)
        bpdu.push_back(0);                           // flags
        AppendBytes(bpdu, {0, 0, 0, 0, 0, 0, 0, 1}); // root id
        Append32(bpdu, 0);                           // root path cost
        AppendBytes(bpdu, {0, 0, 0, 0, 0, 0, 0, 2}); // bridge id
        Append16(bpdu, 0x8001);                      // port id
        Append16(bpdu, 0);                           // message age
        Append16(bpdu, 0x1400);                      // max age
        Append16(bpdu, 0x0200);                      // hello time
        Append16(bpdu, 0x0f00);                      // forward delay

        auto frame = EthFrame({0x01, 0x80, 0xc2, 0x00, 0x00, 0x00},
            srcMac,
            0x0026,
            bpdu);
        auto parsed = Parse(builtin, frame);
        Expect(parsed != nullptr, "BPDU frame failed to parse");
        ExpectField(parsed.get(), "bpdu.version", "0", "BPDU");
        ExpectField(parsed.get(), "bpdu.port-id", "32769", "BPDU");
        ExpectField(parsed.get(), "bpdu.forward-delay", "3840", "BPDU");
    }

    // AVTP
    {
        std::vector<uint8_t> avtp;
        avtp.push_back(0x00); // subtype
        avtp.push_back(0x00); // version
        Append16(avtp, 2);    // length (payload bytes)
        AppendBytes(avtp, {0xca, 0xfe});

        auto frame = EthFrame(dstMac, srcMac, 0x22f0, avtp);
        auto parsed = Parse(builtin, frame);
        Expect(parsed != nullptr, "AVTP frame failed to parse");
        ExpectField(parsed.get(), "avtp.subtype", "0", "AVTP");
        ExpectField(parsed.get(), "avtp.length", "2", "AVTP");
    }

    // IEEE 1588v2 (L2 PTP)
    {
        std::vector<uint8_t> ptp;
        ptp.push_back(0x01); // transport specific 0, message type 1 (Sync)
        ptp.push_back(0x02); // version PTP
        Append16(ptp, 44);   // message length
        ptp.push_back(0);    // domain number
        ptp.push_back(0);    // reserved
        Append16(ptp, 0);    // flags
        for (int i = 0; i < 8; i++)
        {
            ptp.push_back(0); // correction field
        }
        for (int i = 0; i < 4; i++)
        {
            ptp.push_back(0); // reserved
        }
        for (int i = 0; i < 10; i++)
        {
            ptp.push_back(static_cast<uint8_t>(i)); // source port identity
        }
        Append16(ptp, 1);                           // sequence id
        ptp.push_back(0);                           // control field
        ptp.push_back(0);                           // log message interval
        for (int i = 0; i < 10; i++)
        {
            ptp.push_back(0); // timestamp
        }

        auto frame = EthFrame(dstMac, srcMac, 0x88f7, ptp);
        auto parsed = Parse(builtin, frame);
        Expect(parsed != nullptr, "PTP frame failed to parse");
        ExpectField(parsed.get(), "l2-1588-v2.message-type", "1", "PTP");
        ExpectField(parsed.get(), "l2-1588-v2.version-ptp", "2", "PTP");
        ExpectField(parsed.get(), "l2-1588-v2.sequence-id", "1", "PTP");
        ExpectField(parsed.get(), "l2-1588-v2.message-length", "44", "PTP");
    }

    // 802.1Q VLAN tag: exercises the C-tag branch and re-entry into the
    // EtherType chain.
    {
        std::vector<uint8_t> body;
        Append16(body, 0x0064); // PCP/DEI/VID
        Append16(body, 0x0800); // inner ethertype
        std::vector<uint8_t> ipv4 =
            Ipv4Header(99, 20, {10, 0, 0, 1}, {10, 0, 0, 2});
        body.insert(body.end(), ipv4.begin(), ipv4.end());

        auto frame = EthFrame(dstMac, srcMac, 0x8100, body);
        auto parsed = Parse(builtin, frame);
        Expect(parsed != nullptr, "VLAN frame failed to parse");
        ExpectField(parsed.get(), "eth.ctag-vid", "100", "VLAN");
        ExpectField(parsed.get(), "ipv4.protocol", "99", "VLAN");
    }

    // Parser guard rails.
    {
        Expect(PktParser::ParsePkt(nullptr, 0, nullptr, 0) == nullptr,
            "ParsePkt accepted a null config");
        Expect(PktParser::ParsePkt(&builtin, 0, nullptr, 5) == nullptr,
            "ParsePkt accepted a null buffer with a nonzero length");
        std::vector<uint8_t> oversize(ETH_MAX_PKT_LEN_B + 1, 0);
        Expect(PktParser::ParsePkt(&builtin,
                   0,
                   oversize.data(),
                   static_cast<uint32_t>(oversize.size())) == nullptr,
            "ParsePkt accepted an oversized packet");
    }

    if (!g_failures.empty())
    {
        for (const auto &failure: g_failures)
        {
            std::cerr << "FAIL: " << failure << '\n';
        }
        std::cerr << g_failures.size() << " protocol parser test(s) failed\n";
        return 1;
    }

    std::cout << "Protocol parser tests passed\n";
    return 0;
}
