#include "platform.h"
#include <cstdio>
#include <algorithm>
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>
static std::wstring W(const std::string& s) {
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    std::wstring w(n ? n - 1 : 0, L'\0');
    if (n) MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, &w[0], n);
    return w;
}
static std::string U8(const std::wstring& w) {
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, nullptr, 0, nullptr, nullptr);
    std::string s(n ? n - 1 : 0, '\0');
    if (n) WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, &s[0], n, nullptr, nullptr);
    return s;
}
std::string exeDir() {
    wchar_t buf[MAX_PATH * 2];
    DWORD n = GetModuleFileNameW(nullptr, buf, MAX_PATH * 2);
    std::wstring p(buf, n);
    size_t k = p.find_last_of(L"\\/");
    return U8(k == std::wstring::npos ? L"." : p.substr(0, k));
}
bool makeDir(const std::string& p) { return CreateDirectoryW(W(p).c_str(), nullptr) || GetLastError() == ERROR_ALREADY_EXISTS; }
bool writeFile(const std::string& p, const void* d, size_t n) {
    FILE* f = _wfopen(W(p).c_str(), L"wb");
    if (!f) return false;
    bool ok = fwrite(d, 1, n, f) == n; fclose(f); return ok;
}
bool readFile(const std::string& p, std::vector<uint8_t>& out) {
    FILE* f = _wfopen(W(p).c_str(), L"rb");
    if (!f) return false;
    uint8_t b[65536]; size_t r; out.clear();
    while ((r = fread(b, 1, sizeof(b), f)) > 0) out.insert(out.end(), b, b + r);
    fclose(f); return true;
}
std::vector<std::string> listFiles(const std::string& dir, const std::string& ext) {
    std::vector<std::string> r;
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(W(dir + "\\*" + ext).c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return r;
    do { if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) r.push_back(U8(fd.cFileName)); } while (FindNextFileW(h, &fd));
    FindClose(h);
    std::sort(r.begin(), r.end());
    return r;
}
void openFolder(const std::string& p) { ShellExecuteW(nullptr, L"open", W(p).c_str(), nullptr, nullptr, SW_SHOWNORMAL); }
#else
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#include <cstdlib>
std::string exeDir() {
    char buf[4096]; ssize_t n = readlink("/proc/self/exe", buf, sizeof(buf) - 1);
    if (n <= 0) return ".";
    std::string p(buf, size_t(n)); size_t k = p.find_last_of('/');
    return k == std::string::npos ? "." : p.substr(0, k);
}
bool makeDir(const std::string& p) { return mkdir(p.c_str(), 0755) == 0 || access(p.c_str(), F_OK) == 0; }
bool writeFile(const std::string& p, const void* d, size_t n) {
    FILE* f = fopen(p.c_str(), "wb"); if (!f) return false;
    bool ok = fwrite(d, 1, n, f) == n; fclose(f); return ok;
}
bool readFile(const std::string& p, std::vector<uint8_t>& out) {
    FILE* f = fopen(p.c_str(), "rb"); if (!f) return false;
    uint8_t b[65536]; size_t r; out.clear();
    while ((r = fread(b, 1, sizeof(b), f)) > 0) out.insert(out.end(), b, b + r);
    fclose(f); return true;
}
std::vector<std::string> listFiles(const std::string& dir, const std::string& ext) {
    std::vector<std::string> r;
    DIR* d = opendir(dir.c_str()); if (!d) return r;
    while (dirent* e = readdir(d)) {
        std::string n = e->d_name;
        if (n.size() > ext.size() && n.compare(n.size() - ext.size(), ext.size(), ext) == 0) r.push_back(n);
    }
    closedir(d);
    std::sort(r.begin(), r.end());
    return r;
}
void openFolder(const std::string& p) { std::string c = "xdg-open '" + p + "' >/dev/null 2>&1 &"; if (system(c.c_str())) {} }
#endif
