#define _GNU_SOURCE
#define BASE_MEMORY_ALLOCATION 1024*64
#define NAME_SIZE 64

#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include "../include/container.h"
#include <signal.h>
#include <time.h>
#include <libgen.h>
#include <sys/stat.h>

int main(int argc, char **argv) {
    if (argc < 2) {
        printf("Error: Not enough arguments\n");
        return 1;
    }
    srand(time(NULL));
    int memoryLimit;
    if (argv[2] != NULL) {
        // The user passes the memory limit as MB
        memoryLimit = atoi(argv[2]) * 1024 * 1024;
        argv[2] = NULL;
    } else {
        memoryLimit = BASE_MEMORY_ALLOCATION * 1024;
    }


    ContInit* container = malloc(sizeof(ContInit));
    container->path = ROOTFS_PATH; 
    container->args = argv + 1;
    container->contID = malloc(NAME_SIZE);
    container->memoryLimit = memoryLimit;
    pipe(container->pipefd);

    char* temp_cmd = strdup(argv[1]); 
    char* name = basename(temp_cmd);
    
    snprintf(container->contID, NAME_SIZE, "%s-%06X", name, rand() % 0x1000000);
    
    free(temp_cmd);
    
    char* memoryStart = malloc(BASE_MEMORY_ALLOCATION);
    if (memoryStart == NULL) {
        printf("Error: Memory allocation failed\n");
        close(container->pipefd[1]);
        free(container->contID);
        free(container);
        return 2;
    }
    char* memoryEnd = memoryStart + BASE_MEMORY_ALLOCATION;

    pid_t process_id = clone(run_container, memoryEnd, CLONE_NEWPID | SIGCHLD | CLONE_NEWNS, container);

    close(container->pipefd[0]);
    mkdir("/sys/fs/cgroup/cdocker", 0755);


    FILE *f = fopen("/sys/fs/cgroup/cdocker/cgroup.procs", "w");
    if (f == NULL) {
        printf("Error: Couldn't open a cgroup.procs file\n");
        close(container->pipefd[1]);
        free(memoryStart);
        free(container->contID);
        free(container);
        return 4;
    }
    fprintf(f, "%d\n", process_id);
    fclose(f);

    FILE *m = fopen("/sys/fs/cgroup/cdocker/memory.max", "w");
    if (m == NULL) {
        printf("Error: Couldn't open a memory.max file\n");
        close(container->pipefd[1]);
        free(memoryStart);
        free(container->contID);
        free(container);
        return 5;
    }
    fprintf(m, "%d\n", container->memoryLimit);
    fclose(m);
    close(container->pipefd[1]);
    waitpid(process_id, NULL, 0);
    
    free(memoryStart);
    free(container->contID);
    free(container);
    return 0;
}
