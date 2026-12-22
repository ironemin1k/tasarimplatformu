// platform.h - small OS helpers (UTF-8 paths on Windows, exe folder, listing)
#pragma once
#include <string>
#include <vector>
#include <cstdint>

std::string exeDir();                                  // UTF-8, ends without slash
void waitForFrame(double deadline);                    // glfw time, used by the scripted benchmark
void prioritizeEditorInput();
void lowerStatsPriority();
bool makeDir(const std::string& utf8);
bool writeFile(const std::string& utf8, const void* data, size_t n);
bool readFile(const std::string& utf8, std::vector<uint8_t>& out);
std::vector<std::string> listFiles(const std::string& dirUtf8, const std::string& ext);  // file names only
void openFolder(const std::string& utf8);              // shows the folder in Explorer / file manager
