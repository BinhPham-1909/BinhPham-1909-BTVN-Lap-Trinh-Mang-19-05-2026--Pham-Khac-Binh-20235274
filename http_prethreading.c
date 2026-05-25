#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <arpa/inet.h>
#include <pthread.h> 

#define PORT 8080
#define NUM_WORKERS 4 


int listener;
pthread_mutex_t accept_mutex = PTHREAD_MUTEX_INITIALIZER;


void *worker_thread(void *arg) {
    int worker_id = *(int *)arg;
    free(arg);

    printf("[Worker %d] (TID: %lu) da san sang vao vi tri.\n", worker_id, pthread_self());

    while (1) {
        
        pthread_mutex_lock(&accept_mutex);
        int client = accept(listener, NULL, NULL);
        pthread_mutex_unlock(&accept_mutex); 

        if (client == -1) continue;

        printf("[Worker %d] New client connected: %d\n", worker_id, client);

        
        char buf[1024];
        int ret = recv(client, buf, sizeof(buf) - 1, 0); 
        
        if (ret > 0) {
            buf[ret] = 0;
            puts(buf); 
            char *msg = "HTTP/1.1 200 OK\r\nContent-Type: text/html\r\n\r\n"
                        "<html><body><h1>Xin chao cac ban (Tu Prethreading Server)</h1></body></html>";
            send(client, msg, strlen(msg), 0);
        }
        close(client);
    }
    return NULL;
}


int main() {
    // Khởi tạo socket lắng nghe
    listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listener == -1) {
        perror("Loi tao socket");
        return 1;
    }

    int opt = 1;
    setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in addr = {0};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(PORT);

    if (bind(listener, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("Loi bind");
        return 1;
    }
    
    if (listen(listener, 10) < 0) {
        perror("Loi listen");
        return 1;
    }

    printf("Prethreading HTTP Server dang lang nghe o cong %d...\n", PORT);
    printf("Tao san %d worker threads (Thread Pool) de phuc vu.\n\n", NUM_WORKERS);

    pthread_t threads[NUM_WORKERS];
    for (int i = 0; i < NUM_WORKERS; i++) {
        
        int *id = malloc(sizeof(int));
        *id = i + 1;
        
        if (pthread_create(&threads[i], NULL, worker_thread, id) != 0) {
            perror("Loi tao luong worker");
        }
    }

    for (int i = 0; i < NUM_WORKERS; i++) {
        pthread_join(threads[i], NULL);
    }

    close(listener);
    return 0;
}