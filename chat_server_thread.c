#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <arpa/inet.h>
#include <pthread.h> 
#include <time.h>

#define MAX_CLIENTS 64


typedef struct {
    int fd;
    int is_logged_in;
    char id[32];
    char name[64];
} ClientInfo;


ClientInfo clients[MAX_CLIENTS];
pthread_mutex_t clients_mutex = PTHREAD_MUTEX_INITIALIZER;


void get_current_time(char *time_str) {
    time_t rawtime;
    struct tm *info;
    time(&rawtime);
    info = localtime(&rawtime);
    strftime(time_str, 80, "%Y/%m/%d %I:%M:%S%p", info);
}


void *client_handler(void *arg) {
    
    int index = *(int *)arg;
    free(arg); 
    
    pthread_detach(pthread_self()); 
    
    int my_fd = clients[index].fd;
    char buf[1024];
    
    char *prompt = "Vui long nhap theo cu phap: client_id: client_name (Ten viet lien)\n";
    send(my_fd, prompt, strlen(prompt), 0);
    
    while (1) {
        int n_recv = recv(my_fd, buf, sizeof(buf) - 1, 0);
        
        if (n_recv <= 0) {
            break; 
        }
        
        buf[n_recv] = '\0';
        buf[strcspn(buf, "\r\n")] = 0; 
        if (strlen(buf) == 0) continue;
        
        
        if (clients[index].is_logged_in == 0) {
            char temp_id[32], temp_name[64];
            
            
            if (sscanf(buf, "%31[^:]: %63s", temp_id, temp_name) == 2) {
                pthread_mutex_lock(&clients_mutex);
                strcpy(clients[index].id, temp_id);
                strcpy(clients[index].name, temp_name);
                clients[index].is_logged_in = 1;
                pthread_mutex_unlock(&clients_mutex);
                
                char *ok_msg = "Dang nhap thanh cong! Ban co the bat dau chat.\n";
                send(my_fd, ok_msg, strlen(ok_msg), 0);
                printf("Client %d dang nhap voi ID: %s, Ten: %s\n", my_fd, temp_id, temp_name);
            } else {
                char *err_msg = "Sai cu phap. Vui long nhap lai: client_id: client_name\n";
                send(my_fd, err_msg, strlen(err_msg), 0);
            }
        } 
        
        else {
            char time_str[80];
            get_current_time(time_str);
            
            char send_buf[2048];
           
            snprintf(send_buf, sizeof(send_buf), "%s %s: %s\n", time_str, clients[index].id, buf);
            
            
            pthread_mutex_lock(&clients_mutex);
            for (int i = 0; i < MAX_CLIENTS; i++) {
                if (clients[i].fd != 0 && clients[i].fd != my_fd && clients[i].is_logged_in == 1) {
                    send(clients[i].fd, send_buf, strlen(send_buf), 0);
                }
            }
            pthread_mutex_unlock(&clients_mutex); // Mở khóa
        }
    }
    
    
    printf("Client %d da ngat ket noi.\n", my_fd);
    close(my_fd);
    
    
    pthread_mutex_lock(&clients_mutex);
    clients[index].fd = 0;
    clients[index].is_logged_in = 0;
    pthread_mutex_unlock(&clients_mutex);
    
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

    
    for (int i = 0; i < MAX_CLIENTS; i++) {
        clients[i].fd = 0;
    }

    printf("Chat Server (Multithreads) dang lang nghe o cong %d...\n", port);

    while (1) {
        int new_client = accept(listener, NULL, NULL);
        if (new_client != -1) {
            
            
            pthread_mutex_lock(&clients_mutex);
            int free_index = -1;
            for (int i = 0; i < MAX_CLIENTS; i++) {
                if (clients[i].fd == 0) {
                    clients[i].fd = new_client;
                    clients[i].is_logged_in = 0;
                    free_index = i;
                    break;
                }
            }
            pthread_mutex_unlock(&clients_mutex);

            if (free_index != -1) {
                printf("Co client moi ket noi (Socket: %d).\n", new_client);
                
                int *idx_ptr = malloc(sizeof(int));
                *idx_ptr = free_index;
                
                pthread_t thread_id;
                if (pthread_create(&thread_id, NULL, client_handler, (void *)idx_ptr) != 0) {
                    perror("Loi tao luong");
                    free(idx_ptr);
                    close(new_client);
                    
                    pthread_mutex_lock(&clients_mutex);
                    clients[free_index].fd = 0;
                    pthread_mutex_unlock(&clients_mutex);
                }
            } else {
                char *full_msg = "Server dang qua tai!\n";
                send(new_client, full_msg, strlen(full_msg), 0);
                close(new_client);
            }
        }
    }

    close(listener);
    return 0;
}