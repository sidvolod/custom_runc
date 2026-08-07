//
// Created by Volodymyr on 15/06/2026.
//

#ifndef CDOCKER_CONTAINER_H
#define CDOCKER_CONTAINER_H
#define CACHE_LINE_SIZE 64

int run_container(void *args);

typedef struct {
    char* path;
    char** args;
    char* contID;
    int memoryLimit;
    int pipefd[2];
} ContInit;

typedef enum {
    CONT_STOPPED = 0,
    CONT_RUNNING = 1,
    CONT_FAILED = 2
} ContStatus;

typedef struct __attribute__((aligned(CACHE_LINE_SIZE))) {
    pid_t pid;
    int status;
    int restart_count;
    int pipefd;
    char contID[64];
} ContState;
#endif //CDOCKER_CONTAINER_H

