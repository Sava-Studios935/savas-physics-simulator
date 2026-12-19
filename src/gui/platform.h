// Thin platform layer: UTF-8 paths, app-data folder, file IO, dialogs, window icon.
#pragma once
#include <string>
#include <vector>
#include <cstddef>
struct GLFWwindow;

namespace plat {
std::string appDataDir();                       // %APPDATA%\SavasPhysicsSimulator (created on demand), UTF-8
bool readFile(const std::string& utf8Path, std::string& out);
bool writeFile(const std::string& utf8Path, const std::string& data);   // writes to temp + rename (crash safe)
bool fileExists(const std::string& utf8Path);
bool removeFile(const std::string& utf8Path);
long long fileTime(const std::string& utf8Path);   // seconds since epoch, 0 if missing
std::string baseName(const std::string& path);
std::string dirName(const std::string& path);
struct DirEntry { std::string name; bool dir = false; long long size = 0, mtime = 0; };
bool listDir(const std::string& dir, std::vector<DirEntry>& out);   // false if unreadable
std::vector<std::string> drives();                                  // "C:\\", "D:\\" ...
std::string knownFolder(const char* which);                         // "home", "Desktop", "Documents", "Downloads" (UTF-8, may be empty)
std::string parentDir(const std::string& dir);                      // "" at a drive root
bool isDirectory(const std::string& path);
void setWindowIcon(GLFWwindow* w);
bool playPcm(const short* mono16, size_t samples, int rate);   // asynchronous tone playback (replaces what is playing)
void stopSound();
bool soundPlaying();
std::vector<std::string> commandLineFiles();    // arguments (UTF-8) that are not options
}  // namespace plat
