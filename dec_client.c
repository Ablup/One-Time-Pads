#include <stdio.h>
#include <sys/socket.h>
#include <netdb.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>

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

int main(int argc, char* argv[]) {

    char* file_name = argv[1];
    char* OTP_file = argv[2];
    char* port_str = argv[3];


    // Creates socket for conecting to enc_server
    // From Network Clent Lecture Notes
	int socket_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (socket_fd < 0) {
        fprintf(stderr, "Failed to create socket\n");
        return 2;
    }

    // Initialize server address struct and get address info
    // From Network Client Lecture Notes
    struct addrinfo* server_addr_info = NULL;
    struct addrinfo hints = {0};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;    
    hints.ai_protocol = 0;
    int info_result = getaddrinfo(
        "localhost", 
        port_str, 
        &hints, 
        &server_addr_info
    );
    if (info_result != 0) {
        fprintf(stderr, "Failed to get server address info: %s\n", gai_strerror(info_result));
        return 2;
    }

    // Coniinually try to connect to server
    // From Network Client Lecture Notes
    int connect_result = -1;
    struct addrinfo* itr = server_addr_info;
    while (itr != NULL && connect_result == -1) {
        connect_result = connect(
            socket_fd, 
            itr->ai_addr, 
            itr->ai_addrlen
        );
        itr = itr->ai_next;
    }

    if (connect_result == -1) {
        fprintf(stderr, "Failed to connect to server on port %s\n", port_str);
        close(socket_fd);
        freeaddrinfo(server_addr_info);
        return 2;
    }

    // Verify server identity
    // From assignment description file
    char check_client = 'd';
    send(socket_fd, &check_client, 1, 0);
    
    char check_server;
    recv(socket_fd, &check_server, 1, 0);
    if (check_server != 'd') {
        fprintf(stderr, "Connected to incompatible server\n");
        close(socket_fd);
        freeaddrinfo(server_addr_info);
        return 2;
    }

    // Read in file data, from Assignment 1 movies
    FILE* fp = fopen(file_name, "r");
    if (!fp) {
        fprintf(stderr, "Failed to open %s\n", file_name);
        return 1;
    }

    // 2048 byte messsage plus $$ and null terminator buffer for sending file data
    // (2051 chars total)
    char message_to_send[2051] = {0};
    fgets(message_to_send, sizeof(message_to_send), fp);
    fclose(fp);

     // Read in OTP data, from Assignment 1 movies
    FILE* OTPfp = fopen(OTP_file, "r");
    if (!OTPfp) {
        fprintf(stderr, "Failed to open %s\n", OTP_file);
        return 1;
    }
    char OTP[1025] = {0};
    fgets(OTP, sizeof(OTP), OTPfp);
    size_t len = strlen(message_to_send);
    message_to_send[len -1] = '\0'; // Remove trailing newline
    fclose(OTPfp);

    // Validate message and key (simple error checking)
    check_message(message_to_send, OTP);

    // Append key to message and $$ terminator
    strcat(message_to_send, "&"); // Separator between message and key
    strcat(message_to_send, OTP);
    strcat(message_to_send, "$$"); // Append $$ to indicate end of message


  
    // Send file data to server for encryption
    // From Network Client Lecture Notes
    int total_bytes_sent = 0;
    int bytes_to_send = strlen(message_to_send);
    int bytes_sent = bytes_to_send;
    // Continually send until all bytes are sent
    while (total_bytes_sent < bytes_to_send) {
        int n_bytes_sent = send(
            socket_fd, 
            message_to_send + total_bytes_sent, 
            bytes_sent,
            0
        );
        if (n_bytes_sent != -1) {
            total_bytes_sent += n_bytes_sent;
            bytes_sent -= n_bytes_sent;
        } else {
            fprintf(stderr, "Failed to send data to server\n");
            return 2;
        }
    }

    // Receive encrypted message from server
    // From Network Client Lecture Notes
    char message_received[2051] = {0};
    int total_bytes_received = 0;
    int max_bytes_remaining = sizeof(message_received);
    // Continue receiving until $$ is found
    while (strstr(message_received, "$$") == NULL) {
        int n_bytes_received = recv(
            socket_fd, 
            message_received + total_bytes_received, 
            max_bytes_remaining,
            0
        );
        if (n_bytes_received > 0) {
            total_bytes_received += n_bytes_received;
            max_bytes_remaining -= n_bytes_received;
        } else if (n_bytes_received == 0) {
            fprintf(stderr, "The server closed their socket and didn't send any data\n");
            return 1;
        } else {
            fprintf(stderr, "Failed to receive data from server\n");
            return 2;
        }
    }

    len = strlen(message_received);
    message_received[len -2] = '\0'; // Remove trailing $$
    message_received[len -1] = '\0';
    printf("%s\n", message_received);

    // Clean up and close socket
    // From Network Client Lecture Notes
    close(socket_fd);
    freeaddrinfo(server_addr_info);
    return 0;
}

