// Q4: CRC receiver (Windows Winsock / Linux sockets), UDP port 8080.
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
using AddrLen = int;
#define BAD_SOCKET INVALID_SOCKET
#else
#include <arpa/inet.h>
#include <sys/socket.h>
#include <unistd.h>
using Socket = int;
using AddrLen = socklen_t;
#define BAD_SOCKET -1
#endif

string remainder(string bits, const string& g) {
    for (size_t i = 0; i + g.size() <= bits.size(); ++i)
        if (bits[i] == '1')
            for (size_t j = 0; j < g.size(); ++j)
                bits[i+j] = bits[i+j] == g[j] ? '0' : '1';
    return bits.substr(bits.size() - g.size() + 1);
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
string hex32(uint32_t n) {
    ostringstream out;
    out << hex << uppercase << setfill('0') << setw(8) << n;
    return out.str();
}
int digit(char c) {
    if (c >= '0' && c <= '9') return c-'0';
    if (c >= 'A' && c <= 'F') return c-'A'+10;
    if (c >= 'a' && c <= 'f') return c-'a'+10;
    return -1;
}
bool unhex(const string& hex, string& bytes) {
    if (hex.size() % 2) return false;
    for (size_t i = 0; i < hex.size(); i += 2) {
        int a = digit(hex[i]), b = digit(hex[i+1]);
        if (a < 0 || b < 0) return false;
        bytes += static_cast<char>(16*a+b);
    }
    return true;
}
bool checkEthernet(const string& packet) {
    string frame;
    if (!unhex(packet.substr(2), frame) || frame.size() < 64 || frame.size() > 1518) return false;
    size_t n = frame.size() - 4;
    uint32_t received = 0;
    for (int i = 0; i < 4; ++i)
        received |= uint32_t((unsigned char)frame[n+i]) << (8*i);
    uint32_t calculated = crc32(frame.substr(0,n));
    cout << "Mode: Ethernet CRC-32\nFrame bytes: " << frame.size()
         << "\nReceived FCS:   0x" << hex32(received)
         << "\nCalculated FCS: 0x" << hex32(calculated) << '\n';
    if (received != calculated) return false;
    // Lab input excludes NUL characters; remove trailing zero padding for display.
    string data = frame.substr(14, n-14);
    while (!data.empty() && data.back() == '\0') data.pop_back();
    cout << "Decoded message: " << data << '\n';
    return true;
}
bool checkAscii(const string& packet) {
    size_t sep = packet.find('|', 2);
    if (packet.size() < 3 || packet[1] != '|' || sep == string::npos || (packet[0] != '7' && packet[0] != '8')) return false;
    int width = packet[0] - '0';
    string g = packet.substr(2, sep-2), bits = packet.substr(sep+1);
    if (g.size() < 2 || g.size() > 33 || g.front() != '1' || g.back() != '1' || g.find_first_not_of("01") != string::npos || bits.find_first_not_of("01") != string::npos || bits.size() < g.size()-1+(size_t)width) return false;
    size_t dataLen = bits.size() - (g.size()-1);
    if (dataLen % width) return false;
    string r = remainder(bits, g);
    cout << "Mode: " << width << "-bit ASCII\nGenerator: " << g
         << "\nReceived codeword: " << bits << "\nRemainder: " << r << '\n';
    if (r.find('1') != string::npos) return false;
    string text;
    for (size_t i = 0; i < dataLen; i += width) {
        int value = 0;
        for (int j = 0; j < width; ++j) value = value*2 + bits[i+j]-'0';
        text += static_cast<char>(value);
    }
    cout << "Decoded message: " << text << '\n';
    return true;
}
int main() {
#ifdef _WIN32
    WSADATA w;
    if (WSAStartup(MAKEWORD(2,2), &w) != 0) return 1;
#endif
    Socket s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s == BAD_SOCKET) { cerr << "Socket failed\n"; return 1; }
    sockaddr_in addr{};
    addr.sin_family = AF_INET; addr.sin_port = htons(8080); addr.sin_addr.s_addr = htonl(INADDR_ANY);
    if (bind(s, (sockaddr*)&addr, sizeof(addr)) != 0) { cerr << "Bind failed; port 8080 may be busy\n"; return 1; }
    cout << "=== CRC RECEIVER ===\nWaiting on UDP port 8080 (Ctrl+C to stop)...\n" << flush;
    while (true) {
        char buf[4096]; sockaddr_in peer{}; AddrLen len = sizeof(peer);
        int n = recvfrom(s, buf, sizeof(buf), 0, (sockaddr*)&peer, &len);
        if (n <= 0) continue;
        string packet(buf,n);
        cout << "\nReceived UDP payload: " << packet << '\n';
        bool ok = packet.rfind("E|",0) == 0 ? checkEthernet(packet) : checkAscii(packet);
        string reply = ok ? "ACK" : "NACK";
        cout << (ok ? "No error detected" : "Error detected or invalid frame") << " -> " << reply << '\n' << flush;
        sendto(s, reply.data(), (int)reply.size(), 0, (sockaddr*)&peer, len);
    }
}
