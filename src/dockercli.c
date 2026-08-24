#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/un.h>



int main(int argc, char **argv) {
    if (argc != 3) {
        printf("Usage: ./cli STOP <container_id>\n");
        return -1;
    }
    const char* socket_path = "/tmp/cdocker.sock";
    int client_socket = socket(AF_UNIX, SOCK_DGRAM, 0);
    if (client_socket < 0) {
        printf("Error: Couldn't create a socket\n");
        return -1;
    }
    struct sockaddr_un client_addr;
    client_addr.sun_family = AF_UNIX;
    strncpy(client_addr.sun_path, socket_path, sizeof(client_addr.sun_path) - 1);

    char buffer[256];
    snprintf(buffer, sizeof(buffer),"%s %s", argv[1], argv[2]);
    sendto(client_socket, buffer, strlen(buffer), 0, (struct sockaddr *)&client_addr, sizeof(client_addr));

    close(client_socket);
    return 0;

}