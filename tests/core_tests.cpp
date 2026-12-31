#include "colors.h"
#include "common.h"
#include "config.h"
#include "ipv4_address.h"
#include "ipv6_address.h"
#include "logstore.h"
#include "mac_address.h"
#include "mpls_label.h"
#include "pkt_builder.h"
#include "pkt_data.h"
#include "pkt_data_value.h"
#include "pkt_parser.h"
#include "pkt_parser_cfg.h"
#include "pkt_parser_cfg_field.h"
#include "pkt_parser_cfg_format.h"
#include "pktstats.h"
#include "streamitem.h"
#include "streamlist.h"
#include "table_cfg.h"
#include "theme.h"
#include "themes.h"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

static void Check(bool condition, const std::string &message)
{
    if (!condition)
    {
        throw std::runtime_error(message);
    }
}

template <class Fn> static void CheckThrows(Fn &&fn, const std::string &message)
{
    bool threw = false;
    try
    {
        fn();
    }
    catch (...)
    {
        threw = true;
    }
    Check(threw, message);
}

static PktFieldSchema MakeSchema(const std::string &name,
    DataType_t type,
    DataFormat_t format,
    uint32_t bits)
{
    PktFieldSchema schema;
    schema.fullName = name;
    schema.dataType = type;
    schema.dataFormat = format;
    schema.bitCount = bits;
    return schema;
}

static void WriteTempFile(const std::filesystem::path &path,
    const std::string &contents)
{
    std::ofstream out(path);
    Check(out.good(), "cannot create temporary test file: " + path.string());
    out << contents;
}

static bool LogContains(const std::string &needle)
{
    for (const auto &entry: GetLogStore().Snapshot())
    {
        if (entry.message.find(needle) != std::string::npos)
        {
            return true;
        }
    }
    return false;
}

int main()
{
    const auto suffix =
        std::chrono::steady_clock::now().time_since_epoch().count();
    const auto tempDir = std::filesystem::temp_directory_path() /
        ("babyshark-core-test-" + std::to_string(suffix));
    std::filesystem::create_directories(tempDir);
    const auto cfgPath = tempDir / "parser.xml";
    const auto appearancePath = tempDir / "appearance.xml";

    try
    {
        // Load the checked-in protocols for builder and round-trip tests.
        PktParserCfg builtin;
        for (const auto &entry:
            std::filesystem::directory_iterator(BABYSHARK_CONFIG_DIR))
        {
            if (entry.is_regular_file() && entry.path().extension() == ".xml")
            {
                Check(builtin.LoadFile(entry.path().string()) == 0,
                    "failed to load built-in config " + entry.path().string());
            }
        }
        Check(builtin.ProcessConfig() == 0,
            "built-in parser config failed validation");

        auto addField = [&builtin](PktData &data,
                            const std::string &name,
                            const std::string &value)
        {
            const PktParserCfgField *field = builtin.FindFieldByName(name);
            Check(field != nullptr, "missing built-in field " + name);
            PktDataValue v(field->Schema());
            Check(v.FromString(value) == 0,
                "failed to encode built-in field " + name);
            data.insert(v);
        };

        // PktBuilder: decision traversal, default values, and AutoFill of
        // udp.length / ipv4.total-length, then a parser round-trip.
        {
            PktData tx;
            addField(tx, "eth.dst-mac", "01:00:5e:00:00:01");
            addField(tx, "eth.src-mac", "00:11:22:33:44:55");
            addField(tx, "eth.typelen", "0x0800");
            addField(tx, "ipv4.version", "4");
            addField(tx, "ipv4.ihl", "5");
            addField(tx, "ipv4.protocol", "17");
            addField(tx, "ipv4.src-address", "192.168.1.10");
            addField(tx, "ipv4.dst-address", "239.0.0.1");
            addField(tx, "udp.src-port", "1234");
            addField(tx, "udp.dst-port", "1235");
            addField(tx, "udp.payload", "deadbeef");

            PktBuilder builder;
            builder.BuildPacket(&builtin, &tx);
            Check(tx.count("udp.length") == 1 &&
                    tx.at("udp.length").ToU32() == 12,
                "AutoFill did not derive udp.length from payload");
            Check(tx.count("ipv4.total-length") == 1 &&
                    tx.at("ipv4.total-length").ToU32() == 32,
                "AutoFill did not derive ipv4.total-length");

            const std::vector<uint8_t> built = builder.PacketData();
            Check(built.size() == 46,
                "builder produced unexpected packet size: " +
                    std::to_string(built.size()));
            Check(built[12] == 0x08 && built[13] == 0x00 && built[16] == 0x00 &&
                    built[17] == 0x20 && built[23] == 17 && built[26] == 192 &&
                    built[27] == 168 && built[28] == 1 && built[29] == 10 &&
                    built[38] == 0x00 && built[39] == 0x0c &&
                    built[42] == 0xde && built[43] == 0xad &&
                    built[44] == 0xbe && built[45] == 0xef,
                "builder emitted incorrect header/payload bytes");

            std::ostringstream builderOut;
            builderOut << builder;
            Check(builderOut.str().find("Packet length:") !=
                        std::string::npos &&
                    builderOut.str().find("de ad be ef") != std::string::npos,
                "PktBuilder stream output is incorrect");

            auto parsed = PktParser::ParsePkt(&builtin,
                0,
                built.data(),
                static_cast<uint32_t>(built.size()));
            Check(parsed != nullptr &&
                    parsed->StringAt("udp.dst-port") == "1235" &&
                    parsed->StringAt("udp.payload").find("de ad be ef") !=
                        std::string::npos &&
                    parsed->StringAt("ipv4.src-address") == "192.168.1.10",
                "built packet did not round-trip through the parser");
        }

        // PktBuilder: null arguments, defaults, missing values, cyclic config
        // guard, and AutoFill error branches.
        {
            PktBuilder builder;
            PktData empty;
            builder.BuildPacket(nullptr, &empty);
            builder.BuildPacket(&builtin, nullptr);
            Check(builder.PacketLengthBytes() == 0,
                "null BuildPacket arguments were not ignored");

            WriteTempFile(cfgPath, R"XML(
<format name="eth">
  <field name="dst-mac" type="unsigned" lengthBytes="1" default="42" next="DONE" />
</format>
)XML");
            PktParserCfg defaults;
            Check(defaults.LoadFile(cfgPath.string()) == 0 &&
                    defaults.ProcessConfig() == 0,
                "default-value config failed to load");
            builder.BuildPacket(&defaults, &empty);
            Check(builder.PacketData() == std::vector<uint8_t>{42},
                "builder did not emit a field default value");

            WriteTempFile(cfgPath, R"XML(
<format name="eth">
  <field name="dst-mac" type="unsigned" lengthBytes="1" next="DONE" />
</format>
)XML");
            PktParserCfg noDefaults;
            Check(noDefaults.LoadFile(cfgPath.string()) == 0 &&
                    noDefaults.ProcessConfig() == 0,
                "no-default config failed to load");
            GetLogStore().Clear();
            builder.BuildPacket(&noDefaults, &empty);
            Check(builder.PacketLengthBytes() == 0,
                "builder emitted bytes for a field with no value or default");
            Check(LogContains("no value for field eth.dst-mac"),
                "missing field value was not logged as a warning");

            WriteTempFile(cfgPath, R"XML(
<format name="eth">
  <field name="dst-mac" type="unsigned" lengthBytes="1" next="eth.dst-mac" />
</format>
)XML");
            PktParserCfg cyclic;
            Check(cyclic.LoadFile(cfgPath.string()) == 0 &&
                    cyclic.ProcessConfig() == 0,
                "cyclic config failed to load");
            GetLogStore().Clear();
            builder.BuildPacket(&cyclic, &empty);
            Check(builder.PacketLengthBytes() == 0 &&
                    LogContains("did not terminate"),
                "builder did not stop on a cyclic config");

            WriteTempFile(cfgPath, R"XML(
<formats>
  <format name="eth">
    <field name="dst-mac" type="unsigned" lengthBytes="1" next="DONE" />
  </format>
  <format name="udp">
    <field name="src-port" type="unsigned" lengthBytes="2" next="udp.payload" />
    <field name="payload" type="bytearray" lengthBytes="2" next="DONE" />
  </format>
</formats>
)XML");
            PktParserCfg noAutoFill;
            Check(noAutoFill.LoadFile(cfgPath.string()) == 0 &&
                    noAutoFill.ProcessConfig() == 0,
                "AutoFill error config failed to load");
            const PktParserCfgField *payloadField =
                noAutoFill.FindFieldByName("udp.payload");
            Check(payloadField != nullptr,
                "AutoFill config is missing udp.payload");
            PktData payloadOnly;
            PktDataValue payloadVal(payloadField->Schema());
            Check(payloadVal.FromString("aabb") == 0,
                "failed to encode payload for AutoFill test");
            payloadOnly.insert(payloadVal);
            GetLogStore().Clear();
            builder.BuildPacket(&noAutoFill, &payloadOnly);
            Check(LogContains("could not find udp.length"),
                "AutoFill did not report a missing udp.length field");

            WriteTempFile(cfgPath, R"XML(
<formats>
  <format name="eth">
    <field name="dst-mac" type="unsigned" lengthBytes="1" next="DONE" />
  </format>
  <format name="udp">
    <field name="length" type="unsigned" lengthBytes="2" next="DONE" />
  </format>
  <format name="ipv4">
    <field name="total-length" type="unsigned" lengthBytes="2" next="DONE" />
  </format>
</formats>
)XML");
            PktParserCfg noIhl;
            Check(noIhl.LoadFile(cfgPath.string()) == 0 &&
                    noIhl.ProcessConfig() == 0,
                "IPv4 IHL AutoFill error config failed to load");
            const PktParserCfgField *udpLengthField =
                noIhl.FindFieldByName("udp.length");
            Check(udpLengthField != nullptr,
                "AutoFill config is missing udp.length");
            PktData udpOnly;
            udpOnly.insert(
                PktDataValue(udpLengthField->Schema(), uint32_t{12}));
            GetLogStore().Clear();
            builder.BuildPacket(&noIhl, &udpOnly);
            Check(LogContains("could not find ipv4.ihl"),
                "AutoFill did not report a missing ipv4.ihl field");
        }

        // PktDataValue: conversions, comparisons, formatting, and errors.
        {
            const auto schema =
                MakeSchema("v", DataTypeUnsigned, DataFormatDec, 16);
            PktDataValue a(schema, uint32_t{10});
            PktDataValue b(schema, uint32_t{20});
            Check(a < b && a <= b && b > a && b >= a && a != b &&
                    a == PktDataValue(schema, uint32_t{10}),
                "PktDataValue comparison operators are inconsistent");
            Check(a.ToU32() == 10 && a.ToString() == "10",
                "unsigned value conversion/formatting failed");

            PktDataValue invalid;
            Check(!invalid.IsValid() && invalid.ToString() == "<invalid>" &&
                    invalid < a && a > invalid && invalid <= PktDataValue() &&
                    !(invalid != PktDataValue()),
                "invalid PktDataValue comparison/formatting failed");

            PktDataValue wideA(
                MakeSchema("wide", DataTypeUnsigned, DataFormatHex, 40),
                uint32_t{1});
            Check(wideA.ToString() == "0x0000000001",
                "wide hex field formatting failed");
            CheckThrows([&]() { (void)wideA.ToU32(); },
                "ToU32 accepted a 40-bit value");
            Check(wideA.ToU64() == 1, "ToU64 failed on a 40-bit value");
            CheckThrows([&]() { (void)invalid.ToU64(); },
                "ToU64 accepted an invalid value");
            CheckThrows([&]() { (void)invalid.ToS32(); },
                "ToS32 accepted an invalid value");
            Check(invalid.ToByteArray(nullptr, 0) == 0,
                "ToByteArray of a zero-bit value did not return the offset");

            uint8_t out[ETH_MAX_PKT_LEN_B + 1] = {};
            PktDataValue invalidSized(
                MakeSchema("bad", DataTypeUnsigned, DataFormatDec, 8));
            CheckThrows([&]() { (void)invalidSized.ToByteArray(out, 0); },
                "ToByteArray accepted a bufferless value");
            CheckThrows([&]()
                { (void)a.ToByteArray(out, ETH_MAX_PKT_LEN_B * 8); },
                "ToByteArray accepted an out-of-range bit offset");

            PktDataValue signedVal(
                MakeSchema("s", DataTypeInteger, DataFormatDec, 8));
            Check(signedVal.FromString("-5") == 0 && signedVal.ToS32() == -5 &&
                    signedVal.ToString() == "-5",
                "signed value round-trip failed");
            Check(signedVal.FromString("128") == -1 &&
                    signedVal.FromString("xyz") == -1,
                "out-of-range or malformed signed value was accepted");
            Check(PktDataValue(
                      MakeSchema("s", DataTypeInteger, DataFormatHex, 16))
                        .FromString("-1") == 0,
                "signed hex parse failed");

            PktDataValue unsignedVal(
                MakeSchema("u", DataTypeUnsigned, DataFormatDec, 8));
            Check(unsignedVal.FromString("256") == -1 &&
                    unsignedVal.FromString("-1") == -1 &&
                    unsignedVal.FromString("12x") == -1,
                "invalid unsigned value was accepted");

            PktDataValue macVal(
                MakeSchema("mac", DataTypeMacAddr, DataFormatMacAddr, 48));
            Check(macVal.FromString("01:02:03:04:05:06") == 0 &&
                    macVal.ToMacAddress().ToString() == "01-02-03-04-05-06" &&
                    macVal.ToString() == "01-02-03-04-05-06" &&
                    macVal.FromString("bad") == -1,
                "MAC address value conversion failed");
            CheckThrows(
                [&]()
                {
                    (void)PktDataValue(MakeSchema("mac",
                                           DataTypeMacAddr,
                                           DataFormatMacAddr,
                                           32))
                        .ToMacAddress();
                },
                "ToMacAddress accepted a 32-bit field");

            PktDataValue ipv4Val(
                MakeSchema("ip", DataTypeIpv4Addr, DataFormatIpv4Addr, 32));
            Check(ipv4Val.FromString("192.0.2.7") == 0 &&
                    ipv4Val.ToIPv4Address().ToString() == "192.0.2.7" &&
                    ipv4Val.ToString() == "192.0.2.7" &&
                    ipv4Val.FromString("192.0.2.8") == 0 &&
                    ipv4Val.ToIPv4Address().ToString() == "192.0.2.8",
                "IPv4 address value conversion failed");
            CheckThrows(
                [&]()
                {
                    (void)PktDataValue(MakeSchema("ip",
                                           DataTypeIpv4Addr,
                                           DataFormatIpv4Addr,
                                           16))
                        .ToIPv4Address();
                },
                "ToIPv4Address accepted a 16-bit field");

            PktDataValue ipv6Val(
                MakeSchema("ip6", DataTypeIpv6Addr, DataFormatIpv6Addr, 128));
            Check(ipv6Val.FromString("2001:db8::1") == 0 &&
                    ipv6Val.ToIPv6Address().ToString() == "2001:db8::1" &&
                    ipv6Val.ToString() == "2001:db8::1" &&
                    ipv6Val.FromString("not-an-address") == -1,
                "IPv6 address value conversion failed");
            CheckThrows(
                [&]()
                {
                    (void)PktDataValue(MakeSchema("ip6",
                                           DataTypeIpv6Addr,
                                           DataFormatIpv6Addr,
                                           32))
                        .ToIPv6Address();
                },
                "ToIPv6Address accepted a 32-bit field");

            PktDataValue mplsVal(
                MakeSchema("mpls", DataTypeUnsigned, DataFormatMplsLabel, 32));
            Check(mplsVal.FromString("0x00010203") == 0 &&
                    mplsVal.ToString().find("MPLS Label:") != std::string::npos,
                "MPLS label value formatting failed");

            PktDataValue hidden(
                MakeSchema("hidden", DataTypeUnsigned, DataFormatHidden, 8));
            Check(hidden.FromString("7") == 0 && hidden.ToString().empty(),
                "hidden field format was not suppressed");

            PktDataValue bytes(
                MakeSchema("bytes", DataTypeByteArray, DataFormatHex, 16));
            Check(bytes.FromString("aa bb") == 0 &&
                    bytes.ToString().find("aa bb") != std::string::npos &&
                    bytes.FromString("aabbcc") == -1 &&
                    bytes.FromString("a") == -1,
                "byte-array value conversion failed");

            PktDataValue correction(MakeSchema("correction",
                DataTypeUnsigned,
                DataFormatPtpCorrection,
                32));
            Check(correction.FromString("1") == 0 &&
                    correction.ToString() == "<invalid PTP correction field>",
                "invalid PTP correction schema was not rejected by formatter");

            Check(DataTypeFromString("integer") == DataTypeInteger &&
                    DataTypeFromString("unsigned") == DataTypeUnsigned &&
                    DataTypeFromString("mac-address") == DataTypeMacAddr &&
                    DataTypeFromString("ipv4-address") == DataTypeIpv4Addr &&
                    DataTypeFromString("ipv6-address") == DataTypeIpv6Addr &&
                    DataTypeFromString("bytearray") == DataTypeByteArray &&
                    DataTypeFromString("nope") == DataTypeUnknown,
                "DataTypeFromString did not map all types");
            Check(DataFormatFromString("default") == DataFormatUnknown &&
                    DataFormatFromString("dec") == DataFormatDec &&
                    DataFormatFromString("hex") == DataFormatHex &&
                    DataFormatFromString("hidden") == DataFormatHidden &&
                    DataFormatFromString("mac-address") == DataFormatMacAddr &&
                    DataFormatFromString("ipv4-address") ==
                        DataFormatIpv4Addr &&
                    DataFormatFromString("ipv6-address") ==
                        DataFormatIpv6Addr &&
                    DataFormatFromString("mpls-label") == DataFormatMplsLabel &&
                    DataFormatFromString("ptp-correction") ==
                        DataFormatPtpCorrection &&
                    DataFormatFromString("igmpv3-records") ==
                        DataFormatIgmpV3Records &&
                    DataFormatFromString("nope") == DataFormatUnknown,
                "DataFormatFromString did not map all formats");
            Check(DataTypeDefaultFormat(DataTypeMacAddr) == DataFormatMacAddr &&
                    DataTypeDefaultFormat(DataTypeIpv4Addr) ==
                        DataFormatIpv4Addr &&
                    DataTypeDefaultFormat(DataTypeIpv6Addr) ==
                        DataFormatIpv6Addr,
                "DataTypeDefaultFormat is incorrect");
        }

        // Address and low-level helpers.
        {
            MACAddress mac("aa-bb-cc-dd-ee-ff");
            Check(mac.ToString() == "aa-bb-cc-dd-ee-ff" && !mac.IsZero() &&
                    MACAddress("00:11:22:33:44:55").ToString() ==
                        "00-11-22-33-44-55" &&
                    MACAddress("001122334455").ToString() ==
                        "00-11-22-33-44-55" &&
                    MACAddress("zz").FromString("zz") == STATUS_ERROR,
                "MACAddress format parsing failed");
            Check(MACAddress("00:00:00:00:00:00").IsZero() &&
                    MACAddress("00:00:00:00:00:01") <
                        MACAddress("00:00:00:00:00:02") &&
                    MACAddress("00:00:00:00:00:02") >
                        MACAddress("00:00:00:00:00:01") &&
                    MACAddress("00:00:00:00:00:02") >=
                        MACAddress("00:00:00:00:00:02") &&
                    MACAddress("00:00:00:00:00:02") <=
                        MACAddress("00:00:00:00:00:02") &&
                    MACAddress("00:00:00:00:00:02") !=
                        MACAddress("00:00:00:00:00:01"),
                "MACAddress comparisons failed");
            std::ostringstream macOut;
            macOut << mac;
            Check(macOut.str() == "aa-bb-cc-dd-ee-ff",
                "MACAddress stream output failed");

            IPv4Address ip(239, 1, 2, 3);
            Check(ip.IsMulticast() && ip.ToUint32() == 0xef010203 &&
                    ip.ToString() == "239.1.2.3" &&
                    ip.ToMulticastMac().ToString() == "01-00-5e-01-02-03",
                "IPv4Address multicast/conversion failed");
            IPv4Address unicast(192, 0, 2, 1);
            Check(!unicast.IsMulticast() &&
                    unicast.FromString("192.0.2.1") == STATUS_OK &&
                    unicast < ip && ip > unicast && unicast <= unicast &&
                    unicast >= unicast &&
                    unicast == IPv4Address(192, 0, 2, 1) && unicast != ip,
                "IPv4Address parsing/comparisons failed");
            unicast = uint32_t{0xc0000201};
            Check(unicast.ToString() == "192.0.2.1" &&
                    unicast.FromString("bad") == STATUS_ERROR,
                "IPv4Address assignment/validation failed");
            std::ostringstream ipOut;
            ipOut << unicast;
            Check(ipOut.str() == "192.0.2.1",
                "IPv4Address stream output failed");

            const MplsLabel raw(uint32_t{0x00010203});
            Check(static_cast<uint32_t>(raw) == 0x00010203,
                "MplsLabel raw round-trip failed");
            const MplsLabel structured(0x12345, 3, true, 64);
            Check(static_cast<uint32_t>(structured) ==
                    ((0x12345u << 12) | (3u << 9) | (1u << 8) | 64u),
                "MplsLabel bit packing failed");
            std::ostringstream mplsOut;
            mplsOut << structured;
            Check(mplsOut.str().find("74565") != std::string::npos &&
                    mplsOut.str().find("true") != std::string::npos,
                "MplsLabel stream output failed");

            Check(stringToBool("true") && stringToBool("1") &&
                    !stringToBool("false") && !stringToBool("0") &&
                    !stringToBool("maybe"),
                "stringToBool did not handle all inputs");
            uint8_t bits[2] = {0xff, 0xff};
            BitClr(bits, 0);
            BitClr(bits, 8);
            Check(bits[0] == 0x7f && bits[1] == 0x7f,
                "BitClr cleared the wrong bits");
            std::string replaced = "a.b.c";
            replaceAll(replaced, ".", "-");
            Check(replaced == "a-b-c", "replaceAll failed");
            replaceAll(replaced, "", "x");
            Check(replaced == "a-b-c", "replaceAll with empty needle failed");
            std::ostringstream dump;
            HexDump(reinterpret_cast<const uint8_t *>("hi!"), 3, dump);
            Check(dump.str().find("68 69 21") != std::string::npos,
                "HexDump failed");
            std::ostringstream line;
            HexLine(reinterpret_cast<const uint8_t *>("hi!"), 3, line);
            Check(line.str() == "68 69 21 ", "HexLine failed");
            Check(getTimeUS() > 0, "getTimeUS returned zero");
        }

        // Colors, theme names, presets, and appearance XML round-trip.
        {
            const std::pair<Color_t, std::string> colors[] = {
                {ColorBlack,         "black"         },
                {ColorRed,           "red"           },
                {ColorGreen,         "green"         },
                {ColorYellow,        "yellow"        },
                {ColorBlue,          "blue"          },
                {ColorMagenta,       "magenta"       },
                {ColorCyan,          "cyan"          },
                {ColorWhite,         "white"         },
                {ColorBrightBlack,   "bright-black"  },
                {ColorBrightRed,     "bright-red"    },
                {ColorBrightGreen,   "bright-green"  },
                {ColorBrightYellow,  "bright-yellow" },
                {ColorBrightBlue,    "bright-blue"   },
                {ColorBrightMagenta, "bright-magenta"},
                {ColorBrightCyan,    "bright-cyan"   },
                {ColorBrightWhite,   "bright-white"  },
                {ColorDefault,       "default"       },
            };
            for (const auto &[color, name]: colors)
            {
                Check(StringToColor(name) == color &&
                        ColorToString(color) == name,
                    "color conversion failed for " + name);
            }
            Check(StringToColor("unknown-color") == ColorDefault &&
                    ColorToString(ColorDefault) == "default",
                "unknown color did not fall back to default");

            for (uint32_t i = 0; i < THEME_COLOR_COUNT; i++)
            {
                const char *name = ThemeColorEnumToString((ThemeColor)i);
                Check(name != nullptr && name[0] != '\0',
                    "missing theme color name");
            }
            Check(ThemeColorEnumToString((ThemeColor)THEME_COLOR_COUNT) ==
                    nullptr,
                "out-of-range theme color returned a name");

            ConfigData cfg;
            Check(cfg.GetThemes().GetCount() == 3 &&
                    cfg.GetSelectedThemeName() == "modearcroot" &&
                    cfg.GetSelectedThemeIndex() == 0,
                "built-in themes were not initialized");
            Check(cfg.GetThemes().NameToIndex("modearcroot") == 0 &&
                    cfg.GetThemes().NameToIndex("midnightcommander") == 1 &&
                    cfg.GetThemes().NameToIndex("dark") == 2 &&
                    cfg.GetThemes().NameToIndex("absent") == 0,
                "theme name lookup is incorrect");
            Check(cfg.GetThemeColor(THEME_COLOR_PRIMARY_BG) ==
                    cfg.GetSelectedTheme().colors[THEME_COLOR_PRIMARY_BG],
                "GetThemeColor did not read the selected theme");

            cfg.SetSelectedThemeIndex(1);
            Check(cfg.GetSelectedThemeName() == "midnightcommander",
                "SetSelectedThemeIndex failed");
            cfg.SetSelectedThemeIndex(9999);
            Check(cfg.GetSelectedThemeName() == "midnightcommander",
                "out-of-range SetSelectedThemeIndex changed selection");

            Theme custom = cfg.GetThemes().GetByName("dark");
            custom.name = "custom-theme";
            custom.colors[THEME_COLOR_HEADER_FG] = ColorBrightCyan;
            cfg.GetThemes().AddOrReplace(custom);
            cfg.SetSelectedThemeIndex(
                cfg.GetThemes().NameToIndex("custom-theme"));
            Check(cfg.GetSelectedThemeName() == "custom-theme" &&
                    cfg.GetThemeColor(THEME_COLOR_HEADER_FG) == ColorBrightCyan,
                "AddOrReplace did not install custom theme");

            Check(cfg.SaveToXmlFile(appearancePath.string()) == STATUS_OK,
                "SaveToXmlFile failed");
            ConfigData loaded;
            Check(loaded.LoadFromXmlFile(appearancePath.string()) ==
                        STATUS_OK &&
                    loaded.GetSelectedThemeName() == "custom-theme" &&
                    loaded.GetThemeColor(THEME_COLOR_HEADER_FG) ==
                        ColorBrightCyan,
                "appearance XML did not round-trip");
            Check(loaded.LoadFromXmlFile((tempDir / "missing.xml").string()) ==
                    STATUS_ERROR,
                "missing appearance XML was accepted");
            WriteTempFile(appearancePath, "<themes><theme/></themes>\n");
            Check(loaded.LoadFromXmlFile(appearancePath.string()) ==
                    STATUS_ERROR,
                "theme without a name was accepted");

            ConfigData copy;
            copy.CopyAppearanceFrom(loaded);
            Check(copy.GetSelectedThemeName() == "custom-theme",
                "CopyAppearanceFrom failed");
            loaded.SetSelectedThemeIndex(1);
            loaded.Swap(copy);
            Check(loaded.GetSelectedThemeName() == "custom-theme" &&
                    copy.GetSelectedThemeName() == "midnightcommander",
                "ConfigData::Swap failed");
        }

        // PktStats: counters, copy, SI formatting, and named stats fields.
        {
            PktStats stats;
            stats.AddToStats(1000);
            stats.AddOversizePkt();
            stats.AddOversizePkt();
            stats.AddUnsupportedPkt();
            Check(stats.TotalPkts() == 1 && stats.OversizePkts() == 2 &&
                    stats.UnsupportedPkts() == 1,
                "PktStats counters failed");
            PktStats statsCopy(stats);
            Check(statsCopy.TotalPkts() == 1 && statsCopy.OversizePkts() == 2 &&
                    statsCopy.UnsupportedPkts() == 1,
                "PktStats copy constructor lost counters");
            stats.SetOversizePkts(7);
            Check(stats.OversizePkts() == 7 && statsCopy.OversizePkts() == 2,
                "SetOversizePkts did not update only the target");

            Check(PktStats::IsStatsField("stats.packet-count") &&
                    PktStats::IsStatsField("stats.age-ms") &&
                    PktStats::IsStatsField("stats.data-bw-bps") &&
                    PktStats::IsStatsField("stats.wire-bw-bps") &&
                    PktStats::IsStatsField("stats.peak-data-bw-bps") &&
                    PktStats::IsStatsField("stats.peak-wire-bw-bps") &&
                    PktStats::IsStatsField("stats.data-bytes") &&
                    PktStats::IsStatsField("stats.wire-bytes") &&
                    !PktStats::IsStatsField("eth.dst-mac"),
                "IsStatsField did not recognize all stats fields");
            Check(stats.GetStatsByName("unknown") == "" &&
                    stats.GetStatsByName("stats.packet-count") == "1" &&
                    stats.GetStatsByName("stats.data-bytes") == "1000" &&
                    stats.GetStatsByName("stats.wire-bytes") == "1024" &&
                    !stats.GetStatsByName("stats.age-ms").empty(),
                "GetStatsByName returned unexpected stats text");
            stats.UpdateBandwidth(1000);
            Check(!stats.GetStatsByName("stats.data-bw-bps").empty() &&
                    !stats.GetStatsByName("stats.wire-bw-bps").empty() &&
                    !stats.GetStatsByName("stats.peak-data-bw-bps").empty() &&
                    !stats.GetStatsByName("stats.peak-wire-bw-bps").empty(),
                "GetStatsByName bandwidth formatting failed");

            char si[32] = {};
            Base10ToSIStr(1500000, si, sizeof(si));
            Check(std::string(si) == "1.50 M",
                "Base10ToSIStr M scaling failed");
            Base10ToSIStr(2000000000ull, si, sizeof(si));
            Check(std::string(si) == "2.00 G",
                "Base10ToSIStr G scaling failed");
            Base10ToSIStr(42, si, sizeof(si));
            Check(std::string(si) == "42",
                "Base10ToSIStr plain formatting failed");
            Base10ToSIStr(42, nullptr, 0); // must not crash

            stats.ClearStats();
            Check(stats.TotalPkts() == 0 && stats.OversizePkts() == 0 &&
                    stats.UnsupportedPkts() == 0,
                "ClearStats did not reset counters");
        }

        // StreamList / StreamItem: updates, navigation, compare, sort, aging.
        {
            StreamList streams;
            // The stream table groups packets by the hash of their hashed
            // fields, so the synthetic flows carry a hashed discriminator.
            PktFieldSchema flowSchema =
                MakeSchema("test.flow-id", DataTypeUnsigned, DataFormatDec, 8);
            flowSchema.isHashed = true;
            uint8_t raw[64] = {};
            auto makePacket = [&](uint32_t flow, uint32_t port, uint32_t bytes)
            {
                auto pPktData = std::make_unique<PktData>(port, raw, bytes);
                pPktData->insert(PktDataValue(flowSchema, uint32_t{flow}));
                return pPktData;
            };

            // VisitItem reports whether the slot exists, so liveness/state
            // helpers capture the visitor result instead.
            auto inUse = [&](uint32_t idx)
            {
                bool result = false;
                streams.VisitItem(idx,
                    [&](const StreamItem &item) { result = item.IsInUse(); });
                return result;
            };
            auto locked = [&](uint32_t idx)
            {
                bool result = false;
                streams.VisitItem(idx,
                    [&](const StreamItem &item) { result = item.IsLocked(); });
                return result;
            };
            auto pkts = [&](uint32_t idx)
            {
                uint64_t result = 0;
                streams.VisitItem(idx,
                    [&](const StreamItem &item) { result = item.TotalPkts(); });
                return result;
            };
            auto srcPort = [&](uint32_t idx)
            {
                uint32_t result = 0;
                streams.VisitItem(idx,
                    [&](const StreamItem &item)
                    { result = item.LastPktData()->SrcPort(); });
                return result;
            };

            streams.AddOrUpdate(nullptr); // no-op
            streams.AddOrUpdate(makePacket(1, 100, 60));
            streams.AddOrUpdate(makePacket(2, 200, 50));
            streams.AddOrUpdate(makePacket(1, 100, 60));
            Check(inUse(0) && inUse(1) && !inUse(2),
                "AddOrUpdate did not add/update two distinct flows");
            Check(pkts(0) == 2 && pkts(1) == 1,
                "matching flow hash did not update the existing stream");

            streams.SetSelectedIdx(10);
            Check(streams.SelectedIdx() == 10, "SetSelectedIdx failed");
            streams.SetSelectedIdx(STREAM_MAX_COUNT + 5);
            Check(streams.SelectedIdx() == 10,
                "SetSelectedIdx accepted an out-of-range index");
            streams.Home();
            Check(streams.SelectedIdx() == 0, "Home failed");
            streams.End();
            Check(streams.SelectedIdx() == STREAM_MAX_COUNT - 1, "End failed");
            streams.LineUp();
            Check(streams.SelectedIdx() == STREAM_MAX_COUNT - 2,
                "LineUp failed");
            streams.LineDown();
            Check(streams.SelectedIdx() == STREAM_MAX_COUNT - 1,
                "LineDown failed");
            streams.LineDown();
            Check(streams.SelectedIdx() == STREAM_MAX_COUNT - 1,
                "LineDown did not clamp at the end");
            streams.PageUp();
            Check(streams.SelectedIdx() ==
                    STREAM_MAX_COUNT - 1 - PAGE_SCROLL_DEFAULT_COUNT,
                "PageUp failed");
            streams.PageDown();
            Check(streams.SelectedIdx() == STREAM_MAX_COUNT - 1,
                "PageDown failed");
            streams.Home();
            streams.PageUp();
            Check(streams.SelectedIdx() == 0, "PageUp did not clamp at zero");

            streams.SetSelectedIdx(0);
            Check(streams.ToggleSelectedLock(), "ToggleSelectedLock failed");
            Check(locked(0),
                "ToggleSelectedLock did not lock the selected stream");
            Check(streams.ToggleSelectedLock(),
                "second ToggleSelectedLock failed");
            Check(!locked(0),
                "second ToggleSelectedLock did not unlock the stream");

            // StreamItem::Compare on packet fields and invalid/missing fields.
            // VisitItem holds the list lock, so the two items are captured
            // separately rather than nesting the visitors.
            {
                const StreamItem *pA = nullptr;
                const StreamItem *pB = nullptr;
                streams.VisitItem(0, [&](const StreamItem &a) { pA = &a; });
                streams.VisitItem(1, [&](const StreamItem &b) { pB = &b; });
                Check(pA != nullptr && pB != nullptr &&
                        pA->Compare("test.flow-id", *pB) < 0 &&
                        pB->Compare("test.flow-id", *pA) > 0 &&
                        pA->Compare("test.flow-id", *pA) == 0 &&
                        pA->Compare("missing-field", *pB) == 0 &&
                        pA->Compare("stats.data-bw-bps", *pB) == 0,
                    "StreamItem::Compare returned unexpected ordering");
            }

            streams.Sort("test.flow-id", false);
            Check(srcPort(0) == 100, "ascending stream sort failed");
            streams.Sort("test.flow-id", true);
            Check(srcPort(0) == 200, "descending stream sort failed");

            streams.ClearStats();
            Check(pkts(0) == 0, "StreamList::ClearStats failed");
            streams.UpdateStats();

            streams.RemoveOld(std::numeric_limits<uint64_t>::max());
            Check(inUse(0), "RemoveOld removed a fresh stream");
            streams.RemoveOld(0);
            Check(!inUse(0), "RemoveOld(0) did not expire streams");

            streams.Clear();
            Check(!inUse(0), "StreamList::Clear left entries in use");
        }

        // TableConfig geometry and TableData config binding.
        {
            ConfigData cfg;
            WriteTempFile(cfgPath, R"XML(
<tables>
  <table name="Geometry">
    <column width="10">
      <field label="A" data="eth.dst-mac" label-color-fg="cyan"
          data-color-bg="bright-black" />
      <field label="B" data="eth.src-mac" label-align="right"
          data-align="center" />
    </column>
    <column width="5">
      <field label="C" data="eth.typelen" />
    </column>
  </table>
</tables>
)XML");
            Check(cfg.LoadTablesFromXmlFile(cfgPath.string()) == STATUS_OK &&
                    cfg.Tables.size() == 1,
                "multi-field table config failed to load");
            TableConfig *table = cfg.Tables[0].get();
            Check(table->GetRowsPerRecord() == 2 &&
                    table->CalcTableWidth() == 17 &&
                    table->CalcFieldStartPos(0) == 0 &&
                    table->CalcFieldStartPos(1) == 12,
                "TableConfig geometry calculations failed");
            Check(table->at(0).header1.fgColor == ColorCyan &&
                    table->at(0).recordRow1.bgColor == ColorBrightBlack,
                "two-field column colors were not applied");
            TableData data;
            data.SetConfig(table);
            Check(table->size() == 2 && table->GetName() == "Geometry",
                "TableData::SetConfig could not bind the table");

            WriteTempFile(cfgPath,
                "<tables><table name=\"Bad\">"
                "<column width=\"0\"><field label=\"A\" data=\"x\"/></column>"
                "</table></tables>\n");
            ConfigData badWidth;
            Check(badWidth.LoadTablesFromXmlFile(cfgPath.string()) ==
                    STATUS_ERROR,
                "column with zero width was accepted");
            WriteTempFile(cfgPath,
                "<tables><table name=\"Bad\"><column width=\"10\"/>"
                "</table></tables>\n");
            ConfigData noField;
            Check(noField.LoadTablesFromXmlFile(cfgPath.string()) ==
                    STATUS_ERROR,
                "column without a field was accepted");
        }

        // PktParserCfg: error paths, Swap, SetStart, and FindNodeByName.
        {
            const std::string badConfigs[] = {
                "<format/>",
                "<format name=\"eth\"><bogus/></format>",
                "<format name=\"eth\"><field type=\"unsigned\" "
                "lengthBytes=\"1\"/></format>",
                "<format name=\"eth\"><field name=\"a\" "
                "lengthBytes=\"1\"/></format>",
                "<format name=\"eth\"><field name=\"a\" type=\"nope\" "
                "lengthBytes=\"1\"/></format>",
                "<format name=\"eth\"><field name=\"a\" type=\"unsigned\" "
                "format=\"bogus\" lengthBytes=\"1\"/></format>",
                "<format name=\"eth\"><field name=\"a\" type=\"unsigned\" "
                "lengthField=\"\"/></format>",
                "<format name=\"eth\"><field name=\"a\" type=\"unsigned\" "
                "lengthBytes=\"1\" lengthBits=\"8\"/></format>",
                "<format name=\"eth\"><field name=\"a\" type=\"unsigned\" "
                "lengthField=\"eth.b\" lengthBytes=\"1\"/></format>",
                "<format name=\"eth\"><field name=\"a\" type=\"bytearray\" "
                "lengthBytes=\"1\" lengthUnit=\"bytes\"/></format>",
                "<format name=\"eth\"><field name=\"b\" type=\"unsigned\" "
                "lengthBytes=\"1\"/><field name=\"a\" type=\"bytearray\" "
                "lengthField=\"eth.b\" lengthUnit=\"nibbles\"/></format>",
                "<format name=\"eth\"><field name=\"b\" type=\"unsigned\" "
                "lengthBytes=\"1\"/><field name=\"a\" type=\"bytearray\" "
                "lengthField=\"eth.b\" lengthAdjust=\"nope\"/></format>",
                "<format name=\"eth\"><field name=\"a\" type=\"unsigned\" "
                "lengthBytes=\"9\"/></format>",
                "<format name=\"eth\"><decision name=\"d\"/></format>",
                "<format name=\"eth\"><decision name=\"d\" "
                "compareField=\"eth.a\"/></format>",
                "<format name=\"eth\"><field name=\"a\" type=\"unsigned\" "
                "lengthBytes=\"1\" next=\"missing\"/></format>",
                "<format name=\"eth\"><field name=\"a\" type=\"unsigned\" "
                "lengthBytes=\"1\" lengthField=\"missing\"/></format>",
                "<format name=\"eth\"><field name=\"a\" type=\"mac-address\" "
                "lengthBytes=\"6\" lengthField=\"eth.b\"/></format>",
                "<format name=\"eth\"><decision name=\"d\" "
                "compareField=\"eth.a\" compareValue=\"1\" "
                "trueNext=\"missing\"/></format>",
                "<format name=\"eth\"><decision name=\"d\" "
                "compareField=\"eth.a\" compareValue=\"1\" "
                "falseNext=\"missing\"/></format>",
                "<format name=\"eth\"><decision name=\"d\" "
                "compareField=\"missing\" compareValue=\"1\"/></format>",
                "<format name=\"eth\"><field name=\"dst-mac\" "
                "type=\"mac-address\" lengthBytes=\"6\"/><field name=\"a\" "
                "type=\"unsigned\" lengthBytes=\"1\"/><decision name=\"d\" "
                "compareField=\"eth.a\" compareValue=\"999\"/></format>",
                "<format name=\"other\"><field name=\"a\" type=\"unsigned\" "
                "lengthBytes=\"1\"/></format>",
                "<format name=\"eth\"><field name=\"a\"",
            };
            uint32_t idx = 0;
            for (const auto &xml: badConfigs)
            {
                WriteTempFile(cfgPath, xml);
                PktParserCfg parser;
                const int loadResult = parser.LoadFile(cfgPath.string());
                const int processResult =
                    (loadResult == 0) ? parser.ProcessConfig() : 0;
                Check(loadResult != 0 || processResult != 0,
                    "malformed parser config was accepted (case " +
                        std::to_string(idx) + ")");
                ++idx;
            }

            // Declarative dynamic lengths: a custom unit and adjustment shift
            // the following field without any protocol-specific name checks
            // in the parser.
            WriteTempFile(cfgPath, R"XML(
<formats>
  <format name="eth">
    <field name="dst-mac" type="mac-address" lengthBytes="6" next="noProto" />
  </format>
  <format name="noProto">
    <field name="count" type="unsigned" lengthBytes="1" />
    <field name="options" type="bytearray" lengthField="noProto.count"
        lengthUnit="words32" lengthAdjust="-1" />
    <field name="marker" type="unsigned" lengthBytes="1" next="DONE" />
  </format>
</formats>
)XML");
            PktParserCfg unitsCfg;
            Check(unitsCfg.LoadFile(cfgPath.string()) == 0 &&
                    unitsCfg.ProcessConfig() == 0,
                "declarative length config failed to load");
            const PktParserCfgField *optionsField =
                unitsCfg.FindFieldByName("noProto.options");
            Check(optionsField != nullptr &&
                    optionsField->LengthUnitBits() == 32 &&
                    optionsField->LengthAdjust() == -1,
                "declarative length metadata was not preserved");
            // count = 3 -> (3 - 1) * 32 bits = 8 option bytes, then marker.
            std::vector<uint8_t> unitPacket(6 + 1 + 8 + 1, 0);
            unitPacket[6] = 3;
            unitPacket[15] = 77;
            std::unique_ptr<PktData> unitParsed = PktParser::ParsePkt(&unitsCfg,
                0,
                unitPacket.data(),
                static_cast<uint32_t>(unitPacket.size()));
            Check(unitParsed != nullptr &&
                    unitParsed->StringAt("noProto.marker") == "77",
                "declarative length unit/adjustment decoded the wrong width");

            WriteTempFile(cfgPath, R"XML(
<format name="eth">
  <field name="dst-mac" type="unsigned" lengthBytes="1" next="DONE" />
</format>
)XML");
            PktParserCfg first;
            Check(first.LoadFile(cfgPath.string()) == 0 &&
                    first.ProcessConfig() == 0,
                "valid swap config failed to load");
            PktParserCfg second;
            second.Swap(first);
            Check(second.FindFieldByName("eth.dst-mac") != nullptr &&
                    second.FindNodeByName("eth.dst-mac[1]") != nullptr &&
                    first.FindFieldByName("eth.dst-mac") == nullptr,
                "PktParserCfg::Swap or subscripted lookup failed");
            second.SetStart(nullptr);
            Check(second.Start() == nullptr, "PktParserCfg::SetStart failed");

            const uint8_t dummy[4] = {1, 2, 3, 4};
            GetLogStore().Clear();
            Check(!PktParser::ParsePkt(nullptr, 0, dummy, sizeof(dummy)),
                "ParsePkt accepted a null config");
            Check(!PktParser::ParsePkt(&second, 0, nullptr, 4),
                "ParsePkt accepted null packet data with nonzero length");
            Check(PktParser::ParsePkt(&second, 0, nullptr, 0) != nullptr,
                "ParsePkt rejected a zero-length packet");
        }

        std::filesystem::remove_all(tempDir);
        std::cout << "Core unit tests passed\n";
        return 0;
    }
    catch (const std::exception &error)
    {
        std::filesystem::remove_all(tempDir);
        std::cerr << "Core unit test failed: " << error.what() << '\n';
        return 1;
    }
}
