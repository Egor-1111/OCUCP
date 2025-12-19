#include <windows.h>
#include <Lmcons.h>
#include <iphlpapi.h>
#include <vector>
#include <string>
#include <iostream>
#include <fstream>
#include <sstream>
#pragma comment(lib, "Iphlpapi.lib")

#define vs vector<string>

using namespace std;

static string ToMB(ULONGLONG bytes) {
    return to_string(bytes / (1024ULL * 1024ULL)) + " МБ";
}
static string ToGB(ULONGLONG bytes) {
    ostringstream ss;
    double gb = (double)bytes / (1024.0 * 1024.0 * 1024.0);
    ss.setf(std::ios::fixed);
    ss.precision(2);
    ss << gb << " ГБ";
    return ss.str();
}

string GetOSVersion()
{
    typedef LONG(WINAPI* RtlGetVersionPtr)(PRTL_OSVERSIONINFOW);
    HMODULE hMod = GetModuleHandleA("ntdll.dll");
    if (!hMod) return "Не удалось получить версию ОС (ошибка загрузки ntdll).";

    auto rtl = (RtlGetVersionPtr)GetProcAddress(hMod, "RtlGetVersion");
    if (!rtl) return "Не удалось получить версию ОС (нет RtlGetVersion).";

    OSVERSIONINFOEXW osvi;
    ZeroMemory(&osvi, sizeof(osvi));
    osvi.dwOSVersionInfoSize = sizeof(osvi);

    if (rtl((PRTL_OSVERSIONINFOW)&osvi) != 0)
        return "Не удалось получить версию ОС.";

    string name = "Windows";
    if (osvi.dwMajorVersion == 10) {
        if (osvi.dwBuildNumber >= 22000) name = "Windows 11";
        else name = "Windows 10";
    }
    else if (osvi.dwMajorVersion == 6) {
        if (osvi.dwMinorVersion == 3) name = "Windows 8.1";
        else if (osvi.dwMinorVersion == 2) name = "Windows 8";
        else if (osvi.dwMinorVersion == 1) name = "Windows 7";
        else if (osvi.dwMinorVersion == 0) name = "Windows Vista";
    }
    else if (osvi.dwMajorVersion < 6) name = "Windows XP или старее";

    ostringstream out;
    out << "Версия ОС: " << name << "\n"
        << "Версия ядра: " << osvi.dwMajorVersion << "." << osvi.dwMinorVersion
        << " (Build " << osvi.dwBuildNumber << ")\n"
        << "Сервис-пак: " << (osvi.wServicePackMajor ? to_string(osvi.wServicePackMajor) + "." + to_string(osvi.wServicePackMinor) : "нет") << "\n"
        << "Тип продукта: " << (osvi.wProductType == VER_NT_WORKSTATION ? "Рабочая станция" : "Сервер");
    return out.str();
}

string GetCPUInfo()
{
    SYSTEM_INFO sysInfo;
    GetSystemInfo(&sysInfo);

    string cpuInfo = "Архитектура процессора: ";
    switch (sysInfo.wProcessorArchitecture)
    {
    case PROCESSOR_ARCHITECTURE_AMD64: cpuInfo += "x64"; break;
    case PROCESSOR_ARCHITECTURE_INTEL: cpuInfo += "x86"; break;
    case PROCESSOR_ARCHITECTURE_ARM: cpuInfo += "ARM"; break;
    case PROCESSOR_ARCHITECTURE_ARM64: cpuInfo += "ARM64"; break;
    default: cpuInfo += "Неизвестная архитектура"; break;
    }

    cpuInfo += "\nКоличество логических процессоров: " + to_string(sysInfo.dwNumberOfProcessors);
    return cpuInfo;
}

string GetProcessorModel()
{
    HKEY hKey;
    const char* subKey = "HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0";
    const char* valueName = "ProcessorNameString";

    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, subKey, 0, KEY_READ, &hKey) != ERROR_SUCCESS)
        return "Не удалось открыть реестр для получения модели процессора.";

    char processorName[256];
    DWORD bufferSize = sizeof(processorName);
    DWORD type = 0;

    if (RegQueryValueExA(hKey, valueName, NULL, &type, (LPBYTE)processorName, &bufferSize) != ERROR_SUCCESS || type != REG_SZ) {
        RegCloseKey(hKey);
        return "Не удалось получить модель процессора из реестра.";
    }

    RegCloseKey(hKey);
    return string("Модель процессора: ") + processorName;
}

string GetMemoryInfo()
{
    MEMORYSTATUSEX memInfo;
    memInfo.dwLength = sizeof(MEMORYSTATUSEX);
    if (!GlobalMemoryStatusEx(&memInfo))
        return "Не удалось получить информацию об оперативной памяти.";

    DWORDLONG totalPhys = memInfo.ullTotalPhys;
    DWORDLONG availPhys = memInfo.ullAvailPhys;

    return "Общая память: " + ToMB(totalPhys) + " (" + ToGB(totalPhys) + ")\n" +
        "Доступная память: " + ToMB(availPhys) + " (" + ToGB(availPhys) + ")";
}

string GetSystemDirectoryPath()
{
    char systemDir[MAX_PATH];
    UINT len = GetSystemDirectoryA(systemDir, MAX_PATH);
    if (len == 0 || len > MAX_PATH)
        return "Не удалось получить системный каталог.";
    return string("Системный каталог: ") + systemDir;
}

string GetCurrentUser()
{
    char username[UNLEN + 1];
    DWORD username_len = UNLEN + 1;
    if (GetUserNameA(username, &username_len))
        return string("Текущий пользователь: ") + username;
    return "Не удалось получить имя текущего пользователя.";
}

string GetUserDomain()
{
    char domain[256];
    DWORD dom_len = sizeof(domain);

    if (GetComputerNameExA(ComputerNameDnsDomain, domain, &dom_len) && dom_len > 1)
        return string("Домен пользователя: ") + domain;

    dom_len = sizeof(domain);
    if (GetComputerNameExA(ComputerNameNetBIOS, domain, &dom_len))
        return string("Рабочая группа: ") + domain;

    return "Не удалось определить домен/рабочую группу.";
}

string GetComputerNameFromRegistry()
{
    HKEY hKey;
    const char* subKey = "SYSTEM\\CurrentControlSet\\Control\\ComputerName\\ComputerName";
    const char* valueName = "ComputerName";

    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, subKey, 0, KEY_READ, &hKey) != ERROR_SUCCESS)
        return "Не удалось открыть реестр для получения имени компьютера.";

    char computerName[256];
    DWORD bufferSize = sizeof(computerName);
    DWORD type = 0;

    if (RegQueryValueExA(hKey, valueName, NULL, &type, (LPBYTE)computerName, &bufferSize) != ERROR_SUCCESS || type != REG_SZ) {
        RegCloseKey(hKey);
        return "Не удалось получить имя компьютера.";
    }

    RegCloseKey(hKey);
    return string("Имя компьютера: ") + computerName;
}

string GetUptime()
{
    ULONGLONG totalSeconds = GetTickCount64() / 1000ULL;
    unsigned days = totalSeconds / 86400ULL;
    unsigned hours = (totalSeconds % 86400ULL) / 3600ULL;
    unsigned minutes = (totalSeconds % 3600ULL) / 60ULL;
    unsigned seconds = totalSeconds % 60ULL;

    ostringstream ss;
    ss << "Время работы системы: ";
    if (days) ss << days << " дн. ";
    ss << hours << " ч. " << minutes << " мин. " << seconds << " сек.";
    return ss.str();
}

string GetBatteryStatus()
{
    SYSTEM_POWER_STATUS sps;
    if (!GetSystemPowerStatus(&sps))
        return "Не удалось получить статус батареи.";

    ostringstream ss;
    if (sps.ACLineStatus == 1) ss << "Питание: AC. ";
    else if (sps.ACLineStatus == 0) ss << "Питание: батарея. ";
    else ss << "Питание: неизвестно. ";

    if (sps.BatteryFlag == 128) ss << "Батареи нет.";
    else {
        if (sps.BatteryLifePercent != 255)
            ss << "Заряд: " << (int)sps.BatteryLifePercent << "%. ";
        if (sps.BatteryLifeTime != (DWORD)-1)
            ss << "Осталось сек: " << sps.BatteryLifeTime << ".";
    }
    return ss.str();
}

string GetDrivesInfo()
{
    DWORD drives = GetLogicalDrives();
    if (drives == 0) return "Не удалось получить список дисков.";

    ostringstream ss;
    for (char d = 'A'; d <= 'Z'; ++d) {
        if (drives & (1 << (d - 'A'))) {
            string root = string(1, d) + ":\\";

            UINT type = GetDriveTypeA(root.c_str());
            ss << d << ": ";

            if (type == DRIVE_REMOVABLE) ss << "Съёмный, ";
            else if (type == DRIVE_FIXED) ss << "Жёсткий/SSD, ";
            else if (type == DRIVE_REMOTE) ss << "Сетевой, ";
            else if (type == DRIVE_CDROM) ss << "CD-ROM, ";
            else if (type == DRIVE_RAMDISK) ss << "RAM-диск, ";
            else ss << "Неизвестный, ";

            ULARGE_INTEGER freeBytes, totalBytes, freeTotal;
            if (GetDiskFreeSpaceExA(root.c_str(), &freeBytes, &totalBytes, &freeTotal))
                ss << "Всего: " << ToGB(totalBytes.QuadPart) << ", свободно: " << ToGB(freeTotal.QuadPart);
            else
                ss << "Информация недоступна.";

            ss << "\n";
        }
    }
    return ss.str();
}

string GetGPUInfo()
{
    DISPLAY_DEVICEA dd;
    ZeroMemory(&dd, sizeof(dd));
    dd.cb = sizeof(dd);

    ostringstream ss;
    DWORD deviceNum = 0;

    while (EnumDisplayDevicesA(NULL, deviceNum, &dd, 0)) {
        if (dd.StateFlags & DISPLAY_DEVICE_ACTIVE)
            ss << "GPU: " << dd.DeviceString << " (" << dd.DeviceName << ")\n";

        ZeroMemory(&dd, sizeof(dd));
        dd.cb = sizeof(dd);
        deviceNum++;
    }

    if (deviceNum == 0) ss << "Не найдено адаптеров.";
    return ss.str();
}

int main()
{
    setlocale(LC_ALL, "ru");

    vs systemInfo;
    systemInfo.push_back(GetOSVersion());
    systemInfo.push_back(GetCPUInfo());
    systemInfo.push_back(GetProcessorModel());
    systemInfo.push_back(GetMemoryInfo());
    systemInfo.push_back(GetSystemDirectoryPath());
    systemInfo.push_back(GetCurrentUser());
    systemInfo.push_back(GetUserDomain());
    systemInfo.push_back(GetComputerNameFromRegistry());
    systemInfo.push_back(GetUptime());
    systemInfo.push_back(GetBatteryStatus());
    systemInfo.push_back(GetDrivesInfo());
    systemInfo.push_back(GetGPUInfo());

    ofstream outFile("system_info.txt");
    if (!outFile.is_open()) {
        cerr << "Не удалось открыть файл.\n";
        return 1;
    }

    for (const auto& info : systemInfo) {
        cout << info << endl << endl;
        outFile << info << endl << endl;
    }

    return 0;
}
