

#include <stdio.h>
#include <unistd.h>

void teardown_container(char* contID) {

    char path[256] = "/sys/fs/cgroup/cdocker";
    char fullpath[512];
    snprintf(fullpath, sizeof(fullpath), "%s/%s", path, contID);

    rmdir(fullpath);
}
