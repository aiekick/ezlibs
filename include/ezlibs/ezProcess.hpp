#pragma once

/*
MIT License

Copyright (c) 2014-2026 Stephane Cuillerdier (aka aiekick)

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
*/

// ezProcess is part of the ezLibs project : https://github.com/aiekick/ezLibs.git

// A program started with its input and its output in our hands, talked to line
// by line : what it says is read without waiting, on a file descriptor that
// poll knows. Its errors go where ours go. Or a program that goes on without us.
// On unix ; elsewhere (windows, the web) start and startAlone say that they can not.

#include "ezOS.hpp"

#include <cstddef>
#include <string>
#include <vector>

#if defined(UNIX_OS) && !defined(EMSCRIPTEN_OS)
#define EZ_PROCESS_AVAILABLE
#include <cerrno>
#include <csignal>
#include <cstring>
#include <fcntl.h>
#include <spawn.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
extern char** environ;
#endif

namespace ez {

class Process {
private:
    long m_pid{-1};
    int m_input{-1};   // what it reads
    int m_output{-1};  // what it writes
    size_t m_largestLine{};
    std::string m_pending;  // of a line that is not whole yet

public:
    // a longer line is a mistake : it is taken as the end
    explicit Process(size_t aLargestLine = getDefaultLargestLine()) : m_largestLine(aLargestLine) {}
    ~Process() { stop(); }
    Process(const Process&) = delete;
    Process& operator=(const Process&) = delete;

    static size_t getDefaultLargestLine() { return static_cast<size_t>(1) << 20; }

    bool isStarted() const { return m_pid > 0; }
    // to wait for what it says, with poll : -1 when there is nothing to wait for
    int getOutput() const { return m_output; }

    // aCommand : the program, looked for in the PATH if it has no folder, then
    // what it is given. the one before is stopped. false : aoReason says why
    bool start(const std::vector<std::string>& aCommand, std::string& aoReason) {
        stop();
        if (aCommand.empty()) {
            aoReason = "no program";
            return false;
        }
#ifdef EZ_PROCESS_AVAILABLE
        int input[2] = {-1, -1};
        int output[2] = {-1, -1};
        if (!m_openPipe(input) || !m_openPipe(output)) {
            aoReason = std::strerror(errno);
            m_closeEnd(input[0]);
            m_closeEnd(input[1]);
            return false;
        }
        auto words = m_getWords(aCommand);
        // SIGPIPE ignored here would be ignored there too
        posix_spawnattr_t attributes;
        posix_spawnattr_init(&attributes);
        sigset_t usual;
        sigemptyset(&usual);
        sigaddset(&usual, SIGPIPE);
        posix_spawnattr_setsigdefault(&attributes, &usual);
        posix_spawnattr_setflags(&attributes, POSIX_SPAWN_SETSIGDEF);
        posix_spawn_file_actions_t actions;
        posix_spawn_file_actions_init(&actions);
        posix_spawn_file_actions_adddup2(&actions, input[0], STDIN_FILENO);
        posix_spawn_file_actions_adddup2(&actions, output[1], STDOUT_FILENO);
        pid_t pid{-1};
        const int error = posix_spawnp(&pid, words[0], &actions, &attributes, words.data(), environ);
        posix_spawn_file_actions_destroy(&actions);
        posix_spawnattr_destroy(&attributes);
        m_closeEnd(input[0]);
        m_closeEnd(output[1]);
        m_input = input[1];
        m_output = output[0];
        if (error != 0) {
            aoReason = aCommand[0] + " : " + std::strerror(error);
            stop();
            return false;
        }
        m_pid = pid;
        fcntl(m_output, F_SETFL, fcntl(m_output, F_GETFL) | O_NONBLOCK);
        return true;
#else
        aoReason = "not supported on this system";
        return false;
#endif
    }

    // starts it and leaves it : it goes on after us, away from our terminal, with
    // nothing to read, and nobody has to wait for its end. aCommand, aoReason and
    // the result : as start
    static bool startAlone(const std::vector<std::string>& aCommand, std::string& aoReason) {
        if (aCommand.empty()) {
            aoReason = "no program";
            return false;
        }
#ifdef EZ_PROCESS_AVAILABLE
        int told[2] = {-1, -1};  // why it did not start ; it ends without a word when it did
        if (!m_openPipe(told)) {
            aoReason = std::strerror(errno);
            return false;
        }
        auto words = m_getWords(aCommand);
        const pid_t first = fork();
        if (first == 0) {
            // the first one ends at once : the second one is then the child of nobody
            setsid();
            const pid_t second = fork();
            if (second == 0) {
                std::signal(SIGPIPE, SIG_DFL);  // ignored here, it would be ignored there too
                const int nothing = open("/dev/null", O_RDONLY);
                if (nothing > STDIN_FILENO) {
                    dup2(nothing, STDIN_FILENO);
                    close(nothing);
                }
                execvp(words[0], words.data());
            }
            const int error = (second <= 0) ? errno : 0;
            if ((error != 0) && (write(told[1], &error, sizeof(error)) < 0)) {
                _exit(1);
            }
            _exit(0);
        }
        int error = (first < 0) ? errno : 0;
        m_closeEnd(told[1]);
        if (first > 0) {
            while ((waitpid(first, nullptr, 0) < 0) && (errno == EINTR)) {
            }
            while ((read(told[0], &error, sizeof(error)) < 0) && (errno == EINTR)) {
            }
        }
        m_closeEnd(told[0]);
        if (error != 0) {
            aoReason = aCommand[0] + " : " + std::strerror(error);
        }
        return error == 0;
#else
        aoReason = "not supported on this system";
        return false;
#endif
    }

    // what it said since the last time, added to aoLines, without waiting.
    // false : it will say nothing more
    bool readLines(std::vector<std::string>& aoLines) {
#ifdef EZ_PROCESS_AVAILABLE
        char chunk[4096];
        while (m_output >= 0) {
            const auto count = read(m_output, chunk, sizeof(chunk));
            if (count > 0) {
                m_pending.append(chunk, static_cast<size_t>(count));
                size_t from{};
                for (auto end = m_pending.find('\n'); end != std::string::npos; end = m_pending.find('\n', from)) {
                    aoLines.push_back(m_pending.substr(from, end - from));
                    from = end + 1;
                }
                m_pending.erase(0, from);
                if (m_pending.size() > m_largestLine) {
                    return false;
                }
            } else if ((count == 0) || (errno != EINTR)) {
                return (count < 0) && (errno == EAGAIN);
            }
        }
#else
        (void)aoLines;
#endif
        return false;
    }

    // false : it does not listen any more. SIGPIPE must be ignored by the app :
    // writing to a program that is over ends ours otherwise
    bool writeLine(const std::string& aLine) {
#ifdef EZ_PROCESS_AVAILABLE
        const auto text = aLine + "\n";
        size_t written{};
        while ((m_input >= 0) && (written < text.size())) {
            const auto count = write(m_input, text.data() + written, text.size() - written);
            if (count > 0) {
                written += static_cast<size_t>(count);
            } else if (errno != EINTR) {
                return false;
            }
        }
#else
        (void)aLine;
#endif
        return m_input >= 0;
    }

    // its input ends, and it is waited for : a program that does not end with
    // its input holds us
    void stop() {
#ifdef EZ_PROCESS_AVAILABLE
        m_closeEnd(m_input);
        m_closeEnd(m_output);
        m_pending.clear();
        if (m_pid > 0) {
            while ((waitpid(static_cast<pid_t>(m_pid), nullptr, 0) < 0) && (errno == EINTR)) {
            }
            m_pid = -1;
        }
#endif
    }

private:
#ifdef EZ_PROCESS_AVAILABLE
    // as the system takes them : they live as long as aCommand
    static std::vector<char*> m_getWords(const std::vector<std::string>& aCommand) {
        std::vector<char*> words;
        for (const auto& word : aCommand) {
            words.push_back(const_cast<char*>(word.c_str()));
        }
        words.push_back(nullptr);
        return words;
    }
    static void m_closeEnd(int& aoEnd) {
        if (aoEnd >= 0) {
            close(aoEnd);
            aoEnd = -1;
        }
    }
    // closed in every other program that is started
    static bool m_openPipe(int (&aoEnds)[2]) {
#ifdef LINUX_OS
        return pipe2(aoEnds, O_CLOEXEC) == 0;
#else
        if (pipe(aoEnds) != 0) {
            return false;
        }
        fcntl(aoEnds[0], F_SETFD, FD_CLOEXEC);
        fcntl(aoEnds[1], F_SETFD, FD_CLOEXEC);
        return true;
#endif
    }
#endif
};

}  // namespace ez
