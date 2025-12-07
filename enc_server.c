#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <stdlib.h>
#include <signal.h>

void encode_message(char messege[], char key[], char encrypted_message[]) {
    for (int i = 0; messege[i] != '\0'; i++) {
        char m_char = messege[i];
        char k_char = key[i];
        char e_char;

        if (m_char == ' ') {
            m_char = 91; // Treat space as character after 'Z'
        }
        if (k_char == ' ') {
            k_char = 91; // Treat space as character after 'Z'
        }

        int m_val = m_char - 65; // A=0, B=1, ..., Z=25, space=26
        int k_val = k_char - 65; // A=0, B=1, ..., Z=25, space=26

        int e_val = (m_val + k_val) % 27; // Modulo 27 for wrap-around
        e_char = e_val + 65; // Convert back to char

        if (e_char == 91) {
            e_char = ' '; // Convert back to space
        }

        encrypted_message[i] = e_char;
    }
}

int main(int argc, char* argv[]) {

    signal(SIGCHLD, SIG_IGN); // Prevent zombie processes
    int listening_port = atoi(argv[1]);

	// Create socket
    int listen_socket_fd = socket(AF_INET, SOCK_STREAM, 0);

    struct sockaddr_in bind_addr;
    bind_addr.sin_family = AF_INET;
    bind_addr.sin_port = htons(listening_port);
    bind_addr.sin_addr.s_addr = INADDR_ANY;
    int bind_result = bind(
        listen_socket_fd, 
        (struct sockaddr*) &bind_addr, 
        sizeof(bind_addr)
    );
    if (bind_result == -1) {
        fprintf(stderr, "Failed to bind to port %d\n", listening_port);
        return 1;
    }

    // Start listening on socket
    int listen_result = listen(listen_socket_fd, 5);
    if (listen_result == -1) {
        fprintf(stderr, "Failed to listen on port %d\n", listening_port);
        return 1;   
    }

    // Array to keep track of child PIDs
    pid_t child_pid[5] = {0};
    int child_pid_count = 0;

    // Accept a connection and fork to a new process to handle it
    while (1) {
        struct sockaddr_in client_addr;
        socklen_t client_addr_size = sizeof(client_addr);
        int connection_socket_fd = accept(
            listen_socket_fd, 
            (struct sockaddr*) &client_addr, 
            &client_addr_size
        );
        if (connection_socket_fd == -1) {
            fprintf(stderr, "Failed to accept connection\n");
            continue;
        } else {
            pid_t pid = fork();
            if (pid == -1) {
                fprintf(stderr, "Failed to fork process\n");
                close(connection_socket_fd);
                continue;   
            } 
            else if (pid == 0) {
                // Child process to handle the connection

                char message_received[2051] = {0};
                int total_bytes_received = 0;
                int max_bytes_remaining = sizeof(message_received);
                while (strstr(message_received, "$$") == NULL) {
                    int n_bytes_received = recv(
                        connection_socket_fd, 
                        message_received + total_bytes_received, 
                        max_bytes_remaining,
                        0
                    );
                    if (n_bytes_received > 0) {
                        total_bytes_received += n_bytes_received;
                        max_bytes_remaining -= n_bytes_received;
                    } else if (n_bytes_received == 0) {
                        fprintf(stderr, "The client closed their socket and didn't send any data!\n");
                        return 1;
                    } else {
                        fprintf(stderr, "Failed to receive data from client!\n");
                        return 1;
                    }
                }

                // Process received message

                // First, remove trailing $$
                size_t len = strlen(message_received);
                message_received[len -2] = '\0';
                message_received[len -1] = '\0';
                printf("Received message from client:\n%s\n", message_received);
                
                // Tokenize the message to extract key
                char* message_to_encrypt = strdup(strtok(message_received, "&"));
                char* OTP = strdup(strtok(NULL, "\0"));

                // Encrypt the message
                char ciphertext[1025] = {0};
                encode_message(message_to_encrypt, OTP, ciphertext);

                // Send back the encrypted message
                strcat(ciphertext, "$$"); // Append $$ to indicate end of message
                int total_bytes_sent = 0;
                int bytes_to_send = strlen(ciphertext);
                int bytes_sent = bytes_to_send;
                while (total_bytes_sent < bytes_to_send) {
                    int n_bytes_sent = send(
                        connection_socket_fd, 
                        ciphertext + total_bytes_sent, 
                        bytes_sent,
                        0
                    );
                    if (n_bytes_sent != -1) {
                        total_bytes_sent += n_bytes_sent;
                        bytes_sent -= n_bytes_sent;
                    } else {
                        fprintf(stderr, "Failed to send data to client!\n");
                        return 1;
                    }
                }

                child_pid[child_pid_count] = getpid(); // Store child PID
                child_pid_count++;
                free(message_to_encrypt);
                free(OTP);
                close(connection_socket_fd);
                exit(0);
            } 
            else {
                // Parent process
                close(connection_socket_fd);
                continue; // Go back to accept new connections
            }
        }
    }




}
