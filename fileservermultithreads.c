#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <arpa/inet.h>
#include <signal.h>
#include <dirent.h> 


#define SHARE_DIR "./shared_files" 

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

    printf("File Server (Multiprocess) dang lang nghe o cong %d...\n", port);
    printf("Thu muc chia se: %s\n", SHARE_DIR);

    
    signal(SIGCHLD, SIG_IGN);

    while (1) {
        int client_sock = accept(listener, NULL, NULL);
        if (client_sock == -1) continue;

        printf("Co client ket noi. Phuc vu tren PID: %d\n", getpid());

        pid_t pid = fork();

        if (pid == 0) {
            
            close(listener); 

            
            DIR *d = opendir(SHARE_DIR);
            struct dirent *dir;
            int file_count = 0;
            char file_list[4096] = ""; 

            if (d) {
                while ((dir = readdir(d)) != NULL) {
                    
                    if (dir->d_type == DT_REG) {
                        file_count++;
                        strcat(file_list, dir->d_name);
                        strcat(file_list, "\r\n");
                    }
                }
                closedir(d);
            }

           
            if (file_count == 0) {
                char *err_msg = "ERROR No files to download\r\n";
                send(client_sock, err_msg, strlen(err_msg), 0);
                close(client_sock);
                exit(0);
            }

            
            char header[256];
            snprintf(header, sizeof(header), "OK %d\r\n", file_count);
            send(client_sock, header, strlen(header), 0);
            send(client_sock, file_list, strlen(file_list), 0);
            
            
            send(client_sock, "\r\n", 2, 0); 

            
            char buf[1024];
            while (1) {
                int n_recv = recv(client_sock, buf, sizeof(buf) - 1, 0);
                if (n_recv <= 0) break; 

                buf[n_recv] = '\0';
                buf[strcspn(buf, "\r\n")] = 0; 
                if (strlen(buf) == 0) continue;

                
                char filepath[1024];
                snprintf(filepath, sizeof(filepath), "%s/%s", SHARE_DIR, buf);

                FILE *f = fopen(filepath, "rb"); 
                
                if (f) {
                    
                    fseek(f, 0, SEEK_END);
                    long file_size = ftell(f);
                    fseek(f, 0, SEEK_SET); 
                    char size_header[128];
                    snprintf(size_header, sizeof(size_header), "OK %ld\r\n", file_size);
                    send(client_sock, size_header, strlen(size_header), 0);

                    
                    int bytes_read;
                    while ((bytes_read = fread(buf, 1, sizeof(buf), f)) > 0) {
                        send(client_sock, buf, bytes_read, 0);
                    }
                    
                    fclose(f);
                    
                    
                    printf("[PID: %d] Da gui thanh cong file '%s'. Ngat ket noi.\n", getpid(), filepath);
                    break; 
                } else {
                    
                    char *err = "=> ERROR: File khong ton tai. Vui long nhap lai ten file:\n";
                    send(client_sock, err, strlen(err), 0);
                }
            }

            close(client_sock);
            exit(0); 
        } else if (pid > 0) {
            close(client_sock);
        } else {
            perror("Loi tao tien trinh con");
        }
    }

    close(listener);
    return 0;
}