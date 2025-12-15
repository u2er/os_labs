#define _POSIX_C_SOURCE 200809L
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <errno.h>
#include <string.h>
#include <fcntl.h>

#define PORT 8080
#define BUF_SIZE 1024


static volatile sig_atomic_t got_sighup = 0;

void sighup_handler(int sig) {
    (void)sig;
    got_sighup = 1;
}

int main() {
    int listen_fd, conn_fd = -1;
    struct sockaddr_in serv_addr;
    fd_set readfds;
    sigset_t block_mask, orig_mask;
    char buffer[BUF_SIZE];

    struct sigaction sa;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    sa.sa_handler = sighup_handler;
    
    if (sigaction(SIGHUP, &sa, NULL) == -1) {
        perror("sigaction");
        exit(EXIT_FAILURE);
    }

    sigemptyset(&block_mask);
    sigaddset(&block_mask, SIGHUP);
    if (sigprocmask(SIG_BLOCK, &block_mask, &orig_mask) == -1) {
        perror("sigprocmask");
        exit(EXIT_FAILURE);
    }

    listen_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (listen_fd < 0) {
        perror("socket");
        exit(EXIT_FAILURE);
    }

    int opt = 1;
    setsockopt(listen_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    memset(&serv_addr, 0, sizeof(serv_addr));
    serv_addr.sin_family = AF_INET;
    serv_addr.sin_addr.s_addr = INADDR_ANY;
    serv_addr.sin_port = htons(PORT);

    if (bind(listen_fd, (struct sockaddr *)&serv_addr, sizeof(serv_addr)) < 0) {
        perror("bind");
        exit(EXIT_FAILURE);
    }

    if (listen(listen_fd, 5) < 0) {
        perror("listen");
        exit(EXIT_FAILURE);
    }

    printf("Server listening on port %d. PID: %d\n", PORT, getpid());
    printf("Send SIGHUP to test signal handling (kill -HUP %d)\n", getpid());

    while (1) {
        FD_ZERO(&readfds);
        FD_SET(listen_fd, &readfds);
        int max_fd = listen_fd;

        if (conn_fd != -1) {
            FD_SET(conn_fd, &readfds);
            if (conn_fd > max_fd) max_fd = conn_fd;
        }

        int ready = pselect(max_fd + 1, &readfds, NULL, NULL, NULL, &orig_mask);

        if (got_sighup) {
            printf("[SIGNAL] Received SIGHUP!\n");
            got_sighup = 0;
        }

        if (ready == -1) {
            if (errno == EINTR) {
                continue;
            }
            else {
                perror("pselect");
                break;
            }
        }

        /* Обработка новых соединений */
        if (FD_ISSET(listen_fd, &readfds)) {
            struct sockaddr_in client_addr;
            socklen_t addr_len = sizeof(client_addr);
            int new_fd = accept(listen_fd, (struct sockaddr *)&client_addr, &addr_len);

            if (new_fd >= 0) {
                printf("[NET] New connection attempt from %s:%d\n", 
                       inet_ntoa(client_addr.sin_addr), ntohs(client_addr.sin_port));

                if (conn_fd == -1) {
                    conn_fd = new_fd;
                    printf("[NET] Connection accepted (FD: %d)\n", conn_fd);
                }
                else {
                    printf("[NET] Connection rejected (Server busy)\n");
                    close(new_fd);
                }
            }
        }

        if (conn_fd != -1 && FD_ISSET(conn_fd, &readfds)) {
            ssize_t bytes_read = read(conn_fd, buffer, sizeof(buffer));

            if (bytes_read > 0) {
                printf("[DATA] Received %zd bytes from client\n", bytes_read);
            }
            else {
                if (bytes_read == 0) {
                    printf("[NET] Client closed connection\n");
                }
                else {
                    perror("read");
                }
                close(conn_fd);
                conn_fd = -1;
            }
        }
    }

    close(listen_fd);
    return 0;
}