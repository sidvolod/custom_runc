<div align="center">

# Custom Linux Container Engine

A C-based command-line tool and background daemon that provisions isolated environments using raw Linux kernel primitives. Built to practice low-level systems programming, OS-level virtualization, and inter-process communication in C without relying on high-level runtimes like containerd or Docker.

</div>

---

## Quickstart

Clone the repository and compile the project using CMake:

    git clone https://github.com/sidvolod/custom_runc.git
    cd your-repo-name
    mkdir build && cd build
    cmake ..
    make -j$(nproc)

Ensure you have downloaded an Alpine Mini Root Filesystem and extracted it into a `rootfs` directory at the root of the project.

### Run the Daemon (Server)
Start the background daemon as root and pass it your container configuration file. This process will parse the config, provision the cgroups, and continuously monitor the lifecycles of the isolated processes:

    sudo ./cdockerd config.txt

### Manage Containers (CLI)
From a separate terminal, use the client tool to send IPC commands to the daemon. For example, to gracefully terminate a container and wipe its cgroup hierarchy:

    sudo ./cdocker STOP cont1

---

## System Architecture

The project is broken down into modular components to separate client requests, orchestration, and kernel-level execution:

* **Daemon (`cdockerd.c`):** The persistent background server. It sets up the UNIX domain sockets for listening to client commands and manages the master list of active containers.
* **Launcher (`launcher.c`):** Interacts directly with the Linux kernel to provision the cgroups hierarchy, dynamically delegating resource controllers before spawning the child processes.
* **Container Engine (`container.c`):** Handles the actual OS-level isolation. It executes the system calls required to swap mount namespaces, detach the host filesystem, and execute the target binary.
* **CLI Client (`cdocker.c`):** A lightweight command-line tool that constructs and fires datagram payloads to the daemon's socket to trigger asynchronous teardowns.

---

## The Kernel Mechanics

The engine bypasses high-level abstractions to execute standard OS virtualization primitives directly:

* **Process & Mount Namespaces (`clone`):** The core model defaults to strict isolation using `CLONE_NEWPID` and `CLONE_NEWNS`. The containerized processes run in entirely separate process trees and cannot see or interact with host system resources.
* **Root Filesystem Swapping (`pivot_root`):** Secures the filesystem boundaries. The engine bind-mounts a lightweight Alpine Linux distribution, dynamically generates an old-root drop zone, and executes `SYS_pivot_root` to permanently trap the process inside the new filesystem, followed by an aggressive `umount2` of the host.
* **Resource Limits (Cgroups v2):** Quantifies and restricts physical hardware usage. The engine dynamically provisions cgroup subtrees and explicitly disables swap accounting (`memory.swap.max=0`), forcing the kernel's OOM (Out-Of-Memory) killer to enforce strict, true physical RAM limits (`memory.max`).
* **Inter-Process Communication (UNIX Sockets):** Facilitates real-time orchestration without shared memory. The CLI and Daemon communicate over a customized datagram socket protocol to asynchronously tear down running containers and wipe their cgroup footprints.
* **Exponential Backoff Spawner:** Evaluates process health in real-time. The daemon acts as a watchdog, detecting unexpected child terminations (e.g., via the kernel OOM-killer) and dynamically reviving the isolated processes to ensure high availability of the defined workloads.