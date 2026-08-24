#define _GNU_SOURCE
#define BASE_MEMORY_ALLOCATION 1024*64
#define NAME_SIZE 64
#define MAX_CONTAINERS 32
#define BUFFER_SIZE 256
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include "../include/container.h"
#include <signal.h>
#include <time.h>
#include <sys/stat.h>
#include <sys/socket.h>
#include <sys/un.h>
volatile sig_atomic_t keep_running = 1;

void sig_handler(int sig) {
    keep_running = 0;
}

int main(int argc, char **argv) {

    struct sigaction sa;
    sa.sa_handler = sig_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART;
    sigaction(SIGINT, &sa, NULL);


    const char* socket_path = "/tmp/cdocker.sock";
    int server_socket = socket(AF_UNIX, SOCK_DGRAM, 0);
    char buffer[BUFFER_SIZE];

    struct sockaddr_un server_addr;
    server_addr.sun_family = AF_UNIX;
    strncpy(server_addr.sun_path, socket_path, sizeof(server_addr.sun_path) - 1);
    if (server_socket < 0) {
        printf("Error: Couldn't create a socket\n");
        return -1;
    }
    unlink(socket_path);
    if (bind(server_socket, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
        printf("Error: Couldn't bind the socket\n");
        return -1;
    }



    FILE* f;
    if (argc < 2) {
        f = fopen("config.txt", "r");
    }else {
        f = fopen(argv[1], "r");
    }
    if (f==NULL) {return -1;}

    char *line = malloc(1024);
    ContState* orchestrator = malloc(sizeof(ContState) * MAX_CONTAINERS);
    int contCount = 0;
    while (fgets(line, 1024, f)) {
        if (contCount >= MAX_CONTAINERS) {
            printf("Warning: Maximum number of containers reached, ignoring the rest of the config file\n");
            break;
        }
        char* temp = strtok(line," \n");
        if (temp == NULL) continue;

        ContInit* container = malloc(sizeof(ContInit));
        container->contID = strdup(temp);
        temp = strtok(NULL, " \n");
        if (temp == NULL) {
            free(container->contID);
            free(container);
            continue;
        }
        container->memoryLimit = strtol(temp, NULL, 10);

        temp = strtok(NULL, " \n");
        if (temp == NULL) {
            free(container->contID);
            free(container);
            continue;
        }
        container->cpuQuota = strtol(temp, NULL, 10);

        temp = strtok(NULL, " \n");
        if (temp == NULL) {
            free(container->contID);
            free(container);
            continue;
        }
        container->cpuPeriod = strtol(temp, NULL, 10);

        temp = strtok(NULL, " \n");
        if (temp == NULL) {
            free(container->contID);
            free(container);
            continue;
        }
        container->path = strdup(temp);

        temp = strtok(NULL, " \n");

        container->args = malloc(sizeof(char*) * 10);
        int i = 1;
        container->args[0] = strdup(container->path);
        while (temp != NULL) {
            if (i >= 9) {
                break;
            }
            container->args[i] = strdup(temp);
            i++;
            temp = strtok(NULL," \n");
        }
        container->args[i] = NULL;

        pid_t pid = launch_container(container);


        orchestrator[contCount].pid = pid;
        orchestrator[contCount].contID =  container->contID;
        orchestrator[contCount].config = container;
        orchestrator[contCount].restart_count = 0;
        if (pid > 0 ) {
            orchestrator[contCount].status = CONT_RUNNING;
            orchestrator[contCount].last_started_at = time(NULL);
            orchestrator[contCount].next_restart_at = 0;
        }else {
            orchestrator[contCount].status = CONT_STOPPED;
            orchestrator[contCount].restart_count++;
            int penalty_seconds = 1 << orchestrator[contCount].restart_count;
            orchestrator[contCount].next_restart_at = time(NULL) + penalty_seconds;
        }

        contCount++;
    }
    free(line);
    fclose(f);

    pid_t dead_pid;
    int penalty_seconds = 0;


    while (keep_running) {

        int msg = recvfrom(server_socket, buffer, BUFFER_SIZE, MSG_DONTWAIT, NULL, NULL);

        if (msg>0) {
            buffer[msg] = '\0';
            int valid_signal = strncmp(buffer, "STOP ", 5);
            if (valid_signal == 0) {
                char* cont_id = buffer + 5;
                cont_id[strcspn(cont_id, "\n")] = '\0';
                for (int i = 0; i< contCount; i++) {
                    if (strcmp(orchestrator[i].contID, cont_id) == 0) {
                        if (orchestrator[i].status == CONT_RUNNING) {
                            kill(orchestrator[i].pid, SIGKILL);
                            orchestrator[i].status = CONT_TERMINATED;
                        }else if (orchestrator[i].status == CONT_STOPPED) {
                            orchestrator[i].status = CONT_TERMINATED;
                        }
                    }
                }
            }
        }
        while ((dead_pid = waitpid(-1, NULL, WNOHANG)) > 0) {
            for (int i = 0; i < contCount; i++) {
                if (orchestrator[i].pid == dead_pid) {
                    if (orchestrator[i].status == CONT_TERMINATED) {
                        teardown_container(orchestrator[i].contID);
                    }else {
                        teardown_container(orchestrator[i].contID);
                        orchestrator[i].status = CONT_STOPPED;
                        long up_time = time(NULL) - orchestrator[i].last_started_at;
                        if (up_time > 60) {
                            orchestrator[i].restart_count = 0;
                        }else {
                            orchestrator[i].restart_count++;
                            penalty_seconds = 1 << orchestrator[i].restart_count;
                            orchestrator[i].next_restart_at = time(NULL) + penalty_seconds;
                            penalty_seconds = 0;

                        }
                    }
                }
            }
        }
        for (int i = 0; i < contCount; i++) {
            if (orchestrator[i].status != CONT_TERMINATED) {
                if (orchestrator[i].status == CONT_STOPPED) {
                    if (time(NULL) >= orchestrator[i].next_restart_at) {
                        pid_t new_pid = launch_container(orchestrator[i].config);
                        if (new_pid > 0){
                            orchestrator[i].status = CONT_RUNNING;
                            orchestrator[i].pid = new_pid;
                            orchestrator[i].last_started_at = time(NULL);
                        }else {

                            orchestrator[i].restart_count++;
                            penalty_seconds = 1 << orchestrator[i].restart_count;
                            orchestrator[i].next_restart_at = time(NULL) + penalty_seconds;
                            penalty_seconds = 0;
                        }

                    }
                }
            }
        }

        usleep(500000);
    }

    for (int i = 0; i < contCount; i++) {
        if (orchestrator[i].status == CONT_RUNNING) {
            kill(orchestrator[i].pid, SIGKILL);
            waitpid(orchestrator[i].pid, NULL, 0);
            teardown_container(orchestrator[i].contID);
        }
        free(orchestrator[i].contID);
        free(orchestrator[i].config->path);
        for (int j = 0; orchestrator[i].config->args[j] != NULL; j++) {
            free(orchestrator[i].config->args[j]);
        }free(orchestrator[i].config->args);
        free(orchestrator[i].config);
    }
    free(orchestrator);
    unlink(socket_path);
    close(server_socket);
}