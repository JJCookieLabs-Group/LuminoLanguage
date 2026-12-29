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

TASKS=(recurrence,branches,calls,arrays,sorting,strings)

if __name__=="__main__":
    seed,scale=map(int,[input(),input()])
    for func in TASKS:
        t=time.perf_counter_ns()
        value=func(seed,scale)
        print(f"{func.__name__}|{value}|{(time.perf_counter_ns()-t)/1e6:.9f}")
