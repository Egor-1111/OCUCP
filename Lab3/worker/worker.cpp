// worker.cpp (исправленная версия второй части кода)
#include <windows.h>
#include <iostream>
#include <sstream>
#include <vector>
#include <algorithm>
#include <thread>
#include <chrono>

std::string SumFunc(std::istringstream& iss) {
    int n;
    iss >> n;
    long long s = 0, x;
    for (int i = 0; i < n; ++i) {
        iss >> x;
        s += x;
    }
    std::ostringstream oss;
    oss << "sum_result " << s << "\n";
    return oss.str();
}

std::string SortFunc(std::istringstream& iss) {
    int n;
    iss >> n;
    std::vector<int> a(n);
    for (int i = 0; i < n; ++i)
        iss >> a[i];
    std::sort(a.begin(), a.end());

    std::ostringstream oss;
    oss << "sort_result";
    for (int v : a)
        oss << " " << v;
    oss << "\n";
    return oss.str();
}

void OutputFunc(HANDLE hPipeOut, const std::string& result) {
    DWORD written;
    WriteFile(hPipeOut, result.c_str(), result.size(), &written, NULL);
}

int main(int argc, char* argv[]) {
    if (argc < 2) return 1;
    int id = std::stoi(argv[1]);

    std::string pipeNameIn = "\\\\.\\pipe\\worker_in_" + std::to_string(id);
    std::string pipeNameOut = "\\\\.\\pipe\\worker_out_" + std::to_string(id);

    HANDLE hNamedPipeIn = CreateFileA(pipeNameIn.c_str(),
        GENERIC_READ, 0, NULL,
        OPEN_EXISTING, 0, NULL);

    HANDLE hNamedPipeOut = CreateFileA(pipeNameOut.c_str(),
        GENERIC_WRITE, 0, NULL,
        OPEN_EXISTING, 0, NULL);

    if (hNamedPipeIn == INVALID_HANDLE_VALUE || hNamedPipeOut == INVALID_HANDLE_VALUE) {
        std::cerr << "Worker " << id << ": error opening pipes\n";
        return 1;
    }

    char buf[256];
    DWORD read;

    // ИСПРАВЛЕНИЕ: Добавьте чтение из канала
    if (!ReadFile(hNamedPipeIn, buf, sizeof(buf) - 1, &read, NULL)) {
        std::cerr << "Worker " << id << ": error reading from pipe\n";
        return 1;
    }

    buf[read] = 0;
    std::string line(buf);

    std::cout << "Worker " << id << " started task: " << line << std::endl;

    std::this_thread::sleep_for(std::chrono::seconds(3));

    std::istringstream iss(line);
    std::string cmd;
    iss >> cmd;

    std::string result;
    if (cmd == "sum") result = SumFunc(iss);
    else if (cmd == "sort") result = SortFunc(iss);

    OutputFunc(hNamedPipeOut, result);

    CloseHandle(hNamedPipeIn);
    CloseHandle(hNamedPipeOut);

    std::cout << "Worker " << id << " finished task\n";
    return 0;
}