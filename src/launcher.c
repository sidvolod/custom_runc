#define _GNU_SOURCE
#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include "../include/container.h"
#include <signal.h>
#include <sys/stat.h>
#include "../include/container.h"
#define BASE_MEMORY_ALLOCATION 1024*64
#define NAME_SIZE 64

pid_t launch_container (ContInit* container) {
    if (container == NULL) {
        printf("Error: Configuration struct was not passed\n");
        return -1;
    }
    pipe(container->pipefd);
    char* memoryStart = malloc(BASE_MEMORY_ALLOCATION);
    if (memoryStart == NULL) {
        printf("Error: Memory allocation failed\n");
        close(container->pipefd[0]);
        close(container->pipefd[1]);
        return -1;
    }
    char* memoryEnd = memoryStart + BASE_MEMORY_ALLOCATION;

    pid_t process_id = clone(run_container, memoryEnd, CLONE_NEWPID | SIGCHLD | CLONE_NEWNS, container);

    if (process_id == -1) {
        printf("Error: Couldn't clone the process\n");
        close(container->pipefd[0]);
        close(container->pipefd[1]);
        return -1;

    }
    free(memoryStart);

    close(container->pipefd[0]);
    char path[256];
    char fdir[] = "/sys/fs/cgroup/cdocker";
    snprintf(path, sizeof(path), "%s/%s", fdir, container->contID);
    mkdir(path, 0755);

    char cgroup_path[512];
    snprintf(cgroup_path, sizeof(cgroup_path), "%s/cgroup.procs", path);
    FILE *f = fopen(cgroup_path, "w");
    if (f == NULL) {
        printf("Error: Couldn't open a cgroup.procs file\n");
        close(container->pipefd[0]);
        close(container->pipefd[1]);
        return -1;
    }
    fprintf(f, "%d\n", process_id);
    fclose(f);

    char memory_path[512];
    snprintf(memory_path,sizeof(memory_path), "%s/memory.max", path);
    FILE *m = fopen(memory_path, "w");
    
    char swap_path[512];
    snprintf(swap_path, sizeof(swap_path), "%s/memory.swap.max", path);
    FILE *s = fopen(swap_path, "w");
    if (s != NULL) {
        fprintf(s, "0\n");
        fclose(s);
    }
    if (m == NULL) {
        printf("Error: Couldn't open a memory.max file\n");
        close(container->pipefd[0]);
        close(container->pipefd[1]);
        return -1;
    }
    fprintf(m, "%ld\n", container->memoryLimit);
    fclose(m);
    close(container->pipefd[1]);


    return process_id;
}