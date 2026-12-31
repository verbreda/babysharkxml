#include "config.h"
#include "data.h"
#include "ipv6_address.h"
#include "logstore.h"
#include "pkt_builder.h"
#include "pkt_data.h"
#include "pkt_data_value_hash.h"
#include "pkt_parser.h"
#include "pkt_parser_cfg.h"
#include "pkt_parser_cfg_field.h"
#include "pktlist.h"
#include "pktstats.h"
#include "streamlist.h"
#include "interface_session.hpp"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <memory>
#include <algorithm>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

static void Check(bool condition, const std::string &message)
{
    if (!condition)
    {
        throw std::runtime_error(message);
    }
}

static void AddFieldValue(PktData &data,
    const PktParserCfg &parser,
    const std::string &name,
    const std::string &value)
{
    const PktParserCfgField *field = parser.FindFieldByName(name);
    Check(field != nullptr, "missing field in test parser: " + name);
    PktDataValue dataValue(field->Schema());
    Check(dataValue.FromString(value) == 0,
        "failed to encode field in test packet: " + name);
    data.insert(dataValue);
}

int main()
{
    const auto suffix = std::chrono::steady_clock::now()
                            .time_since_epoch()
                            .count();
    const std::filesystem::path configPath =
        std::filesystem::temp_directory_path() /
        ("babyshark-packet-test-" + std::to_string(suffix) + ".xml");
    const std::filesystem::path tableConfigPath =
        std::filesystem::temp_directory_path() /
        ("babyshark-table-test-" + std::to_string(suffix) + ".xml");

    try
    {
        // The checked-in XML definitions are part of the supported input and
        // should continue to validate as parser configuration evolves.
        std::vector<std::filesystem::path> builtinFiles;
        for (const auto &entry:
            std::filesystem::directory_iterator(BABYSHARK_CONFIG_DIR))
        {
            if (entry.is_regular_file() && entry.path().extension() == ".xml")
            {
                builtinFiles.push_back(entry.path());
            }
        }
        std::sort(builtinFiles.begin(), builtinFiles.end());
        PktParserCfg builtinParser;
        for (const auto &file: builtinFiles)
        {
            Check(builtinParser.LoadFile(file.string()) == 0,
                "checked-in config failed to load: " + file.string());
        }
        Check(builtinParser.ProcessConfig() == 0,
            "checked-in parser configs failed validation");
        Check(builtinParser.FindFieldByName("igmp-v3-report.group-records") !=
                    nullptr &&
                builtinParser.FindFieldByName(
                    "igmp-v3-report.group-records")->DataFormat() ==
                    DataFormatIgmpV3Records,
            "IGMPv3 report field format was not loaded");
        Check(builtinParser.FindFieldByName(
                  "l2-1588-v2.correction-field") != nullptr &&
                builtinParser.FindFieldByName(
                    "l2-1588-v2.correction-field")->DataFormat() ==
                    DataFormatPtpCorrection,
            "PTP correction field format was not loaded from XML");

        ConfigData builtinViews;
        for (const auto &file: builtinFiles)
        {
            Check(builtinViews.LoadTablesFromXmlFile(file.string()) ==
                        STATUS_OK,
                "checked-in view config failed to load: " + file.string());
        }
        Check(builtinViews.ValidateViewFields(&builtinParser) == STATUS_OK,
            "checked-in view configs reference an unknown data field");

        // Duplicate field names only compare exact keys (or the name[n]
        // boundary), and ordered_hash_map stays consistent across duplicates.
        {
            auto makeUnsigned = [](const std::string &name, uint32_t bits,
                                    const std::string &value, bool hashed)
            {
                PktFieldSchema schema;
                schema.fullName = name;
                schema.dataType = DataTypeUnsigned;
                schema.dataFormat = DataFormatDec;
                schema.bitCount = bits;
                schema.isHashed = hashed;
                PktDataValue dataValue(schema);
                Check(dataValue.FromString(value) == 0,
                    "failed to encode test field " + name);
                return dataValue;
            };

            PktData pktData;
            pktData.insert(makeUnsigned("a", 8, "1", false));
            pktData.insert(makeUnsigned("a", 8, "2", false));
            // "ab" shares a prefix with "a" but must not be treated as a
            // duplicate of it.
            pktData.insert(makeUnsigned("ab", 8, "3", false));
            Check(pktData.count("a") == 1 && pktData.count("a[1]") == 1 &&
                    pktData.count("ab") == 1 &&
                    pktData.count("ab[1]") == 0,
                "duplicate-key detection used a prefix match");
            Check(pktData.size() == 3,
                "duplicate-key insertion desynchronized the ordered map");

            std::ordered_hash_map<std::string, int> ordered;
            ordered.insert({"k", 1});
            ordered.insert({"k", 2});
            Check(ordered.size() == 1 && ordered.key_at(0) == "k",
                "ordered_hash_map::insert was not idempotent");
            bool threw = false;
            try
            {
                (void)ordered[1];
            }
            catch (const std::out_of_range &)
            {
                threw = true;
            }
            Check(threw, "ordered_hash_map exposed a key it did not store");
        }

        // View regexes are cached, resolve in insertion order, and an invalid
        // pattern is a non-match instead of a UI-terminating exception.
        {
            auto makeField = [](const std::string &name,
                                 const std::string &value)
            {
                PktFieldSchema schema;
                schema.fullName = name;
                schema.dataType = DataTypeUnsigned;
                schema.dataFormat = DataFormatDec;
                schema.bitCount = 16;
                PktDataValue dataValue(schema);
                Check(dataValue.FromString(value) == 0,
                    "failed to encode regex test field " + name);
                return dataValue;
            };

            PktData pktData;
            pktData.insert(makeField("udp.dst-port", "1235"));
            pktData.insert(makeField("tcp.dst-port", "443"));
            Check(pktData.StringAt(".*\\.dst-port") == "1235",
                "regex field lookup was not deterministic");
            Check(pktData.StringAt("[") == "",
                "malformed regex did not degrade to a non-match");
        }

        // Byte-array fields hash their actual bytes, and a wide port field is
        // handled without relying on std::bad_variant_access.
        {
            PktFieldSchema byteSchema;
            byteSchema.fullName = "payload";
            byteSchema.dataType = DataTypeByteArray;
            byteSchema.dataFormat = DataFormatHex;
            byteSchema.bitCount = 16;
            byteSchema.isHashed = true;

            PktDataValue first(byteSchema);
            PktDataValue second(byteSchema);
            Check(first.FromString("aaaa") == 0 &&
                    second.FromString("bbbb") == 0,
                "failed to encode byte-array hash test");

            const std::hash<PktDataValue> hasher;
            Check(hasher(first) != hasher(second),
                "byte-array fields hashed to the same value");

            PktData firstPacket;
            PktData secondPacket;
            firstPacket.insert(first);
            secondPacket.insert(second);
            Check(firstPacket.hash() != secondPacket.hash(),
                "byte-array field bytes were not folded into the flow hash");

            PktFieldSchema wideSchema;
            wideSchema.fullName = "udp.dst-port";
            wideSchema.dataType = DataTypeUnsigned;
            wideSchema.dataFormat = DataFormatDec;
            wideSchema.bitCount = 40;
            wideSchema.isHashed = true;
            PktDataValue widePort(wideSchema);
            Check(widePort.FromString("1") == 0,
                "failed to encode wide port field");
            PktData widePacket;
            bool threw = false;
            try
            {
                widePacket.insert(widePort);
            }
            catch (...)
            {
                threw = true;
            }
            Check(!threw,
                "wide hashed port field escaped as an exception");
        }

        // The in-memory log store is bounded, preserves chronological order,
        // and records severity/module/message metadata.
        {
            LogStore &store = GetLogStore();
            store.Clear();
            Check(store.Count() == 0, "log store did not clear");
            LogWarning("test") << "warning " << 42;
            LogError("test") << "error";
            std::vector<LogRecord> records = store.Snapshot();
            Check(records.size() == 2 &&
                    records[0].severity == LogSeverity::Warning &&
                    records[0].module == "test" &&
                    records[0].message == "warning 42" &&
                    records[1].severity == LogSeverity::Error,
                "log store did not record structured messages");

            for (uint32_t idx = 0; idx < LOG_MESSAGE_MAX_COUNT + 5; idx++)
            {
                GetLogStore().Add(LogSeverity::Info,
                    "ring",
                    "entry-" + std::to_string(idx));
            }
            records = store.Snapshot();
            Check(records.size() == LOG_MESSAGE_MAX_COUNT &&
                    records.front().message == "entry-5" &&
                    records.back().message ==
                        "entry-" + std::to_string(LOG_MESSAGE_MAX_COUNT + 4),
                "log store ring buffer ordering or bounds are incorrect");
            store.Clear();
        }

        // PktStats exposes distinct data and wire counters and bandwidth.
        {
            PktStats stats;
            stats.AddToStats(100);
            stats.UpdateBandwidth(1000);
            Check(stats.TotalPkts() == 1 &&
                    stats.TotalDataBytes() == 100 &&
                    stats.TotalWireBytes() == 124,
                "PktStats data/wire byte totals are incorrect");
            Check(stats.DataBandwidth() == 800 &&
                    stats.WireBandwidth() == 992,
                "PktStats data/wire bandwidth are incorrect");
            Check(stats.PeakDataBandwidth() >= 800 &&
                    stats.PeakWireBandwidth() >= 992,
                "PktStats peak data/wire bandwidth are incorrect");

            double dataMbps[8] = {};
            double wireMbps[8] = {};
            stats.GetDataMbps(dataMbps, 8, 1000);
            stats.GetWireMbps(wireMbps, 8, 1000);
            double dataSum = 0.0;
            double wireSum = 0.0;
            for (uint32_t idx = 0; idx < 8; idx++)
            {
                dataSum += dataMbps[idx];
                wireSum += wireMbps[idx];
            }
            Check(dataSum > 0.0 && wireSum > dataSum,
                "PktStats data/wire series are incorrect");
        }

        // List accessors return snapshots/scoped views rather than pointers
        // whose lifetime ends when the list lock is released.
        {
            PktList list;
            const uint8_t raw[4] = {1, 2, 3, 4};
            PktData pkt(3, raw, sizeof(raw));
            struct timeval ts = {123, 456};
            list.AddEntry(pkt, ts);

            auto head = list.GetEntryFromHead(0);
            auto tail = list.GetEntryFromTail(0);
            Check(head.has_value() && tail.has_value() &&
                    head->pktNo == 0 && head->pkt.SrcPort() == 3 &&
                    head->ts.tv_sec == 123 && tail->pktNo == 0,
                "PktList snapshots returned incorrect entries");

            bool visited = false;
            Check(list.VisitEntryFromHead(0,
                      [&](const PktEntry &entry)
                      {
                          visited = (entry.pkt.RawPktLengthB() == 4);
                      }) &&
                    visited,
                "PktList scoped head accessor failed");
            Check(!list.VisitEntryFromHead(1,
                      [](const PktEntry &)
                      {
                      }),
                "PktList scoped accessor accepted an out-of-range index");

            list.Clear();
            Check(list.Count() == 0 && !list.GetEntryFromHead(0).has_value(),
                "PktList clear did not empty the list");
            Check(head->pkt.SrcPort() == 3,
                "PktList snapshot was invalidated by clearing the list");
        }

        {
            StreamList streams;
            const uint8_t raw[4] = {5, 6, 7, 8};
            streams.AddOrUpdate(std::make_unique<PktData>(
                7, raw, static_cast<uint32_t>(sizeof(raw))));

            std::shared_ptr<const PktData> packetSnapshot;
            bool visited = streams.VisitItem(0,
                [&](const StreamItem &item)
                {
                    if (item.IsInUse())
                    {
                        packetSnapshot = item.LastPktData();
                    }
                });
            Check(visited && packetSnapshot &&
                    packetSnapshot->SrcPort() == 7,
                "StreamList scoped accessor did not expose the stream packet");

            streams.SetSelectedIdx(0);
            Check(streams.ToggleSelectedLock(),
                "StreamList could not toggle the selected stream lock");
            bool locked = false;
            streams.VisitItem(0,
                [&](const StreamItem &item)
                {
                    locked = item.IsLocked();
                });
            Check(locked, "StreamList selected lock state was not updated");

            streams.Clear();
            Check(packetSnapshot && packetSnapshot->SrcPort() == 7,
                "StreamList packet snapshot was invalidated by clear");
            streams.VisitItem(0,
                [&](const StreamItem &item)
                {
                    Check(!item.IsInUse() && !item.IsLocked(),
                        "StreamList clear did not reset the stream item");
                });
        }

        // Decode an IGMPv3 report with one source and one 32-bit word of
        // auxiliary data. Aux Data Len is specified in words, not bytes.
        std::vector<uint8_t> igmpFrame(14 + 20 + 24, 0);
        igmpFrame[12] = 0x08;
        igmpFrame[13] = 0x00;
        igmpFrame[14] = 0x45;
        igmpFrame[16] = 0x00;
        igmpFrame[17] = 44;
        igmpFrame[22] = 64;
        igmpFrame[23] = 2;
        igmpFrame[26] = 192;
        igmpFrame[27] = 0;
        igmpFrame[28] = 2;
        igmpFrame[29] = 1;
        igmpFrame[30] = 224;
        igmpFrame[31] = 0;
        igmpFrame[32] = 0;
        igmpFrame[33] = 22;
        const size_t igmpOffset = 34;
        igmpFrame[igmpOffset] = 0x22;
        igmpFrame[igmpOffset + 7] = 1;
        const size_t recordOffset = igmpOffset + 8;
        igmpFrame[recordOffset] = 1;
        igmpFrame[recordOffset + 1] = 1; // one 32-bit auxiliary word
        igmpFrame[recordOffset + 3] = 1; // one source
        igmpFrame[recordOffset + 4] = 239;
        igmpFrame[recordOffset + 5] = 1;
        igmpFrame[recordOffset + 6] = 2;
        igmpFrame[recordOffset + 7] = 3;
        igmpFrame[recordOffset + 8] = 10;
        igmpFrame[recordOffset + 11] = 1;
        igmpFrame[recordOffset + 12] = 0xaa;
        igmpFrame[recordOffset + 13] = 0xbb;
        igmpFrame[recordOffset + 14] = 0xcc;
        igmpFrame[recordOffset + 15] = 0xdd;

        auto igmpParsed = PktParser::ParsePkt(&builtinParser,
            0,
            igmpFrame.data(),
            static_cast<uint32_t>(igmpFrame.size()));
        Check(igmpParsed != nullptr,
            "valid IGMPv3 report was rejected by the configured parser");
        const std::string igmpDecoded =
            igmpParsed->StringAt("igmp-v3-report.group-records");
        Check(igmpDecoded.find("239.1.2.3") != std::string::npos &&
                igmpDecoded.find("10.0.0.1") != std::string::npos &&
                igmpDecoded.find("auxiliary=4 bytes") != std::string::npos,
            "IGMPv3 group record fields were decoded incorrectly: " +
                igmpDecoded);

        igmpFrame[recordOffset + 1] = 2; // claims two words, only one present
        igmpParsed = PktParser::ParsePkt(&builtinParser,
            0,
            igmpFrame.data(),
            static_cast<uint32_t>(igmpFrame.size()));
        Check(igmpParsed != nullptr &&
                igmpParsed->StringAt("igmp-v3-report.group-records") ==
                    "<malformed IGMPv3 auxiliary data>",
            "truncated IGMPv3 auxiliary data was not rejected");

        PktParserCfgFormat numbersFormat("numbers");
        PktParserCfgField wideField(&numbersFormat,
            "wide",
            "unsigned",
            "dec",
            false,
            64,
            "DONE");
        PktDataValue wideValue(wideField.Schema());
        Check(wideValue.FromString("18446744073709551615") == 0,
            "64-bit unsigned value failed to parse");
        Check(wideValue.ToU64() == std::numeric_limits<uint64_t>::max(),
            "64-bit unsigned conversion truncated its value");
        Check(wideValue.ToString() == "18446744073709551615",
            "64-bit unsigned value formatted incorrectly");

        PktParserCfgField signedField(&numbersFormat,
            "signed-value",
            "signed",
            "dec",
            false,
            8,
            "DONE");
        PktDataValue signedValue(signedField.Schema());
        Check(signedValue.FromString("-12") == 0 &&
                signedValue.ToS32() == -12,
            "signed field did not preserve two's-complement values");

        PktParserCfgField correctionField(&numbersFormat,
            "correction-field",
            "unsigned",
            "ptp-correction",
            false,
            64,
            "DONE");
        PktDataValue correctionValue(correctionField.Schema());
        Check(correctionValue.FromString("98304") == 0 &&
                correctionValue.ToString() == "1.5 ns",
            "positive PTP correction field was not decoded as signed 48.16");
        Check(correctionValue.FromString(
                  std::to_string(std::numeric_limits<uint64_t>::max() - 32767)) == 0 &&
                correctionValue.ToString() == "-0.5 ns",
            "negative PTP correction field was not sign-extended correctly");

        pcap_iface_mgr::InterfaceSession filterTestSession(
            "filter-test", pcap_iface_mgr::MacAddress(),
            pcap_iface_mgr::Ipv4Address());
        Check(filterTestSession.set_filter("tcp") ==
                pcap_iface_mgr::Status::Ok,
            "valid capture filter did not compile on a dead Ethernet handle");
        Check(filterTestSession.set_filter("tcp and") ==
                pcap_iface_mgr::Status::Error,
            "invalid capture filter was accepted");

        {
            std::ofstream config(configPath);
            Check(config.good(), "cannot create temporary parser config");
            config << R"XML(
<format name="eth">
  <field name="dst-mac" type="mac-address" lengthBytes="6" next="ipv4" />
</format>
<format name="ipv4">
  <field name="version" type="unsigned" lengthBits="4" />
  <field name="ihl" type="unsigned" lengthBits="4" />
  <field name="options" type="bytearray" lengthField="ipv4.ihl" lengthUnit="words32" lengthAdjust="-5" />
  <field name="marker" type="unsigned" lengthBits="8" next="DONE" />
</format>
)XML";
        }

        PktParserCfg parser;
        Check(parser.LoadFile(configPath.string()) == 0,
            "parser config load failed");
        Check(parser.ProcessConfig() == 0,
            "parser config validation failed");

        // IHL=6 means one 32-bit options word. The following marker must begin
        // after all four option bytes.
        const std::vector<uint8_t> packet = {
            0x00, 0x11, 0x22, 0x33, 0x44, 0x55,
            0x46, 0xaa, 0xbb, 0xcc, 0xdd, 0xab};
        std::unique_ptr<PktData> parsed = PktParser::ParsePkt(
            &parser, 0, packet.data(), static_cast<uint32_t>(packet.size()));
        Check(parsed != nullptr, "valid packet with IPv4 options was rejected");
        Check(parsed->StringAt("ipv4.marker") == "171",
            "IPv4 options length shifted the following field incorrectly");
        Check(parsed->StringAt("ipv4.options").find("aa bb cc dd") !=
                std::string::npos,
            "dynamic options field did not retain its parsed bytes");

        PktData copied = *parsed;
        parsed.reset();
        Check(copied.StringAt("ipv4.marker") == "171",
            "copied packet lost its shared backing storage");

        // Reject invalid IHL and truncated options instead of wrapping a
        // length or reading beyond the captured bytes.
        std::vector<uint8_t> invalidIhl = packet;
        invalidIhl[6] = 0x44;
        GetLogStore().Clear();
        Check(!PktParser::ParsePkt(&parser,
                  0,
                  invalidIhl.data(),
                  static_cast<uint32_t>(invalidIhl.size())),
            "IPv4 IHL below five was accepted");
        {
            const std::vector<LogRecord> parseLogs =
                GetLogStore().Snapshot();
            Check(parseLogs.size() == 1 &&
                    parseLogs[0].severity == LogSeverity::Error &&
                    parseLogs[0].module == "parser" &&
                    parseLogs[0].message.find(
                        "below the minimum required by ipv4.ihl") !=
                        std::string::npos,
                "parser error was not routed to the log store");
        }
        Check(!PktParser::ParsePkt(&parser, 0, packet.data(), 10),
            "truncated IPv4 options were accepted");
        Check(!PktParser::ParsePkt(&parser,
                  0,
                  packet.data(),
                  ETH_MAX_PKT_LEN_B + 1),
            "packet larger than the receive buffer limit was accepted");

        // Regression: VLAN-tagged frames parse eth.typelen multiple times.
        // The parser must evaluate decisions using the latest parsed value,
        // not the first stored value for that field name.
        {
            std::vector<uint8_t> vlanUdp(14 + 4 + 20 + 8, 0);
            // Ethernet dst/src
            const std::vector<uint8_t> dst = {0x01, 0x00, 0x5e, 0x00, 0x00, 0x01};
            const std::vector<uint8_t> src = {0x00, 0x11, 0x22, 0x33, 0x44, 0x55};
            std::copy(dst.begin(), dst.end(), vlanUdp.begin());
            std::copy(src.begin(), src.end(), vlanUdp.begin() + 6);
            // VLAN tag: TPID 0x8100, TCI PCP=5 DEI=0 VID=100 => 0xA064
            vlanUdp[12] = 0x81; vlanUdp[13] = 0x00;
            vlanUdp[14] = 0xA0; vlanUdp[15] = 0x64;
            // Inner ethertype IPv4
            vlanUdp[16] = 0x08; vlanUdp[17] = 0x00;
            // IPv4 header (no options)
            size_t ip = 18;
            vlanUdp[ip + 0] = 0x45; // version/ihl
            vlanUdp[ip + 1] = 0x00; // dscp/ecn
            vlanUdp[ip + 2] = 0x00; vlanUdp[ip + 3] = 28; // total length
            vlanUdp[ip + 4] = 0x12; vlanUdp[ip + 5] = 0x34; // id
            vlanUdp[ip + 6] = 0x00; vlanUdp[ip + 7] = 0x00; // flags/frag
            vlanUdp[ip + 8] = 64;    // ttl
            vlanUdp[ip + 9] = 17;    // protocol UDP
            vlanUdp[ip + 10] = 0x00; vlanUdp[ip + 11] = 0x00; // checksum
            vlanUdp[ip + 12] = 192; vlanUdp[ip + 13] = 168; vlanUdp[ip + 14] = 1; vlanUdp[ip + 15] = 10;
            vlanUdp[ip + 16] = 239; vlanUdp[ip + 17] = 0;   vlanUdp[ip + 18] = 0; vlanUdp[ip + 19] = 1;
            // UDP header
            size_t udp = ip + 20;
            vlanUdp[udp + 0] = 0x04; vlanUdp[udp + 1] = 0xD2; // src 1234
            vlanUdp[udp + 2] = 0x04; vlanUdp[udp + 3] = 0xD3; // dst 1235
            vlanUdp[udp + 4] = 0x00; vlanUdp[udp + 5] = 8;    // length
            vlanUdp[udp + 6] = 0x00; vlanUdp[udp + 7] = 0x00; // checksum

            auto vlanParsed = PktParser::ParsePkt(&builtinParser,
                0,
                vlanUdp.data(),
                static_cast<uint32_t>(vlanUdp.size()));
            Check(vlanParsed != nullptr,
                "VLAN-tagged IPv4/UDP packet was rejected (possible repeated-field lookup bug)");
            Check(vlanParsed->StringAt("eth.ctag-vid") == "100",
                "VLAN VID was parsed incorrectly: " + vlanParsed->StringAt("eth.ctag-vid"));
            Check(vlanParsed->StringAt("ipv4.protocol") == "17",
                "inner IPv4 header was not parsed after VLAN tag");
            Check(vlanParsed->StringAt("udp.dst-port") == "1235",
                "UDP payload was not parsed after VLAN-tagged IPv4");
        }

        // Exercise the serializer path used by packet construction: a
        // schema-sized-zero byte array must still emit the bytes parsed from
        // its dynamic value.
        PktData txData;
        AddFieldValue(txData, parser, "eth.dst-mac", "00:11:22:33:44:55");
        AddFieldValue(txData, parser, "ipv4.version", "4");
        AddFieldValue(txData, parser, "ipv4.ihl", "6");
        AddFieldValue(txData, parser, "ipv4.options", "aabbccdd");
        AddFieldValue(txData, parser, "ipv4.marker", "171");

        PktBuilder builder;
        builder.BuildPacket(&parser, &txData);
        const std::vector<uint8_t> built = builder.PacketData();
        Check(built.size() == packet.size(),
            "builder omitted a dynamic byte-array field");
        Check(built[7] == 0xaa && built[8] == 0xbb && built[9] == 0xcc &&
                built[10] == 0xdd,
            "builder changed dynamic byte-array contents");

        // IPv6 text conversion must round-trip canonical and compressed forms.
        {
            IPv6Address address;
            Check(address.FromString("::1") == STATUS_OK &&
                    address.ToString() == "::1",
                "IPv6 ::1 did not round-trip: " + address.ToString());
            Check(address.FromString("::") == STATUS_OK &&
                    address.ToString() == "::",
                "IPv6 :: did not round-trip: " + address.ToString());
            Check(address.FromString("2001:db8::1") == STATUS_OK &&
                    address.ToString() == "2001:db8::1",
                "IPv6 compressed form did not round-trip: " +
                    address.ToString());
            Check(address.FromString("2001:db8:0:1:0:0:0:1") == STATUS_OK &&
                    address.ToString() == "2001:db8:0:1::1",
                "IPv6 zero-run compression is incorrect: " +
                    address.ToString());
            Check(address.FromString("2001:db8::1::2") == STATUS_ERROR,
                "malformed IPv6 address was accepted");
        }

        // Table config loading should accept single-field columns (with
        // default colors) and reject malformed tables without crashing.
        {
            {
                std::ofstream tableConfig(tableConfigPath);
                Check(tableConfig.good(), "cannot create temporary table config");
                tableConfig << R"XML(
<tables>
  <table name="Single">
    <column width="10">
      <field label="Dst" data="eth.dst-mac" />
    </column>
  </table>
</tables>
)XML";
            }
            ConfigData tableCfg;
            Check(tableCfg.LoadTablesFromXmlFile(tableConfigPath.string()) ==
                        STATUS_OK &&
                    tableCfg.Tables.size() == 1 &&
                    tableCfg.Tables[0]->size() == 1 &&
                    tableCfg.Tables[0]->at(0).header1.fgColor == ColorDefault &&
                    tableCfg.Tables[0]->at(0).recordRow1.bgColor ==
                        ColorDefault,
                "single-field table column did not load with default colors");

            {
                std::ofstream tableConfig(tableConfigPath);
                tableConfig << R"XML(
<tables>
  <table>
    <column width="10">
      <field label="Dst" data="eth.dst-mac" />
    </column>
  </table>
</tables>
)XML";
            }
            ConfigData badTableCfg;
            Check(badTableCfg.LoadTablesFromXmlFile(tableConfigPath.string()) ==
                        STATUS_ERROR &&
                    badTableCfg.Tables.empty(),
                "table with missing name was accepted");

            // View data fields must resolve to parser/stats/built-in fields.
            {
                std::ofstream tableConfig(tableConfigPath);
                tableConfig << R"XML(
<tables>
  <table name="L2">
    <column width="10">
      <field label="PCP" data="eth.ctag.pcp" />
    </column>
  </table>
</tables>
)XML";
            }
            ConfigData invalidViewCfg;
            Check(invalidViewCfg.LoadTablesFromXmlFile(
                      tableConfigPath.string()) == STATUS_OK &&
                    invalidViewCfg.ValidateViewFields(&builtinParser) ==
                        STATUS_ERROR,
                "view referencing a non-existent parser field was accepted");

            {
                std::ofstream tableConfig(tableConfigPath);
                tableConfig << R"XML(
<tables>
  <table name="L2">
    <column width="10">
      <field label="PCP" data="eth.ctag-pcp" />
    </column>
    <column width="10">
      <field label="Port" data=".*\.src-port" />
    </column>
    <column width="10">
      <field label="Bad" data="[unclosed" />
    </column>
  </table>
</tables>
)XML";
            }
            ConfigData regexViewCfg;
            Check(regexViewCfg.LoadTablesFromXmlFile(
                      tableConfigPath.string()) == STATUS_OK &&
                    regexViewCfg.ValidateViewFields(&builtinParser) ==
                        STATUS_ERROR,
                "malformed regex in view config was accepted");
            regexViewCfg.Tables[0]->at(2).recordRow1.dataField = "stats.packet-count";
            Check(regexViewCfg.ValidateViewFields(&builtinParser) == STATUS_OK,
                "valid parser/stats/regex view fields were rejected");
        }

        // Parser config validation must reject fixed types with the wrong
        // width instead of allowing unsafe field accessors.
        {
            {
                std::ofstream badConfig(configPath);
                badConfig << R"XML(
<format name="eth">
  <field name="dst-mac" type="mac-address" lengthBytes="4" next="DONE" />
</format>
)XML";
            }
            PktParserCfg badParser;
            Check(badParser.LoadFile(configPath.string()) != 0,
                "MAC-address field with a 4-byte length was accepted");

            {
                std::ofstream badConfig(configPath);
                badConfig << R"XML(
<format name="eth">
  <field name="wide" type="unsigned" lengthBytes="9" next="DONE" />
</format>
)XML";
            }
            PktParserCfg wideParser;
            Check(wideParser.LoadFile(configPath.string()) != 0,
                "unsigned field wider than 64 bits was accepted");
        }

        // Multi-format configs must be well-formed XML with a single root
        // element, and LoadFile must support both a bare <format> root and a
        // <formats> wrapper root.
        {
            tinyxml2::XMLDocument igmpDoc;
            Check(igmpDoc.LoadFile(
                      (std::filesystem::path(BABYSHARK_CONFIG_DIR) /
                          "format_igmp.xml").string().c_str()) ==
                        tinyxml2::XML_SUCCESS,
                "format_igmp.xml is not well-formed XML");
            const tinyxml2::XMLElement *pRoot = igmpDoc.RootElement();
            Check(pRoot != nullptr &&
                    pRoot->NextSiblingElement() == nullptr &&
                    igmpDoc.FirstChildElement("format") == nullptr,
                "format_igmp.xml does not have a single wrapper root element");

            {
                std::ofstream wrapped(configPath);
                wrapped << R"XML(
<formats>
  <format name="wrap-a">
    <field name="type" type="unsigned" lengthBytes="1"
        next="wrap-b.value" />
  </format>
  <format name="wrap-b">
    <field name="value" type="unsigned" lengthBytes="1" next="DONE" />
  </format>
</formats>
)XML";
            }
            PktParserCfg wrappedParser;
            Check(wrappedParser.LoadFile(configPath.string()) == 0 &&
                    wrappedParser.FindFieldByName("wrap-a.type") != nullptr &&
                    wrappedParser.FindFieldByName("wrap-b.value") != nullptr,
                "wrapper-root config did not load all formats");
        }

        // Full config reload must stage parser, table, and UI settings
        // together: a failed reload leaves live config untouched, and a
        // successful reload replaces removed/edited tables.
        {
            const auto reloadDir = std::filesystem::temp_directory_path() /
                ("babyshark-reload-test-" + std::to_string(suffix));
            std::filesystem::create_directories(reloadDir);
            for (const auto &file: builtinFiles)
            {
                std::filesystem::copy_file(file, reloadDir / file.filename());
            }
            // An absent user appearance file must not prevent parser/view
            // definitions from loading.
            const auto userCfg = reloadDir / "babyshark.xml";
            Data data(userCfg.string());
            data.ConfigDirs.clear();
            data.ConfigDirs.push_back(reloadDir.string());
            Check(data.LoadConfig() == STATUS_OK &&
                    data.Config.Tables.size() == 2 &&
                    data.GetParserCfg()->FindFieldByName("eth.src-mac") !=
                        nullptr,
                "initial load/reload did not load parser and both view tables");
            const void *pOldParser = data.GetParserCfg().get();
            const TableConfig *pOldL2 = data.Config.Tables[0].get();

            {
                std::ofstream viewL2(reloadDir / "view_l2.xml");
                viewL2 << R"XML(
<tables>
  <table name="L2">
    <column width="6">
      <field label="PCP" data="eth.ctag.pcp" />
    </column>
  </table>
</tables>
)XML";
            }
            Check(data.LoadConfig() == STATUS_ERROR &&
                    data.Config.Tables.size() == 2 &&
                    data.Config.Tables[0].get() == pOldL2 &&
                    data.GetParserCfg().get() == pOldParser,
                "failed reload modified live configuration");

            {
                std::ofstream viewL2(reloadDir / "view_l2.xml");
                viewL2 << R"XML(
<tables>
  <table name="L2 Reloaded">
    <column width="6">
      <field label="PCP" data="eth.ctag-pcp" />
    </column>
  </table>
</tables>
)XML";
            }
            std::filesystem::remove(reloadDir / "view_l3.xml");
            Check(data.LoadConfig() == STATUS_OK &&
                    data.Config.Tables.size() == 1 &&
                    data.Config.Tables[0]->GetName() == "L2 Reloaded" &&
                    data.GetParserCfg().get() != pOldParser,
                "successful reload did not replace all table layouts");

            {
                std::ofstream out(userCfg);
                out << "<appearance selectedTheme=\"midnightcommander\"/>\n";
            }
            Check(data.LoadConfig() == STATUS_OK &&
                    data.Config.GetSelectedThemeName() == "midnightcommander",
                "user appearance file was not loaded on reload");
            std::filesystem::remove_all(reloadDir);
        }

        // Interface discovery feeds both the UI list and the manager's
        // sessions, and SessionAt() must return shared ownership that survives
        // a subsequent reload removing the session.
        {
            Data data(configPath.string());
            Check(data.LoadInterfaces() == STATUS_OK,
                "interface discovery failed during tests");

            std::shared_ptr<pcap_iface_mgr::InterfaceSession> held;
            std::string heldName;
            if (data.InterfaceCount() > 0)
            {
                held = data.SessionAt(0);
                Check(held != nullptr && held->name() == data.InterfaceAt(0).name,
                    "SessionAt did not return the discovered session");
                if (held != nullptr)
                {
                    heldName = held->name();
                }
            }

            Check(data.LoadInterfaces() == STATUS_OK,
                "second interface discovery failed during tests");
            if (held != nullptr)
            {
                // The interface is typically still present, but the held
                // reference must remain valid either way.
                Check(held->name() == heldName,
                    "held interface session became invalid after reload");
            }
        }

        // The bounded capture handoff queue must be drained by the parsing
        // worker so captured frames reach the packet list and stream table.
        {
            Data data(configPath.string());
            data.ConfigDirs = {BABYSHARK_CONFIG_DIR};
            Check(data.LoadConfig() == STATUS_OK,
                "failed to load built-in configs for capture worker test");

            const uint8_t loopbackUdp[] = {
                0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
                0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
                0x08, 0x00,
                0x45, 0x00, 0x00, 0x21, 0x66, 0xb2, 0x40, 0x00, 0x40, 0x11,
                0xd6, 0x17,
                0x7f, 0x00, 0x00, 0x01, 0x7f, 0x00, 0x00, 0x01,
                0xd5, 0x43, 0x27, 0x0f, 0x00, 0x0d, 0xfe, 0x20,
                'h', 'e', 'l', 'l', 'o'
            };
            struct timeval ts = {1, 2};
            Check(data.EnqueueCapturedPacket(1,
                      loopbackUdp,
                      static_cast<uint32_t>(sizeof(loopbackUdp)),
                      ts),
                "capture queue rejected initial packet");

            bool drained = false;
            for (int attempt = 0; attempt < 100; ++attempt)
            {
                if (data.Lst.Count() == 1 && data.CaptureQueueDepth() == 0)
                {
                    drained = true;
                    break;
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(10));
            }
            Check(drained && data.CaptureDroppedPkts(1) == 0,
                "capture worker did not drain the queue into the packet list");

            bool streamPresent = false;
            Check(data.Streams.VisitItem(0,
                      [&streamPresent](const StreamItem &item)
                      {
                          streamPresent = item.IsInUse();
                      }) && streamPresent,
                "capture worker did not update the stream list");
        }

        std::filesystem::remove(configPath);
        std::filesystem::remove(tableConfigPath);
        std::cout << "Packet regression tests passed\n";
        return 0;
    }
    catch (const std::exception &error)
    {
        std::filesystem::remove(configPath);
        std::filesystem::remove(tableConfigPath);
        std::cerr << "Packet regression test failed: " << error.what() << '\n';
        return 1;
    }
}
