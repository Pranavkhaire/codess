#include <winsock2.h>
#include <iostream>
#include <fstream>
#include <string>
using namespace std;

bool sendAll(SOCKET s, const char* data, int n) {
    while (n > 0) {
        int k = send(s, data, n, 0);
        if (k <= 0) return false;
        data += k;
        n -= k;
    }
    return true;
}

int main() {
    WSADATA w;
    WSAStartup(MAKEWORD(2, 2), &w);

    int role, choice;
    string ip, filename;
    char buffer[4096];
    int n;

    cout << "1. Server\n2. Client\nChoice: ";
    cin >> role;

    cout << "1. Hello Exchange\n2. File Transfer\nChoice: ";
    cin >> choice;

    SOCKET s = socket(AF_INET, SOCK_STREAM, 0), c;

    sockaddr_in a{};
    a.sin_family = AF_INET;
    a.sin_port = htons(8080);

    if (role == 1) {
        a.sin_addr.s_addr = INADDR_ANY;

        if (bind(s, (sockaddr*)&a, sizeof(a)) == SOCKET_ERROR ||
            listen(s, 1) == SOCKET_ERROR) {
            cout << "Server error: " << WSAGetLastError();
            return 1;
        }

        cout << "Waiting for client...\n";
        c = accept(s, NULL, NULL);
    }
    else {
        cout << "Enter server IP: ";
        cin >> ip;

        a.sin_addr.s_addr = inet_addr(ip.c_str());

        if (connect(s, (sockaddr*)&a, sizeof(a)) == SOCKET_ERROR) {
            cout << "Connection failed: " << WSAGetLastError();
            return 1;
        }

        c = s;
    }

    if (c == INVALID_SOCKET) {
        cout << "Connection failed\n";
        return 1;
    }

    cout << "Connected!\n";

    // HELLO EXCHANGE
    if (choice == 1) {
        if (role == 2) {
            sendAll(c, "Hello from Client", 17);
            shutdown(c, SD_SEND);
        }

        cout << "Received: ";

        while ((n = recv(c, buffer, sizeof(buffer), 0)) > 0)
            cout.write(buffer, n);

        cout << endl;

        if (role == 1)
            sendAll(c, "Hello from Server", 17);
    }

    // FILE TRANSFER
    else if (choice == 2) {
        if (role == 1) {
            cout << "Enter output filename: ";
            cin >> filename;

            ofstream file(filename, ios::binary);

            while ((n = recv(c, buffer, sizeof(buffer), 0)) > 0)
                file.write(buffer, n);

            file.close();

            if (n == 0 && file)
                cout << "File received successfully!\n";
            else
                cout << "Transfer failed!\n";
        }
        else {
            cout << "Enter filename: ";
            cin >> filename;

            ifstream file(filename, ios::binary);

            if (!file) {
                cout << "File not found!\n";
                closesocket(c);
                WSACleanup();
                return 1;
            }

            bool ok = true;

            while (file.read(buffer, sizeof(buffer)) || file.gcount()) {
                if (!sendAll(c, buffer, file.gcount())) {
                    ok = false;
                    break;
                }
            }

            shutdown(c, SD_SEND);

            if (ok && file.eof() && !file.bad())
                cout << "File sent successfully!\n";
            else
                cout << "Transfer failed!\n";
        }
    }

    closesocket(c);

    if (role == 1)
        closesocket(s);

    WSACleanup();
    return 0;
}