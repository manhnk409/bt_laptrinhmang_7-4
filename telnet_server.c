#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <unistd.h>
#include <errno.h>
#include <sys/ioctl.h>
#include <fcntl.h>
#include <sys/select.h>

#define STATE_WAIT_ID 0
#define STATE_WAIT_MSG 1

typedef struct{
    int sockfd;
    int state;
    char username[50];
    char password[50];
}Cli;

int main(){
    int listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    unsigned long ul = 1;
    ioctl(listener, FIONBIO, &ul);

    struct sockaddr_in addr = {0};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(8080);
    bind(listener, (struct sockaddr *)&addr, sizeof(addr));
    listen(listener, 5);
    printf("Server listening on port 8080...\n");

    Cli clients[128];
    int numClients = 0;
    char buf[256];
    struct timeval timeout;
    fd_set fdread;

    while(1){
        FD_ZERO(&fdread);
        FD_SET(listener, &fdread);
        int maxdp = listener+1;
        for (int i = 0; i < numClients; i++){
            FD_SET(clients[i].sockfd, &fdread);
            if (clients[i].sockfd >= maxdp){
                maxdp = clients[i].sockfd + 1;
            }
        }

        // Nhận yêu cầu từ client mới
        
        timeout.tv_sec = 5;
        timeout.tv_usec = 0;
        int ret = select(maxdp+1, &fdread, NULL, NULL, &timeout);
        if (ret < 0){
            continue; // Timeout, tiếp tục vòng lặp
        }

        if (FD_ISSET(listener, &fdread)){
            int client = accept(listener, NULL, NULL);
            if (client != -1){
                FD_SET(client, &fdread);
                ioctl(client, FIONBIO, &ul);
                clients[numClients].sockfd = client;
                clients[numClients++].state = STATE_WAIT_ID;
                strcpy(buf, "Nhập theo định dạng: <username>: <password>\n");
                send(client, buf, strlen(buf), 0);
            }
        }
        
        for (int i = 0; i < numClients; i++){
            if (FD_ISSET(clients[i].sockfd, &fdread)){
                // Xử lý dữ liệu từ client ở trạng thái chờ duyệt
                if (clients[i].state == STATE_WAIT_ID){
                    memset(buf, 0, sizeof(buf));
                    int len = recv(clients[i].sockfd, buf, sizeof(buf)-1, 0);
                    if (len > 0){
                        buf[len] = '\0';
                        char *token = strtok(buf, " \r\n");
                        // Lọc tai khoan và mat khau
                        if (token != NULL){
                            strncpy(clients[i].username, token, sizeof(clients[i].username));
                            token = strtok(NULL, " \r\n");
                            if (token != NULL){
                                strncpy(clients[i].password, token, sizeof(clients[i].password));
                                // Kiem tra tai khoan va mat khau co nam trong file accounts.txt hay khong
                                FILE *f = fopen("/mnt/c/Users/AD/accounts.txt", "r");
                                if (f == NULL){
                                    perror("Failed to open accounts.txt");
                                    continue;
                                }

                                clients[i].username[strcspn(clients[i].username, "\r\n")] = 0;
                                clients[i].password[strcspn(clients[i].password, "\r\n")] = 0;

                                clients[i].username[strcspn(clients[i].username, "\n")] = 0;
                                clients[i].password[strcspn(clients[i].password, "\n")] = 0;

                                char line[100];
                                int authenticated = 0;
                                while (fgets(line, sizeof(line), f)){
                                    char file_username[50], file_password[50];
                                    sscanf(line, "%s %s", file_username, file_password);
                                    
                                    // printf("Comparing: %s with %s\n", clients[i].username, file_username);
                                    // printf("Comparing: %s with %s\n", clients[i].password, file_password);
                                    // printf("%d ", (int)strcmp(clients[i].username, file_username));
                                    // printf("%d ", (int)strcmp(clients[i].password, file_password));
                                    // printf("\n");
                                    
                                    if (strcmp(clients[i].username, file_username) == 0 && strcmp(clients[i].password, file_password) == 0){
                                        authenticated = 1;
                                        break;
                                    }
                                }
                                fclose(f);
                                if (authenticated){
                                    clients[i].state = STATE_WAIT_MSG;
                                    char *welcome = "Welcome to the telnet server!\n";
                                    send(clients[i].sockfd, welcome, strlen(welcome), 0);
                                }
                                else{
                                    char *error = "Authentication failed. Disconnecting...\n";
                                    send(clients[i].sockfd, error, strlen(error), 0);
                                    close(clients[i].sockfd);
                                    clients[i] = clients[--numClients]; // Xóa client khỏi danh sách
                                    i--;
                                }
                            }
                            else{
                                char *error = "Invalid format. Please use: <username>: <password>\n";
                                send(clients[i].sockfd, error, strlen(error), 0);
                            }
                        }
                        else{
                            char *error = "Invalid format. Please use: <username>: <password>\n";
                            send(clients[i].sockfd, error, strlen(error), 0);
                        }
                    }
                    else if (len == 0){
                        // Client đã ngắt kết nối
                        close(clients[i].sockfd);
                        clients[i] = clients[--numClients]; // Xóa client khỏi danh sách
                    }
                }

                // Xử lý lệnh từ client ở trạng thái chờ tin nhắn 
                else if (clients[i].state == STATE_WAIT_MSG){
                    memset(buf, 0, sizeof(buf));
                    int len = recv(clients[i].sockfd, buf, sizeof(buf)-1, 0);
                    if (len > 0){
                        // Thực thi lệnh nhận được từ client và in ra file output.txt
                        buf[len] = '\0';
                        buf[strcspn(buf, "\r\n")] = 0; // Loại bỏ ký tự newline
                        char command[512];
                        snprintf(command, sizeof(command), "%s > output.txt 2>&1", buf);
                        system(command);
                        // Đọc nội dung file output.txt và gửi lại cho client
                        FILE *f = fopen("output.txt", "r");
                        if (f == NULL){
                            perror("Failed to open output.txt");
                            continue;
                        }
                        char output[1024];
                        while (fgets(output, sizeof(output), f)){
                            send(clients[i].sockfd, output, strlen(output), 0);
                        }
                    }
                }
            }
        }
    }
}