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

int main() {
#ifdef _WIN32
    WSADATA w; if (WSAStartup(MAKEWORD(2,2), &w)) return 1;
#endif
    Sock s = socket(AF_INET, SOCK_STREAM, 0);
    if (s == INVALID) return 1;
#ifndef _WIN32
    int yes = 1;
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
#endif
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(8080);
    addr.sin_addr.s_addr = INADDR_ANY;
    if (bind(s, (sockaddr*)&addr, sizeof(addr)) != 0 || listen(s, 5) != 0) {
        cout << "Bind/listen failed\n"; CLOSE(s); return 1;
    }
    cout << "Server waiting on TCP port 8080..." << endl;
    while (true) {
        Sock client = accept(s, nullptr, nullptr);
        if (client == INVALID) break;
        string msg;
        while (readLine(client, msg)) {
            size_t sep = msg.find('|');
            bool ok = false;
            if (sep != string::npos) {
                string g = msg.substr(0, sep), data = msg.substr(sep+1);
                if (data.find_first_not_of("01") == string::npos) {
                    if (g == "E" && data.size() == 512) {
                        // Decode simulated Ethernet frame and extract its FCS.
                        string frame;
                        for (size_t i = 0; i < data.size(); i += 8)
                            frame += char(stoi(data.substr(i, 8), nullptr, 2));
                        uint32_t fcs = 0;
                        for (int i = 0; i < 4; i++)
                            fcs |= uint32_t((unsigned char)frame[60+i]) << (8*i);
                        uint32_t calculated = crc32(frame.substr(0, 60));
                        cout << "\nReceived FCS: 0x" << hex << uppercase << fcs
                             << "\nCalculated FCS: 0x" << calculated << dec << endl;
                        ok = fcs == calculated;
                    } else if (g.size() >= 2 && g.size() <= 33
                        && g.front() == '1' && g.back() == '1'
                        && g.find_first_not_of("01") == string::npos
                        && data.size() >= g.size()) {
                        string rem = divideCRC(data, g);
                        cout << "\nReceived codeword: " << data
                             << "\nRemainder: " << rem << endl;
                        ok = rem.find('1') == string::npos;
                    }
                }
            }
            cout << (ok ? "No error detected - ACK" : "Error detected - NACK") << endl;
            if (!sendLine(client, ok ? "ACK" : "NACK")) break;
            if (ok) break;
        }
        CLOSE(client);
    }
    CLOSE(s);
#ifdef _WIN32
    WSACleanup();
#endif
}
