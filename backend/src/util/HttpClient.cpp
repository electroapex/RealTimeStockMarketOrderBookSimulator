/**
 * @file HttpClient.cpp
 *
 * curl-based HTTPS GET implementation (no shell, no extra library).
 */

#include "util/HttpClient.hpp"

#include <sys/wait.h>
#include <unistd.h>

#include <cerrno>
#include <cstring>

namespace util {

namespace {

/** curl config values are double-quoted; reject anything that could break out. */
bool isSafeConfigValue(const std::string& value) {
    return value.find('"') == std::string::npos && value.find('\n') == std::string::npos &&
           value.find('\r') == std::string::npos && value.find('\\') == std::string::npos;
}

}  // namespace

bool httpGet(const std::string& url, const std::vector<std::string>& headers,
             int timeoutSeconds, std::string& body, std::string& error) {
    if (!isSafeConfigValue(url)) {
        error = "unsafe characters in URL";
        return false;
    }
    std::string config = "url = \"" + url + "\"\n";
    for (const auto& header : headers) {
        if (!isSafeConfigValue(header)) {
            error = "unsafe characters in header";
            return false;
        }
        config += "header = \"" + header + "\"\n";
    }

    int toChild[2];
    int fromChild[2];
    if (pipe(toChild) != 0 || pipe(fromChild) != 0) {
        error = std::string("pipe failed: ") + std::strerror(errno);
        return false;
    }

    pid_t pid = fork();
    if (pid < 0) {
        error = std::string("fork failed: ") + std::strerror(errno);
        return false;
    }
    if (pid == 0) {
        dup2(toChild[0], STDIN_FILENO);
        dup2(fromChild[1], STDOUT_FILENO);
        close(toChild[0]);
        close(toChild[1]);
        close(fromChild[0]);
        close(fromChild[1]);
        std::string timeout = std::to_string(timeoutSeconds);
        // --fail makes HTTP >= 400 a non-zero exit code.
        execlp("curl", "curl", "--silent", "--show-error", "--fail", "--max-time",
               timeout.c_str(), "-K", "-", static_cast<char*>(nullptr));
        _exit(127);
    }

    close(toChild[0]);
    close(fromChild[1]);
    // The config is tiny (well under the pipe buffer), so one write is enough.
    ssize_t written = write(toChild[1], config.data(), config.size());
    close(toChild[1]);
    (void)written;

    body.clear();
    char buffer[4096];
    ssize_t count = 0;
    while ((count = read(fromChild[0], buffer, sizeof(buffer))) > 0) {
        body.append(buffer, static_cast<std::size_t>(count));
    }
    close(fromChild[0]);

    int status = 0;
    waitpid(pid, &status, 0);
    if (WIFEXITED(status) && WEXITSTATUS(status) == 0) return true;
    if (WIFEXITED(status) && WEXITSTATUS(status) == 127) {
        error = "curl is not installed";
    } else {
        error = "curl failed (exit " + std::to_string(WIFEXITED(status) ? WEXITSTATUS(status) : -1) + ")";
    }
    return false;
}

}  // namespace util
