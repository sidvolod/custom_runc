

#include <stdio.h>
#include <unistd.h>

void teardown_container(char* contID) {

    char path[256] = "/sys/fs/cgroup/cdocker";
    sprintf(path, "%s/%s", path, contID);

    rmdir(path);
}
