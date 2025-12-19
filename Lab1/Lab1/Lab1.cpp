#define _CRT_SECURE_NO_WARNINGS
#include<windows.h>
#include<iostream>
#include<string>
#include<chrono>
#include <random>
#include<vector>
#include<algorithm>
#include <mutex>
#include <limits>
#include <ios>



std::mutex cout_mutex;
using namespace std;
struct ThreadData {
    vector<int>* arr;
    int left_value;
    int right_value;
    int thread_number;
    long long result;
    COORD cursor_pos;
};
long long SumOperation(std::vector<int>* arr, int left, int right) {
    long long sum = 0;
    for (int i = left; i <= right; i++) {
        sum += (*arr)[i];
    }
    return sum;
}
long long FindMax(std::vector<int>* arr, int left, int right) {
    long long max = 0;
    for (int i = left; i <= right; i++) {
        if (max < (*arr)[i]) max = (*arr)[i];
    }
    return max;
}
void ClearConsole(int n)
{
    HANDLE hConsole = GetStdHandle(STD_OUTPUT_HANDLE);
    CONSOLE_SCREEN_BUFFER_INFO csbi;
    DWORD count;

    if (!GetConsoleScreenBufferInfo(hConsole, &csbi)) return;

    for (int i = 0; i < n; i++) {
        int y = csbi.dwCursorPosition.Y - 1 - i;
        if (y < 0) break;

        COORD coord = { 0, (SHORT)y };
        FillConsoleOutputCharacter(hConsole, ' ', csbi.dwSize.X, coord, &count);
        FillConsoleOutputAttribute(hConsole, csbi.wAttributes, csbi.dwSize.X, coord, &count);
    }
    COORD coord = { 0, (SHORT)(csbi.dwCursorPosition.Y - n) };
    if (coord.Y < 0) coord.Y = 0;
    SetConsoleCursorPosition(hConsole, coord);
}

DWORD WINAPI InitiateMax(LPVOID lpParam) {
    ThreadData* data = reinterpret_cast<ThreadData*>(lpParam);
    HANDLE hConsole = GetStdHandle(STD_OUTPUT_HANDLE);
    {
        std::lock_guard<std::mutex> lock(cout_mutex);
        SetConsoleCursorPosition(hConsole, data->cursor_pos);
        std::cout << "Поток " << data->thread_number << " исполняется..." << '\n';
    }
    auto start = std::chrono::high_resolution_clock::now();
    data->result = FindMax(data->arr, data->left_value, data->right_value);
    auto end = std::chrono::high_resolution_clock::now();
    std::chrono::duration<double> diff = end - start;
    {
        std::lock_guard<std::mutex> lock(cout_mutex);
        SetConsoleCursorPosition(hConsole, data->cursor_pos);
        std::cout << "Поток " << data->thread_number << " завершен. Время выполненияя " << diff.count() << '\n';
    }
    return 0;
}

bool Parse(long long& n, string& chsl)
{
    int res = 0;
    if (chsl.size() > 10) return false;
    else {
        for (int i = 0;i < chsl.size();++i)
        {
            res *= 10;
            if (chsl[i] < '0' || chsl[i]>'9') return false;
            else res += (chsl[i] - '0');

        }
    }
    n = res;
    return true;
}


DWORD WINAPI InitiateSum(LPVOID lpParam) {
    ThreadData* data = reinterpret_cast<ThreadData*>(lpParam);
    HANDLE hConsole = GetStdHandle(STD_OUTPUT_HANDLE);
    {
        std::lock_guard<std::mutex> lock(cout_mutex);
        SetConsoleCursorPosition(hConsole, data->cursor_pos);
        std::cout << "Поток " << data->thread_number << " исполняется..." << '\n';
    }

    auto start = std::chrono::high_resolution_clock::now();
    data->result = SumOperation(data->arr, data->left_value, data->right_value);
    auto end = std::chrono::high_resolution_clock::now();
    std::chrono::duration<double> diff = end - start;
    {
        std::lock_guard<std::mutex> lock(cout_mutex);
        SetConsoleCursorPosition(hConsole, data->cursor_pos);
        std::cout << "Поток " << data->thread_number << " завершен. Время выполненияя " << diff.count() << '\n';
    }
    return 0;
}
void ParseInput(int& inp, int& val, long long& n)
{
    bool flag = true;
    std::string menu = "Выберете опцию:\n1 - Максимум на массиве\n2 - Нахождение суммы\n";
    cout << menu;
    while (flag) {
        std::string input;
        std::cin >> input;
        if (input.size() == 1 && input[0] == '1' || input[0] == '2')
        {
            flag = false;
            inp = input[0] - '0';
        }
        else ClearConsole(1);
    }

    flag = true;
    while (flag) {
        std::string menu = "Выберете количество потоков (1..8)\n";
        cout << menu;
        std::string input;
        std::cin >> input;
        if (input.size() == 1)
        {
            val = input[0] - '0';
            if (val >= 1 && val <= 8) flag = false;
            else ClearConsole(2);
        }
        else ClearConsole(2);
    }
    flag = true;
    string chsl;
    std::string menu1 = "Выберете размер массива (должно быть кратно количеству выбранных потоков) <=1e8\n";
    cout << menu1;
    while (flag) {
        std::cin >> chsl;
        bool res = Parse(n, chsl);
        if (!res)
        {
            cout << "Выберете валидное значение\n";
            flag = true;
            continue;
        }
        if (n == 0 || n > 1e8 || n % val != 0)
        {
            cout << "Выберете валидное значение\n";
            flag = true;
        }
        else flag = false;
    }
}
long long MergeSum(ThreadData* threadData, int n)
{
    long long sum = 0;
    for (int i = 0;i < n;++i)
    {
        sum += threadData[i].result;
    }
    return sum;
}
long long MergeMax(ThreadData* threadData, int n)
{
    long long max = 0;
    for (int i = 0;i < n;++i)
    {
        if (max < threadData[i].result)max = threadData[i].result;
    }
    return max;
}
int main()
{
    setlocale(LC_ALL, "ru");
    int val;
    int inp;
    long long n = 0;
    bool flag = true;
    ParseInput(inp, val, n);
    HANDLE* threads = new HANDLE[n];
    vector<int> array(n);
    ThreadData* threadData = new ThreadData[n];

    HANDLE hConsole = GetStdHandle(STD_OUTPUT_HANDLE);
    CONSOLE_SCREEN_BUFFER_INFO csbi;

    for (int i = 0; i < n; i++) {
        array[i] = i % 10;
    }
    int chunk = n / val;
    COORD cursorPos;
    int lst_pos = 0;
    if (GetConsoleScreenBufferInfo(hConsole, &csbi)) {
        cursorPos = csbi.dwCursorPosition;
    }


    for (int i = 0, start = 0;i < val;++i, start += chunk)
    {
        threadData[i].thread_number = i + 1;
        threadData[i].arr = &array;
        if (i == 0)
        {
            threadData[i].left_value = 0;
            threadData[i].right_value = chunk - 1;
        }
        else
        {
            threadData[i].left_value = threadData[i - 1].right_value + 1;
            threadData[i].right_value = start + chunk;
        }
        if (i != n - 1) threadData[i].right_value = start + chunk - 1;
        threadData[i].cursor_pos = cursorPos;
        cursorPos.Y += 1;
        if (inp == 1)threads[i] = CreateThread(nullptr, 0, InitiateMax, &threadData[i], 0, nullptr);
        else threads[i] = CreateThread(nullptr, 0, InitiateSum, &threadData[i], 0, nullptr);

        if (threads[i] == nullptr) {
            std::cerr << "Failed to create thread " << i + 1 << std::endl;
            return 1;
        }
        lst_pos = cursorPos.Y;
    }
    WaitForMultipleObjects(val, threads, TRUE, INFINITE);
    long long res = 0;
    for (int i = 0; i < val; i++) {
        CloseHandle(threads[i]);
    }
    cursorPos.Y = lst_pos;
    SetConsoleCursorPosition(hConsole, cursorPos);
    if (inp == 2)
    {
        res = MergeSum(threadData, val);
    }
    else {
        res = MergeMax(threadData, val);
    }
    cout << "Результат выполнения вычислительной операции: " << res;
}
