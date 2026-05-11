#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/select.h>

#define SERVER_IP "127.0.0.1"
#define SERVER_PORT 8081
#define BUFFER_SIZE 512

int main() {
    char input_buffer[BUFFER_SIZE];
    char server_buffer[BUFFER_SIZE];
    struct sockaddr_in server_address;
    socklen_t addr_len = sizeof(server_address);

    // Create UDP socket
    int sock = socket(AF_INET, SOCK_DGRAM, 0);
    if (sock < 0) { perror("socket"); exit(1); }

    // Server configuration
    server_address.sin_family = AF_INET;
    server_address.sin_port = htons(SERVER_PORT);
    server_address.sin_addr.s_addr = inet_addr(SERVER_IP);

    // Enter username
    char username[50];
    printf("Enter username: ");
    fflush(stdout);
    fgets(username, sizeof(username), stdin);
    username[strcspn(username, "\n")] = 0;

    // Track user's current status
    char user_status[10];
    strcpy(user_status, "online");

    // Send JOIN message
    snprintf(input_buffer, sizeof(input_buffer), "JOIN %s", username);
    sendto(sock, input_buffer, strlen(input_buffer), 0, (struct sockaddr *)&server_address, addr_len);

    printf("Joined chat as '%s'. Type /exit to leave.\n", username);
    printf("> ");
    fflush(stdout);

    fd_set read_fds;
    int max_fd = sock > STDIN_FILENO ? sock : STDIN_FILENO;

    while (1) {
        FD_ZERO(&read_fds);
        FD_SET(STDIN_FILENO, &read_fds); // user input
        FD_SET(sock, &read_fds);         // server messages

        int activity = select(max_fd + 1, &read_fds, NULL, NULL, NULL);
        if (activity < 0) continue;

        // ---------------- USER INPUT ----------------
        if (FD_ISSET(STDIN_FILENO, &read_fds)) {
            memset(input_buffer, 0, sizeof(input_buffer));
            if (!fgets(input_buffer, sizeof(input_buffer), stdin)) break;
            input_buffer[strcspn(input_buffer, "\n")] = 0;

            char sendbuf[BUFFER_SIZE];

            if (strncmp(input_buffer, "/exit", 5) == 0) {
                snprintf(sendbuf, sizeof(sendbuf), "EXIT %s", username);
                sendto(sock, sendbuf, strlen(sendbuf), 0, (struct sockaddr *)&server_address, addr_len);
                printf("Exiting...\n");
                break;
            } else if (strncmp(input_buffer, "/status", 7) == 0) {
                char status[10];
                if (sscanf(input_buffer, "/status %9s", status) == 1) {
                    strcpy(user_status, status);  
                    snprintf(sendbuf, sizeof(sendbuf), "STATUS %s %s", username, status);
                    sendto(sock, sendbuf, strlen(sendbuf), 0, (struct sockaddr *)&server_address, addr_len);
                } else {
                    printf("Usage: /status <online/away/busy>\n> ");
                    fflush(stdout);
                    continue;
                }
            } else if (strncmp(input_buffer, "/help", 5) == 0) {
                char help_msg[512];
                snprintf(help_msg, sizeof(help_msg),
                        "Available commands:\n"
                        "/broadcast <text>   - Send broadcast to online users\n"
                        "/status <status>    - Set status (online/away/busy)\n"
                        "/help               - Show this help\n"
                        "/exit               - Disconnect\n"
                    );
                printf("%s> ", help_msg);
                fflush(stdout);
                continue;
            } else if (strncmp(input_buffer, "/broadcast", 10) == 0) {
                if (strcmp(user_status, "online") != 0) {
                    printf("Cannot broadcast when status is '%s'. Set status to online first.\n> ", user_status);
                    fflush(stdout);
                    continue;
                }
                char *text = input_buffer + 11;  
                if (*text) {
                    snprintf(sendbuf, sizeof(sendbuf), "BROADCAST %s %s", username, text);
                    sendto(sock, sendbuf, strlen(sendbuf), 0, (struct sockaddr *)&server_address, addr_len);
                } else {
                    printf("Usage: /broadcast <text>\n> ");
                    fflush(stdout);
                    continue;
                }
            } else {
                printf("'%.200s' not recognized. Type /help for commands.\n> ", input_buffer);
                fflush(stdout);
                continue;
            }
        }

        // ---------------- SERVER MESSAGE ----------------
        if (FD_ISSET(sock, &read_fds)) {
            memset(server_buffer, 0, sizeof(server_buffer));
            int n = recvfrom(sock, server_buffer, sizeof(server_buffer) - 1, 0, NULL, NULL);
            if (n <= 0) continue;
            server_buffer[n] = '\0';

            printf("\r\033[K%s\n> ", server_buffer); 
            fflush(stdout);
        }
    }

    close(sock);
    return 0;
}