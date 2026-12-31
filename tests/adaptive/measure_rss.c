#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>
#include <stdio.h>
int main(int argc,char **argv){
 if(argc<2)return 2;
 pid_t p=fork();
 if(p<0)return 2;
 if(!p){execv(argv[1],argv+1);_exit(127);}
 int status;struct rusage r;
 if(wait4(p,&status,0,&r)<0)return 2;
 #ifdef __APPLE__
 fprintf(stderr,"%ld\n",r.ru_maxrss/1024);
#else
 fprintf(stderr,"%ld\n",r.ru_maxrss);
#endif
 return WIFEXITED(status)?WEXITSTATUS(status):128+WTERMSIG(status);
}
