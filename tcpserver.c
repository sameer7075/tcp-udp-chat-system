#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/select.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <time.h>
#include "base64.h"

#define PORT 8080
#define MAX_CLIENTS 10
#define MAX_HISTORY 100
#define BUFFER_SIZE 512

struct User {
    char username[50];
    char password[50];
};

struct User users[] = {
    {"alice", "alice123"},
    {"bob", "bob123"},
    {"charlie", "pass"},
    {"sami", "sami123"},
    {"client", "client123"}
};

int num_users = 5;

struct Client {
    int socket;
    char username[50];
    char status[10]; // "online", "away", "busy"

    int is_sending_file;
    int file_remaining;
    int target_socket;
};

struct Client clients[MAX_CLIENTS];
int client_count = 0;

struct Message {
    char sender[50];
    char receiver[50]; 
    char text[200];
};

struct Message history[MAX_HISTORY];
int history_count = 0;

//----------------------------

void add_client(int sock, char *username) {
    if (client_count >= MAX_CLIENTS) return;
    clients[client_count].socket = sock;
    strncpy(clients[client_count].username, username, 50);
    strcpy(clients[client_count].status, "online");
    clients[client_count].is_sending_file = 0;
    clients[client_count].file_remaining = 0;
    clients[client_count].target_socket = -1;
    client_count++;
}

void remove_client(int sock) {
    for (int i = 0; i < client_count; i++) {
        if (clients[i].socket == sock) {
            for (int j = i; j < client_count - 1; j++)
                clients[j] = clients[j + 1];
            client_count--;
            break;
        }
    }
}

void add_to_history(char *sender, const char *receiver, char *text) {
    int index = history_count % MAX_HISTORY;
    strncpy(history[index].sender, sender, 50);
    strncpy(history[index].receiver, receiver, 50);
    strncpy(history[index].text, text, 200);
    history_count++;
}

int get_client_socket(char *username) {
    for (int i = 0; i < client_count; i++) {
        if (strcmp(clients[i].username, username) == 0)
            return clients[i].socket;
    }
    return -1;
}

int authenticate(char *username, char *password) {
    for (int i = 0; i < num_users; i++) {
        if (strcmp(username, users[i].username) == 0 &&
            strcmp(password, users[i].password) == 0) {
            return 1;
        }
    }
    return 0;
}

char* get_timestamp() {
    static char timestamp[100];
    time_t now = time(NULL);
    struct tm* timeinfo = localtime(&now);
    strftime(timestamp, sizeof(timestamp), "%Y-%m-%d %H:%M:%S", timeinfo);
    return timestamp;
}

// -----------------------------------

int main() {
    setvbuf(stdout, NULL, _IONBF, 0);

    int server_socket = socket(AF_INET, SOCK_STREAM, 0);
    if (server_socket < 0) { perror("socket"); exit(1); }

    int opt = 1;
    setsockopt(server_socket, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in server_address;
    server_address.sin_family = AF_INET;
    server_address.sin_port = htons(PORT);
    server_address.sin_addr.s_addr = INADDR_ANY;

    if (bind(server_socket, (struct sockaddr*)&server_address, sizeof(server_address)) < 0) {
        perror("bind"); exit(1);
    }
    if (listen(server_socket, 5) < 0) {
        perror("listen"); exit(1);
    }

    fd_set read_fds;
    int max_fd;

    char buffer[BUFFER_SIZE];

    printf("[%s] Server running on port %d\n", get_timestamp(), PORT);

    while (1) {
        FD_ZERO(&read_fds);
        FD_SET(server_socket, &read_fds);
        max_fd = server_socket;

        // Add client sockets
        for (int i = 0; i < client_count; i++) {
            FD_SET(clients[i].socket, &read_fds);
            if (clients[i].socket > max_fd) max_fd = clients[i].socket;
        }

        int activity = select(max_fd + 1, &read_fds, NULL, NULL, NULL);
        if (activity < 0) continue;

        // New client connection
        if (FD_ISSET(server_socket, &read_fds)) {
            int new_sock = accept(server_socket, NULL, NULL);
            if (new_sock < 0) continue;

            // Receive username and password
            char username[50], password[50];
            int n = recv(new_sock, username, sizeof(username)-1, 0);
            if (n <= 0) { close(new_sock); continue; }
            username[n] = '\0';

            n = recv(new_sock, password, sizeof(password)-1, 0);
            if (n <= 0) { close(new_sock); continue; }
            password[n] = '\0';

            if (!authenticate(username, password)) {
                printf("[%s] [AUTH_FAIL] Failed login attempt - Username: %s\n", get_timestamp(), username);
                send(new_sock, "AUTH_FAIL", 9, 0);
                close(new_sock);
            } 
            else {
                send(new_sock, "AUTH_SUCCESS", 12, 0);
                printf("[%s] [CONN] User connected: %s\n", get_timestamp(), username);
                add_client(new_sock, username);
            }
        }

        // Handle client messages
        for (int i = 0; i < client_count; i++) {
            int sd = clients[i].socket;
            if (FD_ISSET(sd, &read_fds)) {
                memset(buffer, 0, sizeof(buffer));
                int bytes = recv(sd, buffer, sizeof(buffer)-1, 0);

                if (bytes <= 0 || strcmp(buffer, "/exit") == 0) {
                    printf("[%s] [DISC] User disconnected: %s\n", get_timestamp(), clients[i].username);
                    close(sd);
                    remove_client(sd);
                    i--; // Adjust index after removal
                    continue;
                }

                // If client is sending a file
                if (clients[i].is_sending_file) {
                    int to_send = bytes;

                    if (to_send > clients[i].file_remaining)
                        to_send = clients[i].file_remaining;

                    // Forward file data to target
                    send(clients[i].target_socket, buffer, to_send, 0);

                    clients[i].file_remaining -= to_send;

                    // File transfer complete
                    if (clients[i].file_remaining <= 0) {
                        clients[i].is_sending_file = 0;
                        printf("[%s] [FILE] %s completed file transfer\n", get_timestamp(), clients[i].username);
                        send(sd, "File sent successfully\n", 23, 0);
                    }

                    continue; 
                }

                // Private message
                if (strncmp(buffer, "/msg", 4) == 0) {
                    char target[50], msg_text[200];
                    if (sscanf(buffer, "/msg %49s %199[^\n]", target, msg_text) == 2) {
                        int target_sock = get_client_socket(target);
                        if (target_sock != -1) {
                            char full_msg[BUFFER_SIZE];
                            
                            snprintf(full_msg, sizeof(full_msg), "(msg) From %s: %s\n", clients[i].username, msg_text);
                            send(target_sock, full_msg, strlen(full_msg), 0);
                            add_to_history(clients[i].username, target, msg_text);
                            printf("[%s] [MSG] From %s to %s: %s\n", get_timestamp(), clients[i].username, target, msg_text);
                            send(sd, "Message sent\n", 13, 0);
                        } else {
                            printf("[%s] [MSG_ERR] %s tried to message offline user: %s\n", get_timestamp(), clients[i].username, target);
                            send(sd, "User not online\n", 16, 0);
                        }
                    } else {
                        send(sd, "Usage: /msg <user> <text>\n", 28, 0);
                    }
                }

                // History
                else if (strncmp(buffer, "/history", 8) == 0) {
                    int num = 10;
                    int start = history_count - num;
                    if (start < 0) start = 0;

                    for (int j = start; j < history_count; j++) {
                        char full_msg[BUFFER_SIZE];
                        char *sender = history[j % MAX_HISTORY].sender;
                        char *receiver = history[j % MAX_HISTORY].receiver;
                        char *text = history[j % MAX_HISTORY].text;

                        // Show sent and received messages
                        if (strcmp(receiver, clients[i].username) == 0) {
                            // Received private message
                            snprintf(full_msg, sizeof(full_msg), "(msg) From %s: %s\n", sender, text);
                        } 
                        else if (strcmp(sender, clients[i].username) == 0) {
                            // Sent private message
                            snprintf(full_msg, sizeof(full_msg), "(msg) To %s: %s\n", receiver, text);
                        } 
                        else {
                            // Message between other users - skip
                            continue;
                        }

                        send(sd, full_msg, strlen(full_msg), 0);
                    }
                    send(sd, "", 1, 0);
                }

                // Help
                else if (strncmp(buffer, "/help", 5) == 0) {
                    char help_msg[BUFFER_SIZE];
                    snprintf(help_msg, sizeof(help_msg),
                        "Available commands:\n"
                        "/msg <user> <text>  - Send private message\n"
                        "/file <user> <path> - Send file (not implemented)\n"
                        "/history <num>      - Show last messages\n"
                        "/help               - Show this help\n"
                        "/exit               - Disconnect\n"
                    );
                    send(sd, help_msg, strlen(help_msg), 0);
                }

                //file transfer
                else if (strncmp(buffer, "/file", 5) == 0) {
                    char target[50], filename[100];
                    int original_filesize, encoded_filesize;

                    // Try parsing with both sizes first, fallback to old format
                    int parsed = sscanf(buffer, "/file %49s %99s %d %d", target, filename, &original_filesize, &encoded_filesize);
                    
                    if (parsed == 4) {  // New format with encoded size
                        int target_sock = get_client_socket(target);

                        if (target_sock != -1) {
                            clients[i].is_sending_file = 1;
                            clients[i].file_remaining = encoded_filesize;  
                            clients[i].target_socket = target_sock;

                            // Forward header with both sizes
                            char header[BUFFER_SIZE];
                            snprintf(header, sizeof(header),
                                    "FILE %s %s %d %d\n",
                                    clients[i].username, filename, original_filesize, encoded_filesize);

                            send(target_sock, header, strlen(header), 0);
                            printf("[%s] [FILE] %s sending file '%s' (%d bytes) to %s\n", get_timestamp(), clients[i].username, filename, original_filesize, target);
                            send(sd, "File transfer started...\n", 25, 0);
                        } else {
                            printf("[%s] [FILE_ERR] %s tried to send file to offline user: %s\n", get_timestamp(), clients[i].username, target);
                            send(sd, "User not online\n", 16, 0);
                        }
                    } else {
                        send(sd, "Usage: /file <user> <filename> <size>\n", 41, 0);
                    }
                }


                else {
                    char msg[512];
                    snprintf(msg, sizeof(msg), "'%.200s' not recognized. Type /help for commands.\n", buffer);
                    send(sd, msg, strlen(msg), 0);
                }                
            }
        }
    }

    close(server_socket);
    return 0;
}