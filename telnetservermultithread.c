#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <arpa/inet.h>
#include <pthread.h>

int check_login(char *credentials) {
    FILE *f = fopen("database.txt", "r");
    if (!f) return 0;

    char line[256];
    int matched = 0;
    while (fgets(line, sizeof(line), f)) {
        line[strcspn(line, "\r\n")] = 0;
        if (strcmp(line, credentials) == 0) {
            matched = 1;
            break;
        }
    }
    fclose(f);
    return matched;
}

void *client_handler(void *arg) {
    
    int client_sock = *(int *)arg;
    free(arg); 

    
    pthread_detach(pthread_self()); 

    char buf[1024];
    char *prompt = "Vui long nhap tai khoan (user pass): ";
    send(client_sock, prompt, strlen(prompt), 0);

    
    int is_auth = 0;
    int n_recv = recv(client_sock, buf, sizeof(buf) - 1, 0);
    
    if (n_recv > 0) {
        buf[n_recv] = '\0';
        buf[strcspn(buf, "\r\n")] = 0;

        if (check_login(buf)) {
            is_auth = 1;
            char *ok_msg = "Dang nhap thanh cong! Moi nhap lenh:\n> ";
            send(client_sock, ok_msg, strlen(ok_msg), 0);
        } else {
            char *err_msg = "Loi dang nhap. Tai khoan khong ton tai. Ngat ket noi!\n";
            send(client_sock, err_msg, strlen(err_msg), 0);
            close(client_sock);
            return NULL; 
        }
    } else {
        close(client_sock);
        return NULL;
    }

    
    while (is_auth) {
        n_recv = recv(client_sock, buf, sizeof(buf) - 1, 0);
        if (n_recv <= 0) {
            printf("Client %d da ngat ket noi.\n", client_sock);
            break; 
        }

        buf[n_recv] = '\0';
        buf[strcspn(buf, "\r\n")] = 0; 
        
        if (strlen(buf) == 0) continue;

        char command[1200];
        char filename[64];
        
        
        snprintf(filename, sizeof(filename), "out_%d.txt", client_sock);
        
        
        snprintf(command, sizeof(command), "%s > %s 2>&1", buf, filename); 
        system(command);

       
        FILE *f = fopen(filename, "r");
        if (f) {
            char file_buf[2048];
            int bytes_read;
            while ((bytes_read = fread(file_buf, 1, sizeof(file_buf), f)) > 0) {
                send(client_sock, file_buf, bytes_read, 0);
            }
            fclose(f);
            
            
            remove(filename); 
        }
        
        char *prompt_again = "\n> ";
        send(client_sock, prompt_again, strlen(prompt_again), 0);
    }

    close(client_sock);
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

    printf("Telnet Server (Multithreads) dang lang nghe o cong %d...\n", port);

    while (1) {
        int client_sock = accept(listener, NULL, NULL);
        if (client_sock != -1) {
            printf("Co client moi ket noi: %d\n", client_sock);

            int *client_ptr = malloc(sizeof(int));
            *client_ptr = client_sock;
            pthread_t thread_id;
            if (pthread_create(&thread_id, NULL, client_handler, (void *)client_ptr) != 0) {
                perror("Khong the tao luong");
                free(client_ptr);
                close(client_sock);
            }
        }
    }

    close(listener);
    return 0;
    
}