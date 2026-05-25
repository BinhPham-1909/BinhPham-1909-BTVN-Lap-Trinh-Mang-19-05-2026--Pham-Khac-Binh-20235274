#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <arpa/inet.h>
#include <pthread.h>
#include <poll.h>


struct Pair {
    int client1;
    int client2;
};


void *pair_chat_handler(void *arg) {
    
    struct Pair *p = (struct Pair *)arg;
    int c1 = p->client1;
    int c2 = p->client2;
    free(p); 

    
    pthread_detach(pthread_self());

    
    char *success_msg = "=> Ghep cap thanh cong! Ban co the bat dau chat.\n";
    send(c1, success_msg, strlen(success_msg), 0);
    send(c2, success_msg, strlen(success_msg), 0);

    
    struct pollfd fds[2];
    fds[0].fd = c1; fds[0].events = POLLIN;
    fds[1].fd = c2; fds[1].events = POLLIN;

    char buf[2048];

    while (1) {
        int ret = poll(fds, 2, -1);
        if (ret < 0) break;

        
        if (fds[0].revents & POLLIN) {
            int n_recv = recv(c1, buf, sizeof(buf) - 1, 0);
            if (n_recv <= 0) {
               
                printf("Client %d da thoat. Ngat ket noi Client %d.\n", c1, c2);
                char *bye = "=> Doi tac da roi phong. Ngat ket noi!\n";
                send(c2, bye, strlen(bye), 0); // Báo cho Client 2 biết
                break; 
            }
            buf[n_recv] = '\0';
            
            
            char forward_msg[2100];
            snprintf(forward_msg, sizeof(forward_msg), "[Doi tac]: %s", buf);
            send(c2, forward_msg, strlen(forward_msg), 0);
        }

        
        if (fds[1].revents & POLLIN) {
            int n_recv = recv(c2, buf, sizeof(buf) - 1, 0);
            if (n_recv <= 0) {
               
                printf("Client %d da thoat. Ngat ket noi Client %d.\n", c2, c1);
                char *bye = "=> Doi tac da roi phong. Ngat ket noi!\n";
                send(c1, bye, strlen(bye), 0); // Báo cho Client 1 biết
                break; 
            }
            buf[n_recv] = '\0';
            
            
            char forward_msg[2100];
            snprintf(forward_msg, sizeof(forward_msg), "[Doi tac]: %s", buf);
            send(c1, forward_msg, strlen(forward_msg), 0);
        }
    }

    
    close(c1);
    close(c2);
    return NULL;
}


int main(int argc, char *argv[]) {
    if (argc != 2) {
        printf("Sai cu phap! Su dung: %s <port>\n", argv[0]);
        return 1;
    }

    int port = atoi(argv[1]);
    int listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listener == -1) return 1;

    int opt = 1;
    setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in addr = {0};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(port);

    if (bind(listener, (struct sockaddr *)&addr, sizeof(addr)) < 0) return 1;
    if (listen(listener, 10) < 0) return 1;

    printf("Pair Chat Server (Multithreads) dang lang nghe o cong %d...\n", port);

    
    while (1) {
        
        int c1 = accept(listener, NULL, NULL);
        if (c1 == -1) continue;
        
        printf("Khach 1 (Socket %d) da vao hang doi. Cho nguoi thu 2...\n", c1);
        char *wait_msg = "=> Ban da vao hang doi. Dang cho ghep cap...\n";
        send(c1, wait_msg, strlen(wait_msg), 0);

       
        int c2 = accept(listener, NULL, NULL);
        if (c2 == -1) {
            close(c1); 
            continue;
        }
        
        printf("Khach 2 (Socket %d) da vao. Ghep cap (%d - %d) thanh cong!\n", c2, c1, c2);


        struct Pair *p = malloc(sizeof(struct Pair));
        p->client1 = c1;
        p->client2 = c2;

        
        pthread_t tid;
        if (pthread_create(&tid, NULL, pair_chat_handler, p) != 0) {
            perror("Loi tao luong");
            free(p);
            close(c1);
            close(c2);
        }
    }

    close(listener);
    return 0;
}