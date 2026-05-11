#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/select.h>
#include <sys/stat.h>
#include "base64.h"

#define PORT 8080
#define BUFFER_SIZE 512

int main() {
    setvbuf(stdout, NULL, _IONBF, 0);

    char buffer[BUFFER_SIZE];

    // Step 1: Create socket
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) { perror("socket"); exit(1); }

    // Step 2: Server address
    struct sockaddr_in server_address;
    server_address.sin_family = AF_INET;
    server_address.sin_port = htons(PORT);
    server_address.sin_addr.s_addr = inet_addr("127.0.0.1");

    // Step 3: Connect
    if (connect(sock, (struct sockaddr*)&server_address, sizeof(server_address)) < 0) {
        perror("connect"); exit(1);
    }

    // Authentication
    printf("Enter username: ");
    fflush(stdout);
    fgets(buffer, sizeof(buffer), stdin);
    buffer[strcspn(buffer, "\n")] = 0;
    send(sock, buffer, strlen(buffer), 0);

    printf("Enter password: ");
    fflush(stdout);
    fgets(buffer, sizeof(buffer), stdin);
    buffer[strcspn(buffer, "\n")] = 0;
    send(sock, buffer, strlen(buffer), 0);

    int n = recv(sock, buffer, sizeof(buffer) - 1, 0);
    if (n <= 0) { printf("Server disconnected.\n"); close(sock); return 0; }
    buffer[n] = '\0';

    if (strcmp(buffer, "AUTH_FAIL") == 0) {
        printf("Authentication failed. Exiting.\n");
        close(sock);
        return 0;
    }
    printf("Authentication successful!\n");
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

        // User input
        if (FD_ISSET(STDIN_FILENO, &read_fds)) {
            
            memset(buffer, 0, sizeof(buffer));
            if (!fgets(buffer, sizeof(buffer), stdin)) break;
            buffer[strcspn(buffer, "\n")] = 0;

            //file sending
            if (strncmp(buffer, "/file", 5) == 0) {
                char target[50], filepath[200];

                if (sscanf(buffer, "/file %49s %199s", target, filepath) == 2) {

                    FILE *fp = fopen(filepath, "rb");
                    if (!fp) {
                        printf("File not found\n> ");
                        fflush(stdout);
                        continue;
                    }

                    // Get original file size
                    struct stat st;
                    stat(filepath, &st);
                    int original_filesize = st.st_size;

                    // Read entire file into memory
                    unsigned char *file_data = (unsigned char*)malloc(original_filesize);
                    if (!file_data) {
                        printf("Memory allocation failed\n> ");
                        fclose(fp);
                        fflush(stdout);
                        continue;
                    }

                    int bytes_read = fread(file_data, 1, original_filesize, fp);
                    fclose(fp);

                    if (bytes_read != original_filesize) {
                        printf("Error reading file\n> ");
                        free(file_data);
                        fflush(stdout);
                        continue;
                    }

                    // Extract filename
                    char *filename = strrchr(filepath, '/');
                    if (filename) filename++;
                    else filename = filepath;

                    // Base64 encode the file
                    size_t encoded_size = 0;
                    char *encoded_data = base64_encode(file_data, original_filesize, &encoded_size);
                    if (!encoded_data) {
                        printf("Base64 encoding failed\n> ");
                        free(file_data);
                        fflush(stdout);
                        continue;
                    }

                    // Send header with original size and encoded size
                    char header[BUFFER_SIZE];
                    snprintf(header, sizeof(header), "/file %s %s %d %d\n", target, filename, original_filesize, (int)encoded_size);

                    send(sock, header, strlen(header), 0);

                    // Send encoded file data in chunks
                    int chunk_size = BUFFER_SIZE - 1;
                    for (int i = 0; i < encoded_size; i += chunk_size) {
                        int to_send = (i + chunk_size < encoded_size) ? chunk_size : encoded_size - i;
                        send(sock, encoded_data + i, to_send, 0);
                    }

                    free(file_data);
                    free(encoded_data);

                    continue;
                } else {
                    printf("Usage: /file <user> <path>\n> ");
                    fflush(stdout);
                    continue;
                }
            }

            send(sock, buffer, strlen(buffer), 0);

            if (strcmp(buffer, "/exit") == 0)
                break;
        }

        // Incoming server messages
        if (FD_ISSET(sock, &read_fds)) {
            memset(buffer, 0, sizeof(buffer));
            n = recv(sock, buffer, sizeof(buffer) - 1, 0);
            if (n <= 0) {
                printf("Server disconnected.\n");
                break;
            }
            buffer[n] = '\0';

            //check if file
            if (strncmp(buffer, "FILE", 4) == 0) {
                char sender[50], filename[100];
                int original_filesize, encoded_filesize;

                if (sscanf(buffer, "FILE %49s %99s %d %d", sender, filename, &original_filesize, &encoded_filesize) == 4) {

                    // Find where the header ends
                    char *data_start = strchr(buffer, '\n');
                    int received = 0;
                    
                    // Allocate buffer for encoded data
                    char *encoded_buffer = (char*)malloc(encoded_filesize + 1);
                    if (!encoded_buffer) {
                        printf("Memory allocation failed\n");
                        continue;
                    }

                    // Extract any encoded data from first packet
                    if (data_start) {
                        data_start++;  // Move past the newline
                        int header_len = data_start - buffer;
                        int header_data_len = n - header_len;
                        
                        if (header_data_len > 0) {
                            memcpy(encoded_buffer, data_start, header_data_len);
                            received = header_data_len;
                        }
                    }

                    // Receive remaining encoded data
                    while (received < encoded_filesize) {
                        int bytes = recv(sock, encoded_buffer + received, encoded_filesize - received, 0);
                        if (bytes <= 0) break;
                        received += bytes;
                    }

                    // Base64 decode
                    size_t decoded_size = 0;
                    unsigned char *decoded_data = base64_decode(encoded_buffer, received, &decoded_size);
                    if (!decoded_data) {
                        printf("Base64 decoding failed\n");
                        free(encoded_buffer);
                        continue;
                    }

                    // Write decoded data to file
                    FILE *fp = fopen(filename, "wb");
                    if (!fp) {
                        printf("Error creating file\n");
                        free(encoded_buffer);
                        free(decoded_data);
                        continue;
                    }

                    fwrite(decoded_data, 1, decoded_size, fp);
                    fclose(fp);

                    printf("\r\033[K");
                    printf("Received file '%s' from %s (%zu bytes decoded)\n", filename, sender, decoded_size);
                    printf("> ");
                    fflush(stdout);

                    free(encoded_buffer);
                    free(decoded_data);
                }

                continue;
            }

            printf("\r\033[K"); // clearing the ">" before printing the server messages

            printf("%s", buffer);

            printf("> ");
            fflush(stdout);
        }
    }

    close(sock);
    return 0;
}