#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <sys/select.h>

int main(int argc, char *argv[]) {
    if (argc != 3) return 1;

    int client = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    struct sockaddr_in addr = {0};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(atoi(argv[2]));
    addr.sin_addr.s_addr = inet_addr(argv[1]);

    // BƯỚC 1: Kết nối trước khi set Non-blocking
    if (connect(client, (struct sockaddr*)&addr, sizeof(addr)) < 0) {
        perror("Connect failed");
        return 1;
    }
    printf("Da ket noi den Server. Nhap tin nhan:\n");

    fd_set master_fds;
    char buffer[1024];

    while (1) {
        FD_ZERO(&master_fds);
        FD_SET(STDIN_FILENO, &master_fds); // Theo dõi bàn phím
        FD_SET(client, &master_fds);       // Theo dõi socket

        // Đợi một trong hai bên có dữ liệu
        select(client + 1, &master_fds, NULL, NULL, NULL);

        // TRƯỜNG HỢP 1: Có tin nhắn từ Server
        if (FD_ISSET(client, &master_fds)) {
            memset(buf, 0, sizeof(buf));
            int len = recv(client, buffer, sizeof(buffer) - 1, 0);
            if (len <= 0) {
                printf("\nServer da ngat ket noi.\n");
                break;
            }
            buffer[len] = '\0';
            printf("\r%s", buffer); // \r để ghi đè lên dòng đang gõ nếu cần
            fflush(stdout);
        }

        // TRƯỜNG HỢP 2: Gõ bàn phím
        if (FD_ISSET(STDIN_FILENO, &master_fds)) {
            if (fgets(buffer, sizeof(buffer), stdin)) {
                if (strncmp(buffer, "exit", 4) == 0) break;
                send(client, buffer, strlen(buffer), 0);
            }
        }
    }

    close(client);
    return 0;
}