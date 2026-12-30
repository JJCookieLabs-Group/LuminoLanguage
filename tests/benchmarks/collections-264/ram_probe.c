/* Minimal Linux launch wrapper: wait4 RSS is not inflated by Python's
   inherited pre-exec address space. The child's stdout remains untouched. */
#include <errno.h>
#include <stdio.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>
int main(int argc,char **argv){
    if(argc<2)return 125;
    pid_t pid=fork();if(pid<0)return 125;
    if(pid==0){execv(argv[1],argv+1);_exit(127);}
    int status=0;struct rusage usage;
    while(wait4(pid,&status,0,&usage)<0){if(errno!=EINTR)return 125;}
    fprintf(stderr,"\nRAM_PEAK_KIB=%ld\n",usage.ru_maxrss);
    if(WIFEXITED(status))return WEXITSTATUS(status);
    return WIFSIGNALED(status)?128+WTERMSIG(status):125;
}
