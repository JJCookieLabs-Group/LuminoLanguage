import time
M = 2147483647
PHRASES = ("Lumino benchmark: alpha beta gamma delta 12345!",
           "Rust Python JavaScript C: runtime test 98765.")

def next_value(x): return (x*1664525+1013904223)%M

def mix(x,i):
    v=(x*37+i*101+17)%M
    return (v*3+1)%M if v%2==0 else (v*5+7)%M

def recurrence(seed, scale):
    x=seed; acc=0
    for i in range(200000*scale):
        x=next_value(x); acc=(acc+x)%M
    return acc

def branches(seed, scale):
    x=seed; acc=0
    for i in range(128*scale):
        for j in range(256):
            x=(x*33+i+j+1)%M
            if (x%3==0 and j%2==0) or (x%5==1 and i%7==2):
                acc=(acc+x)%M
            else:
                acc=(acc+x%997)%M
    return acc

def calls(seed,scale):
    x=seed; acc=0
    for i in range(100000*scale):
        x=mix(x,i); acc=(acc+x)%M
    return acc

def arrays(seed,scale):
    x=seed; acc=0; nums=[]
    for i in range(40000*scale):
        x=next_value(x); nums.append(x%100000)
    for i in range(1,len(nums)):
        acc=(acc+nums[i]*3+nums[i-1])%M
    return acc

def sorting(seed,scale):
    x=seed; acc=0; nums=[]
    for i in range(10000*scale):
        x=next_value(x); nums.append(x%100000)
    nums.sort()
    for i in range(len(nums)):
        acc=(acc+nums[i]*(i%101+1))%M
    return acc

def strings(seed,scale):
    x=seed; acc=0
    for i in range(2000*scale):
        x=next_value(x)
        phrase=PHRASES[x%2]
        for c in phrase:
            if c in "aeiouAEIOU": acc+=3
            elif c==' ': acc+=2
            else: acc+=1
    return acc

def sieve(seed,scale):
    n=16000*scale+seed%97
    a=[1]*n
    a[0]=a[1]=0
    p=2
    while p*p<n:
        if a[p]:
            for j in range(p*p,n,p): a[j]=0
        p+=1
    acc=0
    for i in range(n):
        if a[i]: acc=(acc+i)%M
    return acc

def matrix(seed,scale):
    n=20+seed%7
    x=seed; a=[];b=[]; acc=0
    for i in range(n*n):
        x=next_value(x); a.append(x%71)
        x=next_value(x); b.append(x%71)
    for r in range(scale):
        for i in range(n):
            for j in range(n):
                s=0
                for k in range(n): s+=a[i*n+k]*b[k*n+j]
                acc=(acc+s*(i+j+r+1))%M
    return acc

def gcd_work(seed,scale):
    x=seed;acc=0
    for i in range(5000*scale):
        x=next_value(x);a=x%100000+1
        x=next_value(x);b=x%100000+1
        while b:
            r=a%b;a=b;b=r
        acc=(acc+a*(i%13+1))%M
    return acc

def binary_search(seed,scale):
    x=seed; a=[]
    for i in range(3000*scale):
        x=next_value(x);a.append(x%20000)
    a.sort();acc=0
    for i in range(3500*scale):
        x=next_value(x); target=x%20000
        lo=0;hi=len(a)
        while lo<hi:
            mid=(lo+hi)//2
            if a[mid]<target:lo=mid+1
            else:hi=mid
        acc=(acc+lo*(i%17+1))%M
    return acc

def graph(seed,scale):
    n=1500*scale+seed%29
    dist=[0]*n
    start=seed%n
    dist[start]=1;q=[start];head=0;acc=0
    while head<len(q):
        u=q[head];head+=1
        acc=(acc+dist[u]*(u+1))%M
        for v in ((u+1)%n,(3*u+7)%n,(11*u+seed%97)%n):
            if dist[v]==0:
                dist[v]=dist[u]+1;q.append(v)
    return acc

def stack_work(seed,scale):
    x=seed;stack=[];acc=0
    for i in range(22000*scale):
        x=next_value(x)
        if x%3!=0 or not stack:stack.append(x%10000)
        else:acc=(acc+stack.pop()*(i%19+1))%M
    while stack:acc=(acc+stack.pop())%M
    return acc

TASKS=(recurrence,branches,calls,arrays,sorting,strings,sieve,matrix,gcd_work,binary_search,graph,stack_work)

if __name__=="__main__":
    seed,scale=map(int,[input(),input()])
    for func in TASKS:
        t=time.perf_counter_ns()
        value=func(seed,scale)
        print(f"{func.__name__}|{value}|{(time.perf_counter_ns()-t)/1e6:.9f}")
