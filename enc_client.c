#include <stdio.h>
#include <sys/socket.h>
#include <netdb.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char* argv[]) {

    char* file_name = argv[1];
    char* OTP_file = argv[2];
    char* port_str = argv[3];


    // Create socket for conecting to enc_server
	int socket_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (socket_fd < 0) {
        printf("Failed to create socket!\n");
        return 2;
    }

    // Get server address info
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
        printf("getaddrinfo failed: %s\n");
        return 2;
    }

    // Coniinually try to connect to server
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
        printf("Failed to connect to server!\n");
        return 2;
    }

    // Read in file data
    FILE* fp = fopen(file_name, "r");
    if (!fp) {
        printf("Failed to open %s\n", file_name);
        return 1;
    }
    // 2048 byte messsage plus $$ and null terminator buffer for sending file data
    // (2051 chars total)
    char message_to_send[2051] = {0};
    fgets(message_to_send, sizeof(message_to_send), fp);
    size_t len = strlen(message_to_send);
    message_to_send[len-1] = '&'; // Separator between message and key
    fclose(fp);

     // Read in OTP data
    FILE* OTPfp = fopen(OTP_file, "r");
    if (!OTPfp) {
        printf("Failed to open %s\n", OTP_file);
        return 1;
    }
    char OTP[1025] = {0};
    fgets(OTP, sizeof(OTP), OTPfp);
    fclose(OTPfp);

    // Append key to message
    strcat(message_to_send, OTP);
    strcat(message_to_send, "$$"); // Append $$ to indicate end of message


  
    // Send file data to server
    int total_bytes_sent = 0;
    int bytes_to_send = strlen(message_to_send);
    int bytes_sent = bytes_to_send;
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
            printf("Failed to send data to server!\n");
            return 2;
        }
    }

    // Receive encrypted message from server
    char message_received[2051] = {0};
    int total_bytes_received = 0;
    int max_bytes_remaining = sizeof(message_received);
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
            printf("The writer closed their socket and didn't send and data!\n");
            return 1;
        } else {
            printf("Failed to recieve data from server!\n");
            return 2;
        }
    }

    len = strlen(message_received);
    message_received[len -2] = '\0'; // Remove trailing $$
    message_received[len -1] = '\0';
    printf("Recieved message from server\n Ciphertext:%s\n", message_received);

    close(socket_fd);
    freeaddrinfo(server_addr_info);
    return 0;
}
