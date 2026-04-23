#include <iostream>
#include <winsock2.h>
#include <ws2tcpip.h>
#include <string>
#include <cstring>
#include <thread>
#include <mutex>
#include <windows.h>

#define NOMINMAX
#undef min
#undef max

#pragma comment(lib, "ws2_32.lib")

using namespace std;

mutex coutMutex;
mutex clientsMutex;
int activeCli = 0;
const int MAX_CLIENTS = 10;
const double avg = 50000.0;
const int buf_size = 4096;

struct Employee {
    int id;
    string name;
    double salary;

    int ZnachByte(char* buffer) const {
        char* ptr = buffer;

        char* idPtr = (char*)&id;
        for (int i = 0; i < sizeof(id); i++) {
            *ptr = idPtr[i];
            ptr++;
        }

        int nameLen = name.length();
        char* lenPtr = (char*)&nameLen;
        for (int i = 0; i < sizeof(nameLen); i++) {
            *ptr = lenPtr[i];
            ptr++;
        }

        for (int i = 0; i < nameLen; i++) {
            *ptr = name[i];
            ptr++;
        }

        char* salaryPtr = (char*)&salary;
        for (int i = 0; i < sizeof(salary); i++) {
            *ptr = salaryPtr[i];
            ptr++;
        }

        return ptr - buffer;
    }

    bool deserialize(const char* buffer, int size) {
        const char* ptr = buffer;

        if (ptr + sizeof(int) > buffer + size)
            return false;
        char* idPtr = (char*)&id;
        for (int i = 0; i < sizeof(id); i++) {
            idPtr[i] = *ptr;
            ptr++;
        }

        if (ptr + sizeof(int) > buffer + size) 
            return false;
        int nameLen;
        char* lenPtr = (char*)&nameLen;
        for (int i = 0; i < sizeof(nameLen); i++) {
            lenPtr[i] = *ptr;
            ptr++;
        }

        if (ptr + nameLen > buffer + size)
            return false;
        name.assign(ptr, nameLen);
        ptr += nameLen;

        if (ptr + sizeof(double) > buffer + size) 
            return false;
        char* salaryPtr = (char*)&salary;
        for (int i = 0; i < sizeof(salary); i++) {
            salaryPtr[i] = *ptr;
            ptr++;
        }

        return true;
    }

    void print() const {
        cout << "ID: " << id << ", Имя: " << name << " Зарплата: " << salary << " руб." << "\n";
    }

    string getSel() const {
        if (salary > avg) {
            double diff = salary - avg;
            return "выше среднего на " + to_string(diff) + " руб.";
        }
        else if (salary < avg) {
            double diff = avg - salary;
            return "ниже среднего на " + to_string(diff) + " руб.";
        }
        else {
            return "равна средней";
        }
    }
};

bool initWinsock() {
    WSADATA wsaData;
    int result = WSAStartup(MAKEWORD(2, 2), &wsaData);
    return result == 0;
}

void HandleClient(SOCKET clientSocket, string clientIP) {
    int timeout = 2000;
    setsockopt(clientSocket, SOL_SOCKET, SO_RCVTIMEO, (char*)&timeout, sizeof(timeout));

    char dataBuffer[buf_size];

    {
        lock_guard<mutex> lock(clientsMutex);
        activeCli++;
        cout << "\n Клиент " << clientIP << " подключился. Активных клиентов: "
            << activeCli << "/" << MAX_CLIENTS << endl;
    }

    while (true) {
        int dataSize;
        int bytesRead = recv(clientSocket, (char*)&dataSize, sizeof(dataSize), 0);
        if (bytesRead <= 0) {
            break;
        }

        if (dataSize > 0 && dataSize < buf_size) {
            bytesRead = recv(clientSocket, dataBuffer, dataSize, 0);
            if (bytesRead <= 0) {
                break;
            }

            Employee emp;
            if (emp.deserialize(dataBuffer, dataSize)) {
                {
                    lock_guard<mutex> lock(coutMutex);
                    cout << "\n[КЛИЕНТ " << clientIP << "] прислал:" << endl;
                    emp.print();
                }

                string analysis = emp.getSel();
                string response = "Сотрудник: " + emp.name + "\n";
                response += "Зарплата: " + to_string(emp.salary) + " руб.\n";
                response += "Анализ: " + analysis + " (средняя: " + to_string(avg) + " руб.)";
                int responseSize = response.size();

                send(clientSocket, (char*)&responseSize, sizeof(responseSize), 0);
                send(clientSocket, response.c_str(), responseSize, 0);
            }
        }
    }

    closesocket(clientSocket);

    {
        lock_guard<mutex> lock(clientsMutex);
        activeCli--;
        cout << "\nКлиент " << clientIP << " отключился. Активных клиентов: "
            << activeCli << "/" << MAX_CLIENTS << endl;
    }
}

int main() {
    SetConsoleCP(1251);
    SetConsoleOutputCP(1251);

    const int PORT = 8080;

    cout << "TCP СЕРВЕР" << endl;

    if (!initWinsock()) return 1;

    SOCKET listenSocket = socket(AF_INET, SOCK_STREAM, 0);
    if (listenSocket == INVALID_SOCKET) {
        cerr << "Ошибка создания сокета: " << WSAGetLastError() << endl;
        WSACleanup();
        return 1;
    }

    int opt = 1;
    setsockopt(listenSocket, SOL_SOCKET, SO_REUSEADDR, (char*)&opt, sizeof(opt));

    sockaddr_in serverAddr;
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_addr.s_addr = INADDR_ANY;
    serverAddr.sin_port = htons(PORT);

    if (bind(listenSocket, (sockaddr*)&serverAddr, sizeof(serverAddr)) == SOCKET_ERROR) {
        cerr << "Ошибка привязки: " << WSAGetLastError() << endl;
        closesocket(listenSocket);
        WSACleanup();
        return 1;
    }

    if (listen(listenSocket, SOMAXCONN) == SOCKET_ERROR) {
        cerr << "Ошибка прослушивания: " << WSAGetLastError() << endl;
        closesocket(listenSocket);
        WSACleanup();
        return 1;
    }

    while (true) {
        sockaddr_in clientAddr;
        int clientAddrSize = sizeof(clientAddr);
        SOCKET clientSocket = accept(listenSocket, (sockaddr*)&clientAddr, &clientAddrSize);

        if (clientSocket == INVALID_SOCKET) {
            cerr << "Ошибка accept: " << WSAGetLastError() << endl;
            continue;
        }

        char clientIP[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &(clientAddr.sin_addr), clientIP, INET_ADDRSTRLEN);

        {
            lock_guard<mutex> lock(clientsMutex);
            if (activeCli >= MAX_CLIENTS) {
                cout << "\nОтказ клиенту " << clientIP << ":" << ntohs(clientAddr.sin_port)
                    << " - достигнут лимит (" << MAX_CLIENTS << ")" << endl;

                string rejectMsg = "Сервер перегружен. Максимум клиентов: " + to_string(MAX_CLIENTS);
                send(clientSocket, rejectMsg.c_str(), rejectMsg.size(), 0);
                closesocket(clientSocket);
                continue;
            }
        }

        thread clientThread(HandleClient, clientSocket, string(clientIP));
        clientThread.detach();
    }

    closesocket(listenSocket);
    WSACleanup();
    return 0;
}

