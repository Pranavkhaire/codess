#include <iostream>
#include <string>
#include <bitset>
#include <cstdint>
using namespace std;

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
using Sock = SOCKET;
#define CLOSE closesocket
#define INVALID INVALID_SOCKET
#else
#include <arpa/inet.h>
#include <sys/socket.h>
#include <unistd.h>
using Sock = int;
#define CLOSE close
#define INVALID -1
#endif

// Original normal CRC: modulo-2 division.
string divideCRC(string data, const string& g) {
    for (size_t i = 0; i + g.size() <= data.size(); i++)
        if (data[i] == '1')
            for (size_t j = 0; j < g.size(); j++)
                data[i+j] = (data[i+j] == g[j]) ? '0' : '1';
    return data.substr(data.size() - g.size() + 1);
}

// Added: Ethernet CRC-32 (IEEE 802.3).
uint32_t crc32(const string& data) {
    uint32_t crc = 0xFFFFFFFFu;
    for (unsigned char c : data) {
        crc ^= c;
        for (int i = 0; i < 8; i++)
            crc = (crc >> 1) ^ ((crc & 1) ? 0xEDB88320u : 0u);
    }
    return crc ^ 0xFFFFFFFFu;
}

// TCP is a byte stream; newline separates application messages.
bool sendLine(Sock s, string msg) {
    msg += '\n';
    for (size_t i = 0; i < msg.size();) {
        int n = send(s, msg.data()+i, int(msg.size()-i), 0);
        if (n <= 0) return false;
        i += n;
    }
    return true;
}
bool readLine(Sock s, string& msg) {
    msg.clear();
    char c;
    while (recv(s, &c, 1, 0) == 1) {
        if (c == '\n') return true;
        msg += c;
        if (msg.size() > 16000) return false;
    }
    return false;
}

int main(int argc, char* argv[]) {
    int mode, pos;
    string data, g, codeword, prefix;
    cout << "1. Normal CRC\n2. Ethernet CRC-32\nSelect mode: ";
    if (!(cin >> mode) || (mode != 1 && mode != 2)) return 1;
    cout << "Enter 7/8-bit ASCII data: ";
    if (!(cin >> data) || (data.size() != 7 && data.size() != 8)
        || data.find_first_not_of("01") != string::npos
        || (data.size() == 8 && data[0] != '0')) {
        cout << "Enter a valid 7-bit ASCII value (or 8 bits with leading 0).\n";
        return 1;
    }

    size_t offset = 0;
    if (mode == 1) {
        cout << "Enter generator: ";
        if (!(cin >> g) || g.size() < 2 || g.size() > 33
            || g.front() != '1' || g.back() != '1'
            || g.find_first_not_of("01") != string::npos) return 1;
        string crc = divideCRC(data + string(g.size()-1, '0'), g);
        codeword = data + crc;
        prefix = g + "|";
        cout << "CRC: " << crc << "\nCodeword: " << codeword << endl;
    } else {
        // Example Ethernet II header: destination MAC, source MAC, EtherType.
        string frame("\x02\x00\x00\x00\x00\x02"
                     "\x02\x00\x00\x00\x00\x01\x88\xB5", 14);
        frame += char(stoi(data, nullptr, 2));
        frame.resize(60, '\0'); // 14-byte header + 46-byte payload/padding
        uint32_t fcs = crc32(frame);
        cout << "Ethernet FCS: 0x" << hex << uppercase << fcs << dec << endl;
        for (int i = 0; i < 4; i++) frame += char((fcs >> (8*i)) & 255);
        for (unsigned char c : frame) codeword += bitset<8>(c).to_string();
        cout << "Frame size including FCS: " << frame.size() << " bytes\n";
        prefix = "E|";
        offset = 14*8 + (8-data.size()); // start of entered ASCII bits
    }

    cout << "Error position (0 = no error): ";
    if (!(cin >> pos) || pos < 0 || pos > int(data.size())) return 1;
    string received = codeword;
    if (pos > 0) {
        size_t i = offset + pos - 1;
        received[i] = received[i] == '0' ? '1' : '0';
    }

#ifdef _WIN32
    WSADATA w; if (WSAStartup(MAKEWORD(2,2), &w)) return 1;
#endif
    Sock s = socket(AF_INET, SOCK_STREAM, 0);
    if (s == INVALID) return 1;
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(8080);
    addr.sin_addr.s_addr = inet_addr(argc > 1 ? argv[1] : "127.0.0.1");
    if (connect(s, (sockaddr*)&addr, sizeof(addr)) != 0) {
        cout << "Connection failed\n"; CLOSE(s); return 1;
    }
    string reply;
    if (!sendLine(s, prefix + received) || !readLine(s, reply)) {
        cout << "Communication failed\n"; CLOSE(s); return 1;
    }
    cout << "Server response: " << reply << endl;
    if (reply == "NACK") {
        cout << "Retransmitting correct codeword...\n";
        if (!sendLine(s, prefix + codeword) || !readLine(s, reply)) {
            cout << "Communication failed\n"; CLOSE(s); return 1;
        }
        cout << "Server response: " << reply << endl;
    }
    CLOSE(s);
#ifdef _WIN32
    WSACleanup();
#endif
    return reply == "ACK" ? 0 : 1;
}
