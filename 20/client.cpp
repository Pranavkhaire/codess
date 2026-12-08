// Q4: CRC sender (Windows Winsock / Linux sockets), UDP port 8080.
#include <iostream>
#include <string>
#include <cstdint>
#include <iomanip>
#include <sstream>
using namespace std;
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
using Socket = SOCKET;
#define CLOSE closesocket
#define BAD_SOCKET INVALID_SOCKET
#else
#include <arpa/inet.h>
#include <sys/socket.h>
#include <unistd.h>
using Socket = int;
#define CLOSE close
#define BAD_SOCKET -1
#endif

string remainder(string bits, const string& g) {
    for (size_t i = 0; i + g.size() <= bits.size(); ++i)
        if (bits[i] == '1')
            for (size_t j = 0; j < g.size(); ++j)
                bits[i+j] = bits[i+j] == g[j] ? '0' : '1';
    return bits.substr(bits.size() - g.size() + 1);
}
string asciiBits(const string& text, int width) {
    string bits;
    for (unsigned char c : text)
        for (int i = width - 1; i >= 0; --i)
            bits += ((c >> i) & 1) ? '1' : '0';
    return bits;
}
uint32_t crc32(const string& data) {
    uint32_t crc = 0xFFFFFFFFu;
    for (unsigned char c : data) {
        crc ^= c;
        for (int i = 0; i < 8; ++i)
            crc = (crc >> 1) ^ ((crc & 1) ? 0xEDB88320u : 0u);
    }
    return crc ^ 0xFFFFFFFFu;
}
string hexBytes(const string& bytes) {
    ostringstream out;
    out << hex << uppercase << setfill('0');
    for (unsigned char c : bytes) out << setw(2) << (unsigned)c;
    return out.str();
}
string hex32(uint32_t n) {
    ostringstream out;
    out << hex << uppercase << setfill('0') << setw(8) << n;
    return out.str();
}
string ethernetFrame(const string& data) {
    // Ethernet II: example locally administered MACs, experimental EtherType.
    string frame("\x02\x00\x00\x00\x00\x02\x02\x00\x00\x00\x00\x01\x88\xB5", 14);
    frame += data;
    if (frame.size() < 60) frame.resize(60, '\0'); // zero padding
    uint32_t fcs = crc32(frame);
    cout << "Ethernet FCS: 0x" << hex32(fcs) << '\n';
    for (int i = 0; i < 4; ++i) frame += static_cast<char>((fcs >> (8*i)) & 0xFF);
    return frame;
}
bool exchange(Socket s, const string& packet, string& reply) {
    cout << "Sent UDP payload: " << packet << '\n';
    if (send(s, packet.data(), (int)packet.size(), 0) != (int)packet.size()) return false;
    char buf[128];
    int n = recv(s, buf, sizeof(buf), 0);
    if (n <= 0) return false;
    reply.assign(buf, n);
    cout << "Receiver response: " << reply << '\n';
    return true;
}
int main() {
    cout << "=== CRC SENDER ===\n1. 7-bit ASCII CRC\n2. 8-bit ASCII CRC\n3. Ethernet CRC-32\n";
    cout << "Mode: ";
    int mode;
    if (!(cin >> mode) || mode < 1 || mode > 3) { cerr << "Invalid mode\n"; return 1; }
    cin.ignore(10000, '\n');
    string ip, data, g = "1101", good, bad;
    cout << "Receiver IPv4 (Enter for 127.0.0.1): "; getline(cin, ip);
    if (ip.empty()) ip = "127.0.0.1";
    cout << "Enter ASCII message: "; getline(cin, data);
    if (data.empty() || data.size() > (mode == 3 ? 1500u : 128u)) {
        cerr << "Message empty or too long\n"; return 1;
    }
    for (unsigned char c : data) if (c > 127) { cerr << "Use ASCII characters only\n"; return 1; }
    size_t dataBitCount;
    string frame, bits, prefix;
    if (mode != 3) {
        int width = mode == 1 ? 7 : 8;
        cout << "Generator (Enter for 1101): "; getline(cin, g);
        if (g.empty()) g = "1101";