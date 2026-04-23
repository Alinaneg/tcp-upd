#include <iostream>
#include <winsock2.h>
#include <ws2tcpip.h>
#include <string>
#include <cstring>
#include <windows.h>

#define NOMINMAX
#undef min
#undef max

#pragma comment(lib, "ws2_32.lib")

using namespace std;

const int BUFFER_SIZE = 65535;  

bool initWinsock() {
    WSADATA wsaData;
    int result = WSAStartup(MAKEWORD(2, 2), &wsaData);
    return result == 0;
}

int main() {
    SetConsoleCP(1251);
    SetConsoleOutputCP(1251);

    const int PORT = 9090;

    cout << "UDP СЕРВЕР" << endl;

    if (!initWinsock()) return 1;

    SOCKET serverSocket = socket(AF_INET, SOCK_DGRAM, 0);
    if (serverSocket == INVALID_SOCKET) {
        cerr << "Ошибка создания сокета: " << WSAGetLastError() << endl;
        WSACleanup();
        return 1;
    }

    sockaddr_in serverAddr;
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_addr.s_addr = INADDR_ANY;
    serverAddr.sin_port = htons(PORT);

    if (bind(serverSocket, (sockaddr*)&serverAddr, sizeof(serverAddr)) == SOCKET_ERROR) {
        cerr << "Ошибка привязки: " << WSAGetLastError() << endl;
        closesocket(serverSocket);
        WSACleanup();
        return 1;
    }

    char buffer[BUFFER_SIZE]; 
    sockaddr_in clientAddr;
    int clientAddrSize = sizeof(clientAddr);

    while (true) {
        int dataSize;
        int result = recvfrom(serverSocket, (char*)&dataSize, sizeof(dataSize), 0,
            (sockaddr*)&clientAddr, &clientAddrSize);

        if (result == sizeof(dataSize) && dataSize > 0 && dataSize < BUFFER_SIZE) {
            result = recvfrom(serverSocket, buffer, dataSize, 0,
                (sockaddr*)&clientAddr, &clientAddrSize);

            if (result == dataSize) {
                char clientIP[INET_ADDRSTRLEN];
                inet_ntop(AF_INET, &(clientAddr.sin_addr), clientIP, INET_ADDRSTRLEN);

                cout << "\n[КЛИЕНТ " << clientIP << ":" << ntohs(clientAddr.sin_port) << "]" << endl;

                sendto(serverSocket, (char*)&dataSize, sizeof(dataSize), 0,
                    (sockaddr*)&clientAddr, clientAddrSize);
                sendto(serverSocket, buffer, dataSize, 0,
                    (sockaddr*)&clientAddr, clientAddrSize);
            }
        }
    }

    closesocket(serverSocket);
    WSACleanup();
    return 0;
}