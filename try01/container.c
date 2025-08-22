#define _GNU_SOURCE
#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <sys/mount.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <unistd.h>
#include <fcntl.h>

// Стандартная функция для обработки ошибок
#define errExit(msg) do { perror(msg); exit(EXIT_FAILURE); } while (0)

// Размер стека для дочернего процесса
static char child_stack[1024 * 1024]; // 1 MB

// Функция, которая будет выполняться внутри контейнера
static int child_func(void *arg) { 
    char **argv = arg;
    // 1. Смена hostname (требует CAP_SYS_ADMIN)
    sethostname("container_first", 12);
    // 2. Монтируем /proc внутри контейнера для корректной работы ps, top
    mkdir("/proc", 0555); 
    if (mount("proc", "/proc", "proc", 0, NULL) == -1) errExit("mount proc");
    // 3. Меняем корневую директорию
    chroot("./debian-fs"); // Путь к нашей rootfs 
    chdir("/");
    // 4. Монтируем другие важные файловые системы (опционально) 
    // mount("sysfs", "/sys", "sysfs", 0, NULL); 
    // mount("tmpfs", "/dev", "tmpfs", 0, NULL); 
    // 5. Запускаем команду (например, /bin/bash)

    execv(argv[0], argv); 
    errExit("execv"); // Если execv вернул управление, значит произошла ошибка
}

int main(int argc, char *argv[]) { 
    pid_t child_pid;
    // Аргументы для команды внутри контейнера
    char *container_args[] = { 
	    "/bin/bash", 
	    NULL
    };
    // Флаги для клонирования: новые namespaces для PID, UTS, IPC, Mount, Network
    int flags = CLONE_NEWPID | CLONE_NEWUTS | CLONE_NEWIPC | CLONE_NEWNS | CLONE_NEWNET;
    // Создаём новый процесс в новых namespaces
    child_pid = clone(child_func, child_stack + sizeof(child_stack), // Указатель на вершину стека
			flags | SIGCHLD, // Флаги + сигнал завершения
			container_args); // Аргументы для child_func

    if (child_pid == -1) errExit("clone");
    // Ожидаем завершения дочернего процесса
    waitpid(child_pid, NULL, 0); return 0;
}
