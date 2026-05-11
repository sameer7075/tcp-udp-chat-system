#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <time.h>

#define PORT 8081
#define MAX_CLIENTS 10
#define BUFFER_SIZE 512

struct Client {
    struct sockaddr_in addr;
    char username[50];
    char status[10];
};

struct Client clients[MAX_CLIENTS];
int client_count = 0;

//-------------------------------------------- 
int find_client(struct sockaddr_in *addr) {
    for (int i = 0; i < client_count; i++) {
        if (clients[i].addr.sin_addr.s_addr == addr->sin_addr.s_addr &&
            clients[i].addr.sin_port == addr->sin_port) {
            return i;
        }
    }
    return -1;
}

void add_client(struct sockaddr_in *addr, char *username) {
    if (client_count >= MAX_CLIENTS) return;

    clients[client_count].addr = *addr;
    strcpy(clients[client_count].username, username);
    strcpy(clients[client_count].status, "online");
    client_count++;
}

void remove_client(int index) {
    for (int i = index; i < client_count - 1; i++) {
        clients[i] = clients[i + 1];
    }
    client_count--;
}

void broadcast(int sock, char *msg) {
    for (int i = 0; i < client_count; i++) {
        sendto(sock, msg, strlen(msg), 0,
               (struct sockaddr*)&clients[i].addr,
               sizeof(clients[i].addr));
    }
}

void broadcast_to_online(int sock, char *msg) {
    for (int i = 0; i < client_count; i++) {
        if (strcmp(clients[i].status, "online") == 0) {
            sendto(sock, msg, strlen(msg), 0,
                   (struct sockaddr*)&clients[i].addr,
                   sizeof(clients[i].addr));
        }
    }
}

char* get_timestamp() {
    static char timestamp[100];
    time_t now = time(NULL);
    struct tm* timeinfo = localtime(&now);
    strftime(timestamp, sizeof(timestamp), "%Y-%m-%d %H:%M:%S", timeinfo);
    return timestamp;
}
//-------------------------------------------- 

int main() {
    char buffer[BUFFER_SIZE];

    struct sockaddr_in server_address, client_address;
    socklen_t client_len = sizeof(client_address);

    // Create UDP socket
    int server_socket = socket(AF_INET, SOCK_DGRAM, 0);
    if (server_socket < 0) {
        perror("socket");
        exit(1);
    }

    // Server config
    server_address.sin_family = AF_INET;
    server_address.sin_port = htons(PORT);
    server_address.sin_addr.s_addr = INADDR_ANY;

    // Bind
    if (bind(server_socket, (struct sockaddr *)&server_address, sizeof(server_address)) < 0) {
        perror("bind");
        exit(1);
    }

    printf("UDP Server running on port %d...\n", PORT);

    // Main loop
    while (1) {
        memset(buffer, 0, sizeof(buffer));

        recvfrom(server_socket, buffer, sizeof(buffer), 0,
                 (struct sockaddr *)&client_address, &client_len);

        printf("[%s] [RECV] %s\n", get_timestamp(), buffer);

        // -------- JOIN --------
        if (strncmp(buffer, "JOIN", 4) == 0) {
            char username[50];
            sscanf(buffer, "JOIN %s", username);

            if (find_client(&client_address) == -1) {
                add_client(&client_address, username);

                printf("[%s] [CONN] %s joined\n", get_timestamp(), username);

                char msg[BUFFER_SIZE];
                snprintf(msg, sizeof(msg),
                         "[SERVER]: %s has joined the chat", username);

                broadcast(server_socket, msg);
            }
        }

        // -------- MESSAGE --------
        else if (strncmp(buffer, "MSG", 3) == 0) {
            char username[50], text[200];
            sscanf(buffer, "MSG %s %[^\n]", username, text);

            char msg[BUFFER_SIZE];
            snprintf(msg, sizeof(msg), "[%s]: %s", username, text);

            printf("[%s] [MSG] %s: %s\n", get_timestamp(), username, text);

            broadcast(server_socket, msg);
        }

        // -------- STATUS --------
        else if (strncmp(buffer, "STATUS", 6) == 0) {
            char username[50], status[10];
            sscanf(buffer, "STATUS %s %s", username, status);

            int idx = find_client(&client_address);
            if (idx != -1) {
                strcpy(clients[idx].status, status);

                printf("[%s] [STATUS] %s -> %s\n", get_timestamp(), username, status);

                char msg[BUFFER_SIZE];
                snprintf(msg, sizeof(msg),
                         "[SERVER]: %s is now %s", username, status);

                broadcast(server_socket, msg);
            }
        }

        // -------- EXIT --------
        else if (strncmp(buffer, "EXIT", 4) == 0) {
            char username[50];
            sscanf(buffer, "EXIT %s", username);

            int idx = find_client(&client_address);
            if (idx != -1) {
                printf("[%s] [DISC] %s left\n", get_timestamp(), username);

                char msg[BUFFER_SIZE];
                snprintf(msg, sizeof(msg),
                         "[SERVER]: %s has left the chat", username);

                broadcast(server_socket, msg);

                remove_client(idx);
            }
        }

        // -------- BROADCAST --------
        else if (strncmp(buffer, "BROADCAST", 9) == 0) {
            char username[50], text[200];
            sscanf(buffer, "BROADCAST %s %[^\n]", username, text);

            char msg[BUFFER_SIZE];
            snprintf(msg, sizeof(msg), "[%s - BROADCAST]: %s", username, text);

            printf("[%s] [BROADCAST] %s: %s\n", get_timestamp(), username, text);

            broadcast(server_socket, msg);
        }

        // -------- UNKNOWN --------
        else {
            printf("[%s] [WARN] Unknown command\n", get_timestamp());
        }
    }

    close(server_socket);
    return 0;
}