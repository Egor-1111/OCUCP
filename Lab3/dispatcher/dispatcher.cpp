// dispatcher.cpp (первая часть вашего кода)
#include <windows.h>
#include <iostream>
#include <vector>
#include <string>

struct WorkerInfo {
    HANDLE hPipeWrite;
    HANDLE hPipeRead;
    PROCESS_INFORMATION pi;
    std::string pipeNameIn;
    std::string pipeNameOut;
};

bool CreateWorkerProc(int id, WorkerInfo& worker) {
    worker.pipeNameIn = "\\\\.\\pipe\\worker_in_" + std::to_string(id);
    worker.pipeNameOut = "\\\\.\\pipe\\worker_out_" + std::to_string(id);

    worker.hPipeWrite = CreateNamedPipeA(
        worker.pipeNameIn.c_str(),
        PIPE_ACCESS_OUTBOUND,
        PIPE_TYPE_MESSAGE | PIPE_WAIT,
        1, 0, 0, 0, NULL);

    worker.hPipeRead = CreateNamedPipeA(
        worker.pipeNameOut.c_str(),
        PIPE_ACCESS_INBOUND,
        PIPE_TYPE_MESSAGE | PIPE_WAIT,
        1, 0, 0, 0, NULL);

    if (worker.hPipeWrite == INVALID_HANDLE_VALUE || worker.hPipeRead == INVALID_HANDLE_VALUE) {
        std::cerr << "CreateNamedPipe failed\n";
        return false;
    }

    std::string cmd = "worker.exe " + std::to_string(id);
    STARTUPINFOA si;
    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi;
    BOOL success = CreateProcessA(
        NULL, &cmd[0],
        NULL, NULL, FALSE,
        CREATE_NEW_CONSOLE,
        NULL, NULL, &si, &pi);

    worker.pi = pi;


    ConnectNamedPipe(worker.hPipeWrite, NULL);
    ConnectNamedPipe(worker.hPipeRead, NULL);

    return true;
}

bool SendTaskToWorker(WorkerInfo& w, const std::string& task) {
    DWORD written;
    return WriteFile(w.hPipeWrite, task.c_str(), task.size(), &written, NULL);
}

std::string ReceiveResult(WorkerInfo& w) {
    char buf[256];
    DWORD read;
    if (ReadFile(w.hPipeRead, buf, sizeof(buf) - 1, &read, NULL)) {
        buf[read] = 0;
        return std::string(buf);
    }
    return "";
}

int main() {
    const int WORKERS = 3;
    std::vector<WorkerInfo> workers(WORKERS);

    for (int i = 0; i < WORKERS; ++i) {
        CreateWorkerProc(i, workers[i]);
        std::cout << "Worker " << i << " created (PID " << workers[i].pi.dwProcessId << ")\n";
    }

    std::vector<std::string> tasks = {
        "sum 5 1 2 3 4 5\n",
        "sort 6 9 3 7 1 2 8\n",
        "sum 3 100 200 300\n"
    };

    for (int i = 0; i < WORKERS; ++i) {
        SendTaskToWorker(workers[i], tasks[i]);
    }

    for (int i = 0; i < WORKERS; ++i) {
        std::string res = ReceiveResult(workers[i]);
        std::cout << "Result from worker " << i << ": " << res << "\n";
    }
    for (auto& w : workers) {
        CloseHandle(w.hPipeRead);
        CloseHandle(w.hPipeWrite);
        WaitForSingleObject(w.pi.hProcess, INFINITE);
        CloseHandle(w.pi.hProcess);
        CloseHandle(w.pi.hThread);
    }

    std::cout << "All workers finished.\n";
    return 0;
}