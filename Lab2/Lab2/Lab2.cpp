#include <windows.h>
#include <iostream>
#include <fstream>
#include <vector>
#include <thread>
#include <string>
#include <chrono>
#include <mutex>
#include <algorithm>
#include <random>

using namespace std;
using ll = long long;

ifstream file;
vector<int> sep_max;
vector<int> nms;
mutex gt;

volatile ll maximum = LONG_MIN;
int thread_count = 1;

struct NoMapThreadData {
	int start;
	int end;
	int pos;
};

struct MapThreadData {
	const char* data;
	long long start;
	long long size;
};
int MaxInBuffer(const char* buff, int size)
{
	int max = INT_MIN;
	const char* end = buff + size;
	while (buff < end)
	{
		while (buff < end && (*buff < '0' || *buff > '9') && *buff != '-') buff++;
		int zn = 1;
		int initial_value = 0;
		if (*buff == '-')
		{
			zn = -1;
			buff++;
		}
		while (buff < end && *buff >= '0' && *buff <= '9') {
			initial_value = 10 * initial_value + (*buff - '0');
			buff++;
		}
		initial_value *= zn;
		if (initial_value > max) max = initial_value;
	}
	return max;
}
bool CheckFile()
{
	if (!file.is_open()) {
		return false;
	}
}

int SingleThreadWithoutMapping()
{
	file = ifstream("big_text_file.txt");
	if (!CheckFile()) return INT_MIN;
	int ww, max = INT_MIN;
	vector<int> nums;
	while (file >> ww) nums.push_back(ww);
	file.close();
	for (int i = 0;i < nums.size();++i)
	{
		if (max < nums[i]) max = nums[i];
	}
	return max;
}

DWORD WINAPI NoMapFunc(LPVOID param) {
	NoMapThreadData* data = (NoMapThreadData*)param;
	int m = INT_MIN;
	for (int i = data->start; i < data->end; ++i)
		if (nms[i] > m) m = nms[i];
	sep_max[data->pos] = m;
	return 0;
}

DWORD WINAPI MapFunc(LPVOID param) {
	MapThreadData* d = (MapThreadData*)param;
	int localMaxVal = MaxInBuffer(d->data + d->start, (int)d->size);
	lock_guard<mutex> lock(gt);
	if (localMaxVal > maximum) maximum = localMaxVal;
	return 0;
}

int MultipleThreadsWithoutMapping(int n)
{
	file = ifstream("big_text_file.txt");
	if (!CheckFile()) return INT_MIN;
	int x;
	while (file >> x) nms.push_back(x);
	file.close();
	int num_of_parts = nms.size() / n;
	sep_max.resize(n, INT_MIN);
	vector<HANDLE> handles;
	vector<NoMapThreadData> data(n);
	for (int i = 0;i < n;++i)
	{
		data[i].start = i * num_of_parts;
		data[i].end = (i == n - 1) ? nms.size() : data[i].start + num_of_parts;
		data[i].pos = i;

		HANDLE hThread = CreateThread(NULL, 0, NoMapFunc, &data[i], 0, NULL);
		if (hThread) handles.push_back(hThread);
	}
	WaitForMultipleObjects(handles.size(), handles.data(), TRUE, INFINITE);
	for (HANDLE h : handles) CloseHandle(h);

	return *max_element(sep_max.begin(), sep_max.end());
}

int SingleThreadWithMapping()
{
	HANDLE hFile = CreateFileA("big_text_file.txt", GENERIC_READ, FILE_SHARE_READ, NULL,
		OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
	LARGE_INTEGER fileSize;
	GetFileSizeEx(hFile, &fileSize);
	HANDLE hMap = CreateFileMappingA(hFile, NULL, PAGE_READONLY, 0, 0, NULL);
	char* data = (char*)MapViewOfFile(hMap, FILE_MAP_READ, 0, 0, 0);
	int maxVal = MaxInBuffer(data, (int)fileSize.QuadPart);
	UnmapViewOfFile(data);
	CloseHandle(hMap);
	CloseHandle(hFile);
	return maxVal;
}

int MultipleThreadsWithMapping(int n)
{
	HANDLE hFile = CreateFileA("big_text_file.txt", GENERIC_READ, FILE_SHARE_READ, NULL,
		OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
	LARGE_INTEGER fileSize;
	GetFileSizeEx(hFile, &fileSize);
	HANDLE hMap = CreateFileMappingA(hFile, NULL, PAGE_READONLY, 0, 0, NULL);
	const char* datat = (const char*)MapViewOfFile(hMap, FILE_MAP_READ, 0, 0, 0);
	maximum = INT_MIN;
	ll num_of_parts = fileSize.QuadPart / n;
	vector<MapThreadData> data(n);
	vector<HANDLE> handles;
	for (int i = 0;i < n;++i)
	{
		data[i].data = datat;
		data[i].start = i * num_of_parts;
		data[i].size = (i == n - 1) ? (fileSize.QuadPart - data[i].start) : num_of_parts;

		HANDLE hThread = CreateThread(NULL, 0, MapFunc, &data[i], 0, NULL);
		if (hThread) handles.push_back(hThread);
	}
	WaitForMultipleObjects(handles.size(), handles.data(), TRUE, INFINITE);
	for (HANDLE h : handles) CloseHandle(h);
	UnmapViewOfFile(datat);
	CloseHandle(hMap);
	CloseHandle(hFile);
	return *max_element(sep_max.begin(), sep_max.end());
}
int MultipleThreadsWithAsyncIO(int n)
{
	HANDLE hFile = CreateFileA("big_text_file.txt",
		GENERIC_READ,
		FILE_SHARE_READ,
		NULL,
		OPEN_EXISTING,
		FILE_FLAG_OVERLAPPED | FILE_FLAG_SEQUENTIAL_SCAN,
		NULL);

	LARGE_INTEGER fileSize;
	GetFileSizeEx(hFile, &fileSize);

	ll chunkSize = fileSize.QuadPart / n;

	vector<vector<char>> buffers(n);
	vector<OVERLAPPED> overlapped(n);
	vector<HANDLE> events(n);

	for (int i = 0; i < n; ++i) {
		buffers[i].resize(chunkSize);
		overlapped[i] = {};
		overlapped[i].Offset = (DWORD)((i * chunkSize) & 0xFFFFFFFF);
		overlapped[i].OffsetHigh = (DWORD)(((i * chunkSize) >> 32) & 0xFFFFFFFF);
		events[i] = CreateEvent(NULL, TRUE, FALSE, NULL);
		overlapped[i].hEvent = events[i];

		DWORD toRead = (i == n - 1)
			? (DWORD)(fileSize.QuadPart - (chunkSize * i))
			: (DWORD)chunkSize;

		if (!ReadFile(hFile, buffers[i].data(), toRead, NULL, &overlapped[i])) {
			if (GetLastError() != ERROR_IO_PENDING) {
				CloseHandle(hFile);
				return INT_MIN;
			}
		}
	}
	WaitForMultipleObjects(n, events.data(), TRUE, INFINITE);
	int globalMax = INT_MIN;
	for (int i = 0; i < n; ++i) {
		DWORD bytesRead = 0;
		int localMax = MaxInBuffer(buffers[i].data(), bytesRead);
		if (localMax > globalMax) globalMax = localMax;
		CloseHandle(events[i]);
	}

	CloseHandle(hFile);
	return globalMax;
}


void ProcessTime()
{
	chrono::high_resolution_clock::time_point start, end;
	int r1, r2, r3, r4;
	start = chrono::high_resolution_clock::now();
	r1 = SingleThreadWithoutMapping();
	end = chrono::high_resolution_clock::now();
	cout << "Однопоточная обработка без отображения файла в память заняла " << chrono::duration<double>(end - start).count() << " секунд\n";
	start = chrono::high_resolution_clock::now();
	r1 = MultipleThreadsWithoutMapping(thread_count);
	end = chrono::high_resolution_clock::now();
	cout << "Многопоточная обработка без отображения файла в память заняла " << chrono::duration<double>(end - start).count() << " секунд\n";
	start = chrono::high_resolution_clock::now();
	r1 = SingleThreadWithMapping();
	end = chrono::high_resolution_clock::now();
	cout << "Однопоточная обработка c отображением файла в память заняла " << chrono::duration<double>(end - start).count() << " секунд\n";
	start = chrono::high_resolution_clock::now();
	r1 = MultipleThreadsWithMapping(thread_count);
	end = chrono::high_resolution_clock::now();
	cout << "Многопоточная обработка c отображением файла в память заняла " << chrono::duration<double>(end - start).count() << " секунд\n";
	start = chrono::high_resolution_clock::now();
	r1 = MultipleThreadsWithAsyncIO(thread_count);
	end = chrono::high_resolution_clock::now();
	cout << "Многопоточная обработка с асинхронным вводом-выводом заняла " << chrono::duration<double>(end - start).count() << " секунд\n";
}


void CreateTestFile(const string& filename, int numCount = 1000000)
{
	ofstream file(filename);
	if (!file.is_open())
	{
		cout << "Не удалось создать файл " << filename << endl;
		return;
	}

	random_device rd;
	mt19937 gen(rd());
	uniform_int_distribution<int> dist(-1000000, 1000000);

	cout << "Создаю тестовый файл с " << numCount << " числами..." << endl;

	for (int i = 0; i < numCount; ++i)
	{
		file << dist(gen);
		if (i < numCount - 1)
			file << (i % 10 == 9 ? '\n' : ' ');  // Каждая 10-я строка
	}

	file.close();
	cout << "Файл создан: " << filename << endl;
}

bool CheckAndCreateFile()
{
	ifstream test("big_text_file.txt");
	if (test.is_open())
	{
		test.close();
		return true;
	}

	cout << "Файл big_text_file.txt не найден!" << endl;
	cout << "1 - Создать тестовый файл (1000 чисел)" << endl;
	cout << "2 - Выйти из программы" << endl;
	cout << "Выберите: ";

	int choice;
	cin >> choice;

	if (choice == 1)
	{
		CreateTestFile("big_text_file.txt", 1000000);
		return true;
	}

	return false;
}


int main()
{
	setlocale(LC_ALL, "ru");
	if (!CheckAndCreateFile())
	{
		cout << "Файл не создан. Программа завершена." << endl;
		return 1;
	}
	cout << "Введите количество потоков (максимум 20) ";
	cin >> thread_count;
	if (thread_count < 1 || thread_count>20) thread_count = 1;
	ProcessTime();
}
