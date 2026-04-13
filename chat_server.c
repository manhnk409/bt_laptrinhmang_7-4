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
    char id[50];
    char name[50];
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
                strcpy(buf, "Nhập theo định dạng: <client_id>: <client_name>\n");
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
                        char *token = strtok(buf, ": ");
                        // Lọc client_id và client_name
                        if (token != NULL){
                            strncpy(clients[i].id, token, sizeof(clients[i].id));
                            token = strtok(NULL, ": ");
                            if (token != NULL){
                                strncpy(clients[i].name, token, sizeof(clients[i].name));
                                clients[i].state = STATE_WAIT_MSG;
                                char *welcome = "Welcome to the chat server!\n";
                                send(clients[i].sockfd, welcome, strlen(welcome), 0);
                            }
                            else{
                                char *error = "Invalid format. Please use: <client_id>: <client_name>\n";
                                send(clients[i].sockfd, error, strlen(error), 0);
                            }
                        }
                        else{
                            char *error = "Invalid format. Please use: <client_id>: <client_name>\n";
                            send(clients[i].sockfd, error, strlen(error), 0);
                        }
                    }
                    else if (len == 0){
                        // Client đã ngắt kết nối
                        close(clients[i].sockfd);
                        clients[i] = clients[--numClients]; // Xóa client khỏi danh sách
                    }
                }
                // Xử lý dữ liệu từ client ở trạng thái chờ tin nhắn 
                else if (clients[i].state == STATE_WAIT_MSG){
                    memset(buf, 0, sizeof(buf));
                    int len = recv(clients[i].sockfd, buf, sizeof(buf)-1, 0);
                    if (len > 0){
                        buf[len] = '\0';
                        // Phát tin nhắn đến tất cả client khác
                        for (int j = 0; j < numClients; j++){
                            if (j != i && clients[j].state == STATE_WAIT_MSG){
                                char message[512];
                                snprintf(message, sizeof(message), "%s: %s", clients[i].id, buf);
                                send(clients[j].sockfd, message, strlen(message), 0);
                            }
                        }
                    }
                }
            }
        }
    }
}