#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>
#include <sys/mount.h>
#include <sys/syscall.h>
#include <sys/stat.h>
#include <errno.h>
#include "../include/container.h"

#ifndef ROOTFS_PATH
#define ROOTFS_PATH "../rootfs"
#endif

int run_container(void *args) {
    ContInit *parsed_args = (ContInit *)args;
    close(parsed_args->pipefd[1]);

    char* new_root = ROOTFS_PATH;


    int mount_res = mount(NULL, "/", NULL, MS_PRIVATE | MS_REC, NULL);
    int mount2_res = mount(new_root, new_root, NULL, MS_BIND | MS_REC, NULL);

    if (mount_res == -1 || mount2_res == -1) {
        perror("mounts have failed");
        exit(1);
    }


    char put_old[512];
    snprintf(put_old, sizeof(put_old), "%s/old_root", new_root);

 
    if (mkdir(put_old, 0777) == -1 && errno != EEXIST) {
        perror("Failed to create old_root directory");
        exit(1);
    }

    int result = syscall(SYS_pivot_root, new_root, put_old);
    if (result == -1) {
        perror("pivot_root failed");
        exit(1);
    }

    chdir("/");

    
    if (umount2("/old_root", MNT_DETACH) == -1) {
        perror("umount2 failed");
        exit(1);
    }

    if (mount("proc", "/proc", "proc", 0, NULL) == -1) {
        perror("proc mount failed");
        exit(1);
    }

    char dummy;
    read(parsed_args->pipefd[0], &dummy, 1);
    close(parsed_args->pipefd[0]);

    execvp(parsed_args->args[0], parsed_args->args);
    perror("execvp failed to find the program");

    return -1;
}
