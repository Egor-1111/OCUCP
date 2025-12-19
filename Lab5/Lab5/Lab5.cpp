#include <iostream>
#include <string>
#include <vector>
#include <thread>
#include <chrono>
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>

#pragma comment(lib, "Ws2_32.lib")

#define PACKET_SIZE 32
#define MAX_HOPS 30
#define TIMEOUT_MS 1000

using namespace std;
using namespace chrono;

typedef ULONG IPAddr;

typedef struct ip_option_information {
    UCHAR Ttl;
    UCHAR Tos;
    UCHAR Flags;
    UCHAR OptionsSize;
    UCHAR* OptionsData;
} IP_OPTION_INFORMATION, * PIP_OPTION_INFORMATION;

typedef struct icmp_echo_reply {
    IPAddr Address;
    ULONG Status;
    ULONG RoundTripTime;
    USHORT DataSize;
    USHORT Reserved;
    void* Data;
    IP_OPTION_INFORMATION Options;
} ICMP_ECHO_REPLY, * PICMP_ECHO_REPLY;

typedef HANDLE(WINAPI* PFN_IcmpCreateFile)();
typedef BOOL(WINAPI* PFN_IcmpCloseHandle)(HANDLE);
typedef DWORD(WINAPI* PFN_IcmpSendEcho)(
    HANDLE,
    IPAddr,
    LPVOID,
    WORD,
    PIP_OPTION_INFORMATION,
    LPVOID,
    DWORD,
    DWORD
    );

bool parseArgsAndValidate(int argc, char* argv[], int& firstTTL, int& maxTTL, string& host) {
    auto printHelp = [&]() {
        cerr << "Usage: " << argv[0] << " [-f first_ttl] [-m max_ttl] <destination_host>\n"
            << "Options:\n"
            << "  -f VALUE  First TTL (default 1)\n"
            << "  -m VALUE  Max TTL (default 30)\n"
            << "  -h        Help\n";
        };

    auto isValidTTL = [](const string& ttl_str) {
        try {
            size_t pos = 0;
            int ttl = stoi(ttl_str, &pos);
            return pos == ttl_str.size() && ttl >= 1 && ttl <= 255;
        }
        catch (...) { return false; }
        };

    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "-f") == 0 && i + 1 < argc) {
            if (!isValidTTL(argv[i + 1])) { cerr << "Invalid first TTL\n"; return false; }
            firstTTL = stoi(argv[++i]);
        }
        else if (strcmp(argv[i], "-m") == 0 && i + 1 < argc) {
            if (!isValidTTL(argv[i + 1])) { cerr << "Invalid max TTL\n"; return false; }
            maxTTL = stoi(argv[++i]);
        }
        else if (strcmp(argv[i], "-h") == 0) {
            printHelp();
            return false;
        }
        else host = argv[i];
    }

    if (host.empty()) { cerr << "Missing host\n"; printHelp(); return false; }
    if (maxTTL < firstTTL) { cerr << "Max TTL < first TTL\n"; return false; }

    return true;
}

bool resolveHost(const string& host, sockaddr_in& addr) {
    addrinfo hints = {};
    addrinfo* res = nullptr;
    hints.ai_family = AF_INET;

    if (getaddrinfo(host.c_str(), nullptr, &hints, &res) != 0) {
        cerr << "Cannot resolve host\n";
        return false;
    }

    addr = *reinterpret_cast<sockaddr_in*>(res->ai_addr);
    freeaddrinfo(res);
    return true;
}


DWORD sendIcmp(HANDLE hIcmp, IPAddr dest, UCHAR ttl, char* sendData, vector<char>& replyBuffer) {
    IP_OPTION_INFORMATION options = {};
    options.Ttl = ttl;
    return ((PFN_IcmpSendEcho)GetProcAddress(GetModuleHandleA("Iphlpapi.dll"), "IcmpSendEcho"))(
        hIcmp, dest, sendData, PACKET_SIZE, &options, replyBuffer.data(), (DWORD)replyBuffer.size(), TIMEOUT_MS
        );
}

bool processReply(vector<char>& replyBuffer, IPAddr target, string& outStr) {
    auto echo = reinterpret_cast<PICMP_ECHO_REPLY>(replyBuffer.data());
    in_addr replyAddr; replyAddr.S_un.S_addr = echo->Address;
    char strAddr[INET_ADDRSTRLEN] = {};
    InetNtopA(AF_INET, &replyAddr, strAddr, sizeof(strAddr));
    outStr = string(strAddr) + " (" + to_string(echo->RoundTripTime) + " ms)";
    return echo->Status == 0 && echo->Address == target;
}


void performTrace(const sockaddr_in& addr, int firstTTL, int maxTTL) {
    HMODULE hIcmp = LoadLibraryA("Iphlpapi.dll");
    if (!hIcmp) { cerr << "Cannot load Iphlpapi.dll\n"; return; }

    auto IcmpCreateFile = (PFN_IcmpCreateFile)GetProcAddress(hIcmp, "IcmpCreateFile");
    auto IcmpCloseHandle = (PFN_IcmpCloseHandle)GetProcAddress(hIcmp, "IcmpCloseHandle");

    if (!IcmpCreateFile || !IcmpCloseHandle) { cerr << "Cannot find ICMP functions\n"; return; }

    HANDLE hIcmpHandle = IcmpCreateFile();
    if (hIcmpHandle == INVALID_HANDLE_VALUE) { cerr << "IcmpCreateFile failed\n"; return; }

    char sendData[PACKET_SIZE] = {};
    vector<char> replyBuffer(sizeof(ICMP_ECHO_REPLY) + PACKET_SIZE);

    for (int ttl = firstTTL; ttl <= maxTTL; ++ttl) {
        cout << ttl << " ";
        bool reached = false;

        for (int i = 0; i < 3; ++i) {
            DWORD res = sendIcmp(hIcmpHandle, addr.sin_addr.S_un.S_addr, ttl, sendData, replyBuffer);
            if (res != 0) {
                string replyStr;
                if (processReply(replyBuffer, addr.sin_addr.S_un.S_addr, replyStr)) {
                    cout << replyStr << " Reached destination\n";
                    reached = true;
                    break;
                }
                else {
                    cout << replyStr << " ";
                }
            }
            else cout << "* ";
            this_thread::sleep_for(milliseconds(500));
        }
        cout << endl;
        if (reached) break;
    }

    IcmpCloseHandle(hIcmpHandle);
    FreeLibrary(hIcmp);
}

int main(int argc, char* argv[]) {
    int firstTTL = 1, maxTTL = MAX_HOPS;
    string host;

    if (!parseArgsAndValidate(argc, argv, firstTTL, maxTTL, host)) return 1;

    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) { cerr << "WSAStartup failed\n"; return 1; }

    sockaddr_in addr;
    if (!resolveHost(host, addr)) { WSACleanup(); return 1; }

    char strDest[INET_ADDRSTRLEN] = {};
    InetNtopA(AF_INET, &addr.sin_addr, strDest, sizeof(strDest));
    cout << "Tracing route to " << host << " [" << strDest << "]\n";

    performTrace(addr, firstTTL, maxTTL);

    WSACleanup();
    return 0;
}
