#include "platform.hpp"

#include <cstdlib>
#include <stdexcept>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <fstream>
#include <random>
#else
#include <cerrno>
#include <cstring>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
extern char** environ;
#endif

namespace host {
namespace fs = std::filesystem;
using std::string;

#ifdef _WIN32

// Il runtime Windows interpreta le barre prima delle virgolette come sequenze di escape.
static std::wstring quote(const std::wstring& value) {
    std::wstring out = L"\"";
    std::size_t slashes = 0;
    for (wchar_t c : value) {
        if (c == L'\\') {
            ++slashes;
            continue;
        }
        out.append(c == L'"' ? 2 * slashes + 1 : slashes, L'\\');
        out += c;
        slashes = 0;
    }
    out.append(2 * slashes, L'\\');
    return out + L"\"";
}

int run(const std::vector<string>& args) {
    std::wstring command;
    for (const auto& arg : args) {
        if (!command.empty())
            command += L' ';
        command += quote(fs::u8path(arg).native());
    }

    STARTUPINFOW start{};
    start.cb = sizeof start;
    PROCESS_INFORMATION process{};
    if (!CreateProcessW(nullptr, command.data(), nullptr, nullptr, TRUE, 0, nullptr, nullptr,
                        &start, &process)) {
        throw std::system_error(GetLastError(), std::system_category(),
                                "Impossibile avviare " + args.front());
    }
    CloseHandle(process.hThread);

    DWORD code = 1;
    bool ok = WaitForSingleObject(process.hProcess, INFINITE) == WAIT_OBJECT_0
              && GetExitCodeProcess(process.hProcess, &code);
    CloseHandle(process.hProcess);
    if (!ok)
        throw std::runtime_error("Impossibile leggere il codice di uscita del processo.");
    return static_cast<int>(code);
}

string clangPath() {
    const auto* path = _wgetenv(L"CLANG");
    return path && *path ? fs::path(path).u8string() : "clang.exe";
}

bool executable(const fs::path& path) {
    std::ifstream input(path, std::ios::binary);
    return input.get() == 'M' && input.get() == 'Z';
}

fs::path makeTempDir(const fs::path& parent) {
    std::random_device random;
    for (int attempt = 0; attempt < 64; ++attempt) {
        auto dir =
            parent / (".buhaiolo-" + std::to_string(random()) + "-" + std::to_string(random()));
        if (fs::create_directory(dir))
            return dir;
    }
    throw std::runtime_error("Non riesco a creare la cartella temporanea.");
}

#else

int run(const std::vector<string>& args) {
    std::vector<char*> argv;
    for (const auto& arg : args)
        argv.push_back(const_cast<char*>(arg.c_str()));
    argv.push_back(nullptr);

    pid_t pid;
    int err = posix_spawnp(&pid, argv.front(), nullptr, nullptr, argv.data(), environ);
    if (err)
        throw std::runtime_error("Impossibile avviare " + args.front() + " (" + std::strerror(err)
                                 + ").");

    int status;
    while (waitpid(pid, &status, 0) < 0) {
        if (errno != EINTR)
            throw std::runtime_error("Errore durante l'esecuzione.");
    }

    if (WIFSIGNALED(status))
        return 128 + WTERMSIG(status);
    return WEXITSTATUS(status);
}

string clangPath() {
    const char* path = std::getenv("CLANG");
    return path && *path ? path : "clang";
}

bool executable(const fs::path& path) {
    return access(path.c_str(), X_OK) == 0;
}

fs::path makeTempDir(const fs::path& parent) {
    string pattern = (parent / ".buhaiolo-XXXXXX").string();
    if (!mkdtemp(pattern.data()))
        throw std::runtime_error("Non riesco a creare i file temporanei in " + parent.string()
                                 + " (" + std::strerror(errno) + ").");
    return pattern;
}
#endif

} // namespace host
