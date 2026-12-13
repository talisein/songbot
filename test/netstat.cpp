import std;
import boost.ut;

#include "netstat.hpp"

int main()
{
    using namespace boost::ut;
    using namespace std::literals;

    const auto find = [](const std::vector<netstat::counter>& cs, std::string_view group, std::string_view field)
        -> std::optional<std::int64_t> {
        for (const auto& c : cs) {
            if (c.group == group && c.field == field) {
                return c.value;
            }
        }
        return std::nullopt;
    };

    "Header and value lines are zipped per group"_test = [&] {
        const auto cs = netstat::parse(
            "Ip: Forwarding DefaultTTL\n"
            "Ip: 1 64\n"
            "Tcp: RtoAlgorithm MaxConn RetransSegs\n"
            "Tcp: 1 -1 42\n");
        expect(eq(5UZ, cs.size()));
        expect(find(cs, "Tcp", "MaxConn") == -1);
        expect(find(cs, "Tcp", "RetransSegs") == 42);
        expect(find(cs, "Ip", "DefaultTTL") == 64);
    };

    "A mismatched pair is skipped and the next pair still parses"_test = [&] {
        const auto cs = netstat::parse(
            "TcpExt: SyncookiesSent TCPTimeouts\n"
            "TcpExt: 0\n"
            "IpExt: InOctets\n"
            "IpExt: 123\n");
        expect(not find(cs, "TcpExt", "TCPTimeouts").has_value());
        expect(find(cs, "IpExt", "InOctets") == 123);
    };

    "This process's own namespace has TCP counters"_test = [&] {
        const auto cs = netstat::read_tcp_counters();
        expect(find(cs, "Tcp", "RetransSegs").has_value());
        expect(find(cs, "TcpExt", "TCPTimeouts").has_value());
        expect(find(cs, "IpExt", "InOctets").has_value());
        expect(not find(cs, "Udp", "InDatagrams").has_value());
    };
}
