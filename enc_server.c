#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <stdlib.h>
#include <signal.h>
#include <sys/wait.h>

// Function to encode the message using the one-time pad key
// modulo 27 from assignment description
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

// Function to validate that the message and key contain only valid characters
void check_message(char message[], char key[]) {
    size_t msg_len = strlen(message);
    size_t key_len = strlen(key);
    if (key_len < msg_len) {
        fprintf(stderr, "Error: Key is too short\n");
        exit(1);
    }
    for (size_t i = 0; i < msg_len; i++) {
        char m_char = message[i];
        char k_char = key[i];
        if (!((m_char >= 'A' && m_char <= 'Z') || m_char == ' ')) {
            fprintf(stderr, "Error: Message contains invalid characters\n");
            exit(1);
        }
        if (!((k_char >= 'A' && k_char <= 'Z') || k_char == ' ')) {
            fprintf(stderr, "Error: Key contains invalid characters\n");
            exit(1);
        }
    }
}

// Function to clean up child processes
// From assignment 3, smallsh.c and also assignment description file
void child_cleanup(pid_t child_pids[], int* count) {
    int status;
    for (int i = 0; i < *count; i++) {
        pid_t result = waitpid(child_pids[i], &status, WNOHANG);
        if (result > 0) {
            // Child has terminated
            child_pids[i] = child_pids[*count - 1]; // Replace with last PID
            (*count)--; // Decrease count
            i--; // Check this index again
        }
    }
}

int main(int argc, char* argv[]) {

    // From assignment 3, smallsh.c
    signal(SIGCHLD, SIG_IGN); // Prevent zombie processes
    int listening_port = atoi(argv[1]);

	// Create socket
    // From Network Client Lecture Notes
    int listen_socket_fd = socket(AF_INET, SOCK_STREAM, 0);

    // Bind socket to port to start listening for connections from clients
    // From Network Client Lecture Notes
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

    // Start listening on socket for client connections
    // From Network Client Lecture Notes
    int listen_result = listen(listen_socket_fd, 20);
    if (listen_result == -1) {
        fprintf(stderr, "Failed to listen on port %d\n", listening_port);
        return 1;   
    }

    // Array to keep track of child PIDs (max 5 concurrent connections)
    pid_t child_pid[5] = {0};
    int child_pid_count = 0;

    // Accept a connection and fork to a new process to handle it
    while (1) {

        // Clean up any finished child processes
        child_cleanup(child_pid, &child_pid_count);
        // Prevent child process overflow
        while (child_pid_count >= 5) {
            child_cleanup(child_pid, &child_pid_count);
            usleep(500000); // Sleep for 0.5 seconds
        }

        // Accept connection from client
        // From Network Client Lecture Notes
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
            // Fork a new process to handle the connection
            // Mostly from assignment 3, smallsh.c
            pid_t pid = fork();
            if (pid == -1) {
                fprintf(stderr, "Failed to fork process\n");
                close(connection_socket_fd);
                continue;   
            } 
            else if (pid == 0) {
                // Child process to handle encryption

                // Verify server identity
                // From assignment description file
                char check_client = 'e';
                recv(connection_socket_fd, &check_client, 1, 0);
                char check_server = 'e';
                send(connection_socket_fd, &check_server, 1, 0);
                if (check_client != 'e') {
                    fprintf(stderr, "Rejected connection from incompatible client\n");
                    close(connection_socket_fd);
                    exit(2);
                }

                // Receive message from client for encryption
                // From Network Client Lecture Notes
                char message_received[2051] = {0};
                int total_bytes_received = 0;
                int max_bytes_remaining = sizeof(message_received);
                // Continue receiving until $$ is found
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

                // First, remove trailing $$ to make valid string
                size_t len = strlen(message_received);
                message_received[len -2] = '\0';
                message_received[len -1] = '\0';
                
                // Tokenize the message to extract key
                // From assignment 1 movies
                char* message_to_encrypt = strdup(strtok(message_received, "&"));
                char* OTP = strdup(strtok(NULL, "\0"));

                // Validate message and key
                check_message(message_to_encrypt, OTP);

                // Encrypt the message
                char ciphertext[1026] = {0};
                encode_message(message_to_encrypt, OTP, ciphertext);

                // Send back the encrypted message
                strcat(ciphertext, "$$"); // Append $$ to indicate end of message
                int total_bytes_sent = 0;
                int bytes_to_send = strlen(ciphertext);
                int bytes_sent = bytes_to_send;

                // Continually send until all bytes are sent 
                // From Network Client Lecture Notes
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

                // Clean up and fork cleaning
                // From assignment 3, smallsh.c
                child_pid[child_pid_count] = getpid(); // Store child PID
                child_pid_count++;
                free(message_to_encrypt);
                free(OTP);
                // Close childs connection socket and exit
                close(connection_socket_fd);
                exit(0);
            } 
            else {
                // Parent process
                // Close connection socket in parent for space to accept new connections
                close(connection_socket_fd);
                continue; // Go back to accept new connections
            }
        }
    }




}
