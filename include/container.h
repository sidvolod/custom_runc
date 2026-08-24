//
// Created by Volodymyr on 15/06/2026.
//

#ifndef CDOCKER_CONTAINER_H
#define CDOCKER_CONTAINER_H
#define CACHE_LINE_SIZE 64

typedef struct {
    char* path;
    char** args;
    char* contID;
    long int memoryLimit;
    long int cpuQuota;
    long int cpuPeriod;
    int pipefd[2];
} ContInit;

typedef enum {
    CONT_STOPPED = 0,
    CONT_RUNNING = 1,
    CONT_TERMINATED = 2
} ContStatus;

typedef struct __attribute__((aligned(CACHE_LINE_SIZE))) {
    pid_t pid;
    ContStatus status;
    int restart_count;
    int pipefd;
    char* contID;
    ContInit* config;
    time_t last_started_at;
    time_t next_restart_at;
} ContState;


int run_container(void *args);
void teardown_container(char* contID);
pid_t launch_container (ContInit* container);

#endif //CDOCKER_CONTAINER_H

