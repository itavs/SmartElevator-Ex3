#pragma once
#include <stdexcept>
#include <string>
#ifdef _WIN32
#include <windows.h>
#else
#include <signal.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
extern char **environ;
#endif
// Test-only owned child; no shell, credentials, unrelated process or external network.
class ProcessPeer {
  public:
    ProcessPeer(const std::string &executable, unsigned port, const std::string &mode = "") {
#ifdef _WIN32
        auto wide = [](const std::string &value) {
            int n = MultiByteToWideChar(CP_UTF8, 0, value.data(), int(value.size()), nullptr, 0);
            std::wstring out(n, L'\0');
            MultiByteToWideChar(CP_UTF8, 0, value.data(), int(value.size()), out.data(), n);
            return out;
        };
        std::wstring command = L"\"" + wide(executable) + L"\" 127.0.0.1 " + std::to_wstring(port) +
                               (mode.empty() ? L"" : L" " + wide(mode));
        STARTUPINFOW startup{};
        startup.cb = sizeof(startup);
        if (!CreateProcessW(nullptr, command.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr,
                            nullptr, &startup, &process))
            throw std::runtime_error("Cannot launch test peer");
        CloseHandle(process.hThread);
#else
        auto number = std::to_string(port);
        char *arguments[] = {const_cast<char *>(executable.c_str()), const_cast<char *>("127.0.0.1"),
                             number.data(), mode.empty() ? nullptr : const_cast<char *>(mode.c_str()),
                             nullptr};
        if (posix_spawn(&pid, executable.c_str(), nullptr, nullptr, arguments, environ) != 0)
            throw std::runtime_error("Cannot spawn test peer");
#endif
    }
    ~ProcessPeer() {
#ifdef _WIN32
        if (process.hProcess) {
            if (WaitForSingleObject(process.hProcess, 0) == WAIT_TIMEOUT) {
                TerminateProcess(process.hProcess, 1);
                WaitForSingleObject(process.hProcess, 1000);
            }
            CloseHandle(process.hProcess);
        }
#else
        if (pid > 0) {
            int status;
            if (waitpid(pid, &status, WNOHANG) == 0) {
                kill(pid, SIGTERM);
                waitpid(pid, &status, 0);
            }
        }
#endif
    }
    int wait() {
#ifdef _WIN32
        if (WaitForSingleObject(process.hProcess, 10000) != WAIT_OBJECT_0)
            throw std::runtime_error("Test peer shutdown deadline");
        DWORD status = 1;
        GetExitCodeProcess(process.hProcess, &status);
        return int(status);
#else
        int status = 0;
        if (waitpid(pid, &status, 0) != pid)
            throw std::runtime_error("Test peer wait failed");
        pid = -1;
        return WIFEXITED(status) ? WEXITSTATUS(status) : 1;
#endif
    }
    ProcessPeer(const ProcessPeer &) = delete;
    ProcessPeer &operator=(const ProcessPeer &) = delete;

  private:
#ifdef _WIN32
    PROCESS_INFORMATION process{};
#else
    pid_t pid = -1;
#endif
};
