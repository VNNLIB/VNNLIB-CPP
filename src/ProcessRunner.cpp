#include "ProcessRunner.h"
#include <initializer_list>
#include <stdexcept>
#include <system_error>
#include <thread>

using namespace vnnlib::solver;

// `runProcess` may be called concurrently from several threads (e.g. when a language binding releases its
// interpreter lock around solver calls), so it must not:
//   * leak the pipes of one call into a process spawned by another call, which would stop the first call
//     from seeing end-of-file until the unrelated process exits;
//   * reap child processes other than the one it spawned;
//   * run anything that is not async-signal-safe in a forked child of a multithreaded process.

#ifdef _WIN32
    #include <windows.h>
    #include <vector>

    namespace {
        void readFromPipe(HANDLE source, std::string& out) {
            char buffer[4096];
            DWORD bytes;
            while (true) {
                BOOL success = ReadFile(source, buffer, sizeof(buffer), &bytes, NULL);
                if (!success || bytes <= 0) break;
                out.append(buffer, bytes);
            }
            CloseHandle(source);
        }

        void closeHandles(std::initializer_list<HANDLE> handles) {
            for (HANDLE handle : handles) {
                if (handle != NULL) CloseHandle(handle);
            }
        }
    }

    vnnlib::solver::ProcessResult vnnlib::solver::runProcess(
        const std::string& executable,
        const std::vector<std::string>& arguments
    ) {
        // The write ends of the pipes must be inheritable to be passed to the child process
        SECURITY_ATTRIBUTES sa;
        sa.nLength = sizeof(SECURITY_ATTRIBUTES);
        sa.bInheritHandle = TRUE;
        sa.lpSecurityDescriptor = NULL;

        // Create the pipes for communication between the processes
        HANDLE stdout_read = NULL;
        HANDLE stdout_write = NULL;
        HANDLE stderr_read = NULL;
        HANDLE stderr_write = NULL;
        if (!CreatePipe(&stdout_read, &stdout_write, &sa, 0)) {
            throw std::runtime_error("Error creating pipe.");
        }
        if (!CreatePipe(&stderr_read, &stderr_write, &sa, 0)) {
            closeHandles({stdout_read, stdout_write});
            throw std::runtime_error("Error creating pipe.");
        }

        // Ensure the read end of each pipe is not inherited by the child
        if (!SetHandleInformation(stdout_read, HANDLE_FLAG_INHERIT, 0) || !SetHandleInformation(stderr_read, HANDLE_FLAG_INHERIT, 0)) {
            closeHandles({stdout_read, stdout_write, stderr_read, stderr_write});
            throw std::runtime_error("Error configuring pipe.");
        }

        // Restrict the handles inherited by the child to exactly its own pipes. Without this, a child inherits
        // every inheritable handle in the process, including the pipes of concurrent `runProcess` calls.
        SIZE_T attributeListSize = 0;
        InitializeProcThreadAttributeList(NULL, 1, 0, &attributeListSize);
        std::vector<char> attributeListBuffer(attributeListSize);
        LPPROC_THREAD_ATTRIBUTE_LIST attributeList =
            reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(attributeListBuffer.data());
        if (!InitializeProcThreadAttributeList(attributeList, 1, 0, &attributeListSize)) {
            closeHandles({stdout_read, stdout_write, stderr_read, stderr_write});
            throw std::runtime_error("Error initialising process attributes.");
        }

        HANDLE inheritedHandles[] = {stdout_write, stderr_write};
        if (!UpdateProcThreadAttribute(
                attributeList, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST,
                inheritedHandles, sizeof(inheritedHandles), NULL, NULL)) {
            DeleteProcThreadAttributeList(attributeList);
            closeHandles({stdout_read, stdout_write, stderr_read, stderr_write});
            throw std::runtime_error("Error setting process attributes.");
        }

        // Initialise the result
        vnnlib::solver::ProcessResult result;
        result.exitedNormally = false;

        // Create a string for the command line arguments
        std::string args = executable;
        for (const auto& argument : arguments) {
            args += " ";
            args += argument.c_str();
        }

        // Create the child process
        PROCESS_INFORMATION pi{};
        STARTUPINFOEXA si{};
        si.StartupInfo.cb = sizeof(STARTUPINFOEXA);
        si.StartupInfo.hStdError = stderr_write;
        si.StartupInfo.hStdOutput = stdout_write;
        si.StartupInfo.dwFlags |= STARTF_USESTDHANDLES;
        si.lpAttributeList = attributeList;
        BOOL success = CreateProcessA(
            NULL,
            args.data(),
            NULL,
            NULL,
            TRUE,
            EXTENDED_STARTUPINFO_PRESENT,
            NULL,
            NULL,
            &si.StartupInfo,
            &pi
        );
        const DWORD launchError = success ? 0 : GetLastError();
        DeleteProcThreadAttributeList(attributeList);

        // Close the write handles from the parent
        CloseHandle(stdout_write);
        CloseHandle(stderr_write);

        // Read stderr on a separate thread while reading stdout on this one, to prevent deadlocks
        std::string stdoutText;
        std::string stderrText;
        std::thread stderrReader(readFromPipe, stderr_read, std::ref(stderrText));
        readFromPipe(stdout_read, stdoutText);
        stderrReader.join();

        // Set the fields of the result object
        result.stdoutText = stdoutText;
        result.stderrText = stderrText;

        if (!success) {
            result.launchError = std::system_category().message(static_cast<int>(launchError));
        } else {
            WaitForSingleObject(pi.hProcess, INFINITE);

            // Check if the program exited normally
            DWORD exitCode = 0;
            if (GetExitCodeProcess(pi.hProcess, &exitCode)) {
                result.exitedNormally = true;
                result.exitCode = exitCode;
            }

            // Close the process handles
            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);
        }

        return result;
    }
#else
    #include <cerrno>
    #include <fcntl.h>
    #include <spawn.h>
    #include <unistd.h>
    #include <sys/wait.h>

    extern char **environ;

    namespace {
        void readFromPipe(int source, std::string& out) {
            char buffer[4096];
            while (true) {
                ssize_t bytes = read(source, buffer, sizeof(buffer));
                if (bytes < 0 && errno == EINTR) continue;
                if (bytes <= 0) break;
                out.append(buffer, bytes);
            }
            close(source);
        }

        // Create a pipe whose ends are both close-on-exec, so that processes spawned concurrently by other
        // threads do not inherit them. The child's ends are explicitly duplicated onto its stdout/stderr.
        bool createPipe(int fds[2]) {
        #ifdef __APPLE__
            // macOS has no pipe2. The window between pipe and fcntl is closed by POSIX_SPAWN_CLOEXEC_DEFAULT below.
            if (pipe(fds) == -1) return false;
            if (fcntl(fds[0], F_SETFD, FD_CLOEXEC) == -1 || fcntl(fds[1], F_SETFD, FD_CLOEXEC) == -1) {
                close(fds[0]);
                close(fds[1]);
                return false;
            }
            return true;
        #else
            return pipe2(fds, O_CLOEXEC) == 0;
        #endif
        }

        void closeFds(std::initializer_list<int> fds) {
            for (int fd : fds) close(fd);
        }
    }

    vnnlib::solver::ProcessResult vnnlib::solver::runProcess(
        const std::string& executable,
        const std::vector<std::string>& arguments
    ) {
        // Convert arguments into array of char *, in the form {executable, arg1, arg2, ..., null}
        std::vector<char *> args;
        args.push_back(const_cast<char *>(executable.c_str()));
        for (const auto& argument : arguments) args.push_back(const_cast<char *>(argument.c_str()));
        args.push_back(nullptr);

        // Create the pipes for communication between the processes
        int stdout_pipe[2];
        int stderr_pipe[2];
        if (!createPipe(stdout_pipe)) {
            throw std::runtime_error("Error creating pipe.");
        }
        if (!createPipe(stderr_pipe)) {
            closeFds({stdout_pipe[0], stdout_pipe[1]});
            throw std::runtime_error("Error creating pipe.");
        }

        // Set the stdout and stderr of the child process to the write ends of the pipes. posix_spawn is used
        // rather than fork/exec, so that no code runs in a forked copy of this (possibly multithreaded) process.
        posix_spawn_file_actions_t actions;
        posix_spawnattr_t attributes;
        bool actionsInitialised = posix_spawn_file_actions_init(&actions) == 0;
        bool attributesInitialised = posix_spawnattr_init(&attributes) == 0;
        bool configured = actionsInitialised && attributesInitialised
            && posix_spawn_file_actions_adddup2(&actions, stdout_pipe[1], STDOUT_FILENO) == 0
            && posix_spawn_file_actions_adddup2(&actions, stderr_pipe[1], STDERR_FILENO) == 0;
    #ifdef __APPLE__
        // Close every descriptor in the child other than those explicitly set up, keeping stdin inherited
        configured = configured
            && posix_spawn_file_actions_addinherit_np(&actions, STDIN_FILENO) == 0
            && posix_spawnattr_setflags(&attributes, POSIX_SPAWN_CLOEXEC_DEFAULT) == 0;
    #endif

        pid_t pid = -1;
        int spawnError = configured
            ? posix_spawnp(&pid, args[0], &actions, &attributes, args.data(), environ)
            : -1;

        if (actionsInitialised) posix_spawn_file_actions_destroy(&actions);
        if (attributesInitialised) posix_spawnattr_destroy(&attributes);

        // Close the write ends of the pipes in the parent
        closeFds({stdout_pipe[1], stderr_pipe[1]});

        if (!configured) {
            closeFds({stdout_pipe[0], stderr_pipe[0]});
            throw std::runtime_error("Error configuring process.");
        }

        // Initialise the result
        vnnlib::solver::ProcessResult result;
        result.exitedNormally = false;

        // If the process could not be started (e.g. the executable was not found) report why
        if (spawnError != 0) {
            closeFds({stdout_pipe[0], stderr_pipe[0]});
            result.launchError = std::system_category().message(spawnError);
            return result;
        }

        // Read stderr on a separate thread while reading stdout on this one, to prevent deadlocks
        std::string stdoutText;
        std::string stderrText;
        std::thread stderrReader(readFromPipe, stderr_pipe[0], std::ref(stderrText));
        readFromPipe(stdout_pipe[0], stdoutText);
        stderrReader.join();

        // Wait for this specific child, so that processes started by other threads are not reaped
        int status;
        pid_t waited;
        do {
            waited = waitpid(pid, &status, 0);
        } while (waited == -1 && errno == EINTR);
        if (waited == -1) {
            throw std::runtime_error("Error waiting for solver " + executable + " to finish.");
        }

        // Set the fields of the result object
        result.stdoutText = stdoutText;
        result.stderrText = stderrText;

        // Check if the program exited normally
        if (WIFEXITED(status)) {
            result.exitedNormally = true;
            result.exitCode = WEXITSTATUS(status);
        } else if (WIFSIGNALED(status)) {
            result.signal = WTERMSIG(status);
        }

        return result;
    }
#endif
