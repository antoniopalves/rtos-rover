#include <arpa/inet.h>
#include <cerrno>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <poll.h>
#include <sys/socket.h>
#include <termios.h>
#include <unistd.h>

namespace {

volatile sig_atomic_t g_running = 1;

void handle_signal(int) {
    g_running = 0;
}

class RawTerminalGuard {
public:
    RawTerminalGuard() {
        if (isatty(STDIN_FILENO) && tcgetattr(STDIN_FILENO, &orig_) == 0) {
            termios raw = orig_;
            raw.c_lflag &= ~static_cast<tcflag_t>(ICANON | ECHO);
            raw.c_cc[VMIN] = 1;
            raw.c_cc[VTIME] = 0;
            if (tcsetattr(STDIN_FILENO, TCSANOW, &raw) == 0) {
                active_ = true;
            }
        }
    }

    ~RawTerminalGuard() {
        if (active_) {
            tcsetattr(STDIN_FILENO, TCSANOW, &orig_);
        }
    }

    RawTerminalGuard(const RawTerminalGuard&) = delete;
    RawTerminalGuard& operator=(const RawTerminalGuard&) = delete;

private:
    termios orig_{};
    bool active_ = false;
};

int connect_tcp(const char* host, int port) {
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) {
        std::perror("socket");
        return -1;
    }

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(static_cast<uint16_t>(port));
    if (inet_pton(AF_INET, host, &addr.sin_addr) != 1) {
        std::fprintf(stderr, "Invalid IP address: %s\n", host);
        close(fd);
        return -1;
    }

    if (connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
        std::perror("connect");
        close(fd);
        return -1;
    }

    return fd;
}

bool send_command(int sock_fd, float vx, float wz) {
    char buf[64];
    int n = std::snprintf(buf, sizeof(buf), "{\"T\":13,\"X\":%.2f,\"Z\":%.2f}\n", vx, wz);
    if (n <= 0 || static_cast<size_t>(n) >= sizeof(buf)) {
        return false;
    }

    size_t total_sent = 0;
    while (total_sent < static_cast<size_t>(n)) {
        ssize_t sent = send(sock_fd, buf + total_sent, static_cast<size_t>(n) - total_sent, MSG_NOSIGNAL);
        if (sent <= 0) {
            if (sent < 0 && errno == EINTR) {
                continue;
            }
            return false;
        }
        total_sent += static_cast<size_t>(sent);
    }
    return true;
}

}  // namespace

int main(int argc, char* argv[]) {
    const char* host = (argc > 1) ? argv[1] : "127.0.0.1";
    int port = (argc > 2) ? std::atoi(argv[2]) : 5555;

    struct sigaction sa{};
    sa.sa_handler = handle_signal;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    sigaction(SIGINT, &sa, nullptr);
    sigaction(SIGTERM, &sa, nullptr);

    int sock_fd = connect_tcp(host, port);
    if (sock_fd < 0) {
        std::fprintf(stderr, "Failed to connect to %s:%d (is 'idf.py qemu' running?)\n", host, port);
        return 1;
    }

    RawTerminalGuard term_guard;

    std::printf("Connected to %s:%d\n", host, port);
    std::printf("Controls: [w/s] forward/back | [a/d] left/right | [x/space] stop | [q] quit | [Ctrl+C] abort (tests watchdog)\n");
    std::fflush(stdout);

    using Clock = std::chrono::steady_clock;
    constexpr auto kKeepAlivePeriod = std::chrono::milliseconds(100);

    float vx = 0.0f;
    float wz = 0.0f;
    bool is_moving = false;
    bool clean_quit = false;
    auto last_send = Clock::now();

    pollfd fds[2]{};
    fds[0].fd = STDIN_FILENO;
    fds[0].events = POLLIN;
    fds[1].fd = sock_fd;
    fds[1].events = POLLIN;

    while (g_running) {
        int timeout_ms = 100;
        if (is_moving) {
            auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - last_send);
            auto remaining = kKeepAlivePeriod - elapsed;
            timeout_ms = (remaining.count() > 0) ? static_cast<int>(remaining.count()) : 0;
        }

        int ready = poll(fds, 2, timeout_ms);
        if (ready < 0) {
            if (errno == EINTR) {
                continue;
            }
            std::perror("poll");
            break;
        }

        if (ready > 0 && (fds[1].revents & POLLIN)) {
            char rx_buf[256];
            ssize_t n = recv(sock_fd, rx_buf, sizeof(rx_buf), 0);
            if (n <= 0) {
                std::fprintf(stderr, "\nESP32 disconnected.\n");
                break;
            }
            ssize_t written = write(STDOUT_FILENO, rx_buf, static_cast<size_t>(n));
            (void)written;
        }

        if (ready > 0 && (fds[0].revents & POLLIN)) {
            char ch = 0;
            if (read(STDIN_FILENO, &ch, 1) == 1) {
                bool valid = true;
                switch (ch) {
                    case 'w': case 'W': vx = 0.5f;  wz = 0.0f;  break;
                    case 's': case 'S': vx = -0.5f; wz = 0.0f;  break;
                    case 'a': case 'A': vx = 0.0f;  wz = 1.0f;  break;
                    case 'd': case 'D': vx = 0.0f;  wz = -1.0f; break;
                    case 'x': case 'X': case ' ': vx = 0.0f; wz = 0.0f; break;
                    case 'q': case 'Q':
                        clean_quit = true;
                        g_running = 0;
                        valid = false;
                        break;
                    default:
                        valid = false;
                        break;
                }

                if (valid) {
                    if (!send_command(sock_fd, vx, wz)) {
                        std::fprintf(stderr, "\nFailed to send command.\n");
                        break;
                    }
                    last_send = Clock::now();
                    is_moving = (vx != 0.0f || wz != 0.0f);
                }
            }
        }

        if (is_moving && (Clock::now() - last_send) >= kKeepAlivePeriod) {
            if (!send_command(sock_fd, vx, wz)) {
                std::fprintf(stderr, "\nFailed to send keep-alive.\n");
                break;
            }
            last_send = Clock::now();
        }
    }

    if (clean_quit) {
        send_command(sock_fd, 0.0f, 0.0f);
    }

    close(sock_fd);
    std::printf("\nDisconnected.\n");
    return 0;
}
