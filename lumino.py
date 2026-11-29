"""Lumino 2.0 experimental interpreter. Python 3.10+, standard library only."""
import argparse
import ast
import math
import operator
import random
import re
import sys
import time
import datetime
from pathlib import Path

class LuminoError(Exception): pass
class Jump(Exception):
    def __init__(self, kind, target='', value=None):
        self.kind, self.target, self.value = kind, target, value

UNSET = object()
TOKEN = re.compile(r'(?P<space>\s+)|(?P<comment>\^[\s\S]*?\^)|(?P<module>//[A-Za-z_]\w*//)|(?P<ref>#[A-Za-z_]\w*#)|(?P<string>"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\')|(?P<number>\d+(?:\.\d+)?(?:[eE][+-]?\d+)?)|(?P<id>[A-Za-z_]\w*)|(?P<op>==|!=|<=|>=|\*\*|//|<<|>>|\+=|-=|\*=|/=|[+*/%<>=!&|~.,:;(){}\[\]-])')

def lex(source):
    out=[]; pos=0
    while pos<len(source):
        m=TOKEN.match(source,pos)
        line=source.count('\n',0,pos)+1; col=pos-source.rfind('\n',0,pos)
        if not m: raise LuminoError(f'{line}:{col}: unexpected character {source[pos]!r}')
        if m.lastgroup not in ('space','comment'): out.append((m.group(),line,col,m.lastgroup))
        pos=m.end()
    return out+[('<EOF>',source.count('\n')+1,1,'eof')]

def string_expression(token):
    quote=token[0]; raw=token[1:-1]
    parts=[]; start=0; i=0
    while i<len(raw):
        if raw[i]!='\\': i+=1; continue
        if not raw.startswith(r'\f{',i): i+=2; continue
        if i>start: parts.append(('lit',ast.literal_eval(quote+raw[start:i]+quote)))
        begin=i+3; j=begin; depth=1; inner_quote=None
        while j<len(raw):
            c=raw[j]
            if inner_quote:
                if c=='\\': j+=2; continue
                if c==inner_quote: inner_quote=None
            elif c in ('"',"'"): inner_quote=c
            elif c=='{': depth+=1
            elif c=='}':
                depth-=1
                if depth==0: break
            j+=1
        if depth: raise LuminoError('unterminated string interpolation')
        parser=Parser(raw[begin:j])
        if parser.peek()=='<EOF>': raise LuminoError('empty string interpolation')
        value=parser.expr()
        if parser.peek()!='<EOF>': parser.error('unexpected token in string interpolation')
        parts.append(value)
        i=j+1; start=i
    if not parts: return ('lit',ast.literal_eval(token))
    if start<len(raw): parts.append(('lit',ast.literal_eval(quote+raw[start:]+quote)))
    return ('format',parts)

class Parser:
    def __init__(self,source): self.tokens=lex(source); self.i=0
    def peek(self,n=0): return self.tokens[min(self.i+n,len(self.tokens)-1)][0]
    def error(self,msg):
        _,l,c,_=self.tokens[min(self.i,len(self.tokens)-1)]; raise LuminoError(f'{l}:{c}: {msg}')
    def take(self):
        t=self.tokens[self.i]; self.i+=1; return t
    def accept(self,s):
        if self.peek()==s: self.take(); return True
        return False
    def need(self,s):
        if not self.accept(s): self.error(f'expected {s!r}, got {self.peek()!r}')
    def ident(self):
        if self.tokens[self.i][3]!='id': self.error('expected identifier')
        return self.take()[0]
    def seq(self,end='<EOF>'):
        out=[]
        while self.peek()!=end:
            if self.peek()=='<EOF>': self.error(f'expected {end}')
            if self.accept(';'): continue
            line=self.tokens[self.i][1]; out.append((line,self.stmt()))
        if end!='<EOF>': self.need(end)
        return out
    def block(self): self.need(':'); self.need('{'); return self.seq('}')
    def types(self):
        self.need(':'); self.need('('); a=[self.ident()]
        while self.accept(','): a.append(self.ident())
        self.need(')'); return a
    def declaration(self):
        self.accept('var'); n=self.ident(); t=self.types(); v=self.expr() if self.accept('=') else None
        return ('decl',n,t,v)
    def target(self):
        self.need('<'); t=self.take(); self.need('>')
        if t[3]!='string': self.error('expected quoted target')
        return ast.literal_eval(t[0])
    def stmt(self):
        p=self.peek()
        if p=='addm':
            self.take(); m=self.take();
            if m[3]!='module': self.error('expected //module//')
            name=m[0][2:-2]; alias=name
            if self.accept('as'):
                a=self.take()
                if a[3]!='module': self.error('expected //alias//')
                alias=a[0][2:-2]
            return ('import',name,alias)
        if p=='var' or (self.tokens[self.i][3]=='id' and self.peek(1)==':' and self.peek(2)=='('): return self.declaration()
        if p in ('break','continue'):
            self.take(); target=self.target() if self.accept(':') else ''; return ('jump',p,target,None)
        if p=='pass': self.take(); return ('pass',)
        if p=='from' and self.peek(1)=='<':
            self.take(); t=self.target(); self.need('return'); return ('jump','return',t,None if self.peek() in ('}',';') else self.expr())
        if p=='if':
            self.take(); self.need('('); c=self.expr(); self.need(')'); branches=[(c,self.block())]
            while self.accept('else'):
                self.need('('); c=None
                if self.accept('if'): self.need('('); c=self.expr(); self.need(')')
                self.need(')'); branches.append((c,self.block()))
                if c is None: break
            return ('if',branches)
        if p=='while':
            self.take(); self.need('('); c=self.expr(); self.need(')'); return ('while',c,self.block())
        if p=='for':
            self.take(); self.need('('); self.accept('var'); n=self.ident(); t=self.types()
            if self.accept('in'):
                v=self.expr(); self.need(')'); return ('each',n,t,v,self.block())
            self.need('='); v=self.expr(); self.need(','); c=self.expr(); self.need(','); step=self.assignment(); self.need(')'); return ('for',('decl',n,t,v),c,step,self.block())
        if p=='try':
            self.take(); b=self.block(); handlers=[]; final=[]
            while self.accept('except'):
                self.need('('); typ=None if self.peek()==')' else self.ident(); self.need(')'); handlers.append((typ,self.block()))
            if self.accept('finally'): final=self.block()
            if not handlers and not final: self.error('try requires except or finally')
            return ('try',b,handlers,final)
        if self.peek(1)=='.' and self.peek(2) in ('defin','defclass'):
            module=self.ident(); self.need('.'); kind=self.ident(); self.need('('); self.need('name'); self.need(':'); self.need('(')
            typ=self.take()[0]; self.need(')'); self.accept('='); name=self.take()
            if name[3]!='string': self.error('expected function/class name string')
            name=ast.literal_eval(name[0]); params=[]; ret='void'
            if kind=='defin':
                self.need(','); self.need('[')
                if self.peek()!=']':
                    while True:
                        default=self.accept('default')
                        if default: self.need('(')
                        n=self.ident(); t=self.types() if self.peek()==':' else ['any']; v=None
                        if default: self.need('='); v=self.expr(); self.need(')')
                        params.append((n,t,v))
                        if not self.accept(','): break
                self.need(']'); self.need(','); self.need('return'); ret=self.types()[0]
            self.need(')'); return ('def',module,kind,name,params,ret,self.block())
        return self.assignment()
    def assignment(self):
        a=self.expr(); p=self.peek()
        if p in ('=','+=','-=','*=','/='): self.take(); return ('assign',a,p,self.expr())
        return ('expr',a)
    PREC={'OR':1,'AND':2,'==':4,'!=':4,'<':4,'>':4,'<=':4,'>=':4,'in':4,'NOT in':4,'|':5,'XOR':6,'&':7,'<<':8,'>>':8,'+':9,'-':9,'*':10,'/':10,'//':10,'%':10,'**':12}
    def expr(self,minp=0):
        p,l,c,k=self.take()
        if p in ('NOT','!','+','-','~'): a=('un',p,self.expr(3 if p in ('NOT','!') else 11))
        elif p=='(': a=self.expr(); self.need(')')
        elif p=='[': a=('list',self.args(']'))
        elif p=='{':
            pairs=[]
            if self.peek()!='}':
                while True:
                    key=self.expr(); self.need(':'); pairs.append((key,self.expr()))
                    if not self.accept(','): break
            self.need('}'); a=('dict',pairs)
        elif p=='from':
            r=self.take()
            if r[3]!='ref': self.error('expected #module#')
            self.need('use'); self.need('{'); a=('module',r[0][1:-1],self.expr()); self.need('}')
        elif k=='string': a=string_expression(p)
        elif k=='number': a=('lit',ast.literal_eval(p))
        elif p in ('TRUE','FALSE','VOID','NULL'): a=('lit',{'TRUE':True,'FALSE':False,'VOID':None,'NULL':None}[p])
        elif k=='id': a=('name',p)
        else: self.error(f'unexpected expression token {p!r}')
        while True:
            p=self.peek()
            if p=='.': self.take(); a=('attr',a,self.ident()); continue
            if p=='(': self.take(); a=('call',a,self.args(')')); continue
            if p=='[':
                self.take(); start=None if self.peek()==':' else self.expr()
                if self.accept(':'): end=None if self.peek()==']' else self.expr(); a=('slice',a,start,end)
                else: a=('index',a,start)
                self.need(']'); continue
            if p=='NOT' and self.peek(1)=='in': p='NOT in'
            prec=self.PREC.get(p,-1)
            if prec<minp: break
            self.take()
            if p=='NOT in': self.take()
            a=('bin',p,a,self.expr(prec if p=='**' else prec+1))
        return a
    def args(self,end):
        a=[]
        if self.peek()!=end:
            while True:
                a.append(self.expr())
                if not self.accept(',') or self.peek()==end: break
        self.need(end); return a

TYPES={'int':int,'float':float,'string':str,'str':str,'bool':bool,'lst':list,'list':list,'dct':dict,'void':type(None),'any':object}
OPS={'+' :operator.add,'-':operator.sub,'*':operator.mul,'/':operator.truediv,'//':operator.floordiv,'%':operator.mod,'**':operator.pow,'==':operator.eq,'!=':operator.ne,'<':operator.lt,'>':operator.gt,'<=':operator.le,'>=':operator.ge,'&':operator.and_,'|':operator.or_,'XOR':operator.xor,'<<':operator.lshift,'>>':operator.rshift,'in':lambda a,b:a in b,'NOT in':lambda a,b:a not in b}
class Scope:
    def __init__(self,parent=None): self.parent=parent; self.data={}; self.types={}
    def owner(self,n):
        if n in self.data: return self
        if self.parent: return self.parent.owner(n)
        raise LuminoError(f'undefined name {n}')
    def get(self,n):
        v=self.owner(n).data[n]
        if v is UNSET: raise LuminoError(f'uninitialized variable {n}')
        return v
    def put(self,n,v):
        s=self.owner(n); s.data[n]=check(v,s.types.get(n,'any'))
    def declare(self,n,t,v):
        if n in self.data: raise LuminoError(f'already declared: {n}')
        self.types[n]=t; self.data[n]=check(v,t)

def check(v,t):
    if t not in TYPES: raise LuminoError(f'unknown type {t}')
    if v is UNSET or t=='any': return v
    if t=='float' and type(v)==int: return float(v)
    if type(v) is not TYPES[t]: raise LuminoError(f'expected {t}, got {type(v).__name__}')
    return v

class Module:
    def __init__(self,name,funcs): self.name=name; self.funcs=funcs; self.ready=False
class Function:
    def __init__(self,name,params,ret,body,scope): self.name=name; self.params=params; self.ret=ret; self.body=body; self.scope=scope
class ClassDef:
    def __init__(self,scope): self.scope=scope

class Runtime:
    def __init__(self):
        self.root=Scope(); self.modules={}; self.line=1; self.native_loading=False
        self.root.data.update({'function':self.invoke,'class':self.class_access})
    def load(self,name):
        if name.startswith('_native_'):
            if not self.native_loading: raise LuminoError('private native module')
            return self.native(name[8:])
        if name in self.modules: return self.modules[name]
        folder=Path(getattr(sys, '_MEIPASS', Path(__file__).resolve().parent)) / 'modules'
        path=folder / (name+'.lmno')
        if not path.is_file(): raise LuminoError(f'module not implemented: {name}')
        scope=Scope(); previous=self.native_loading; self.native_loading=True
        try: self.run(Parser(path.read_text(encoding='utf-8-sig')).seq(),scope)
        finally: self.native_loading=previous
        m=Module(name,{k:v for k,v in scope.data.items() if not k.startswith('_')}); self.modules[name]=m; return m
    def native(self,name):
        if name=='lumlan': funcs={'cprint':lambda *a:print(*(self.display(v) for v in a),sep='',end='',flush=True),'function':self.invoke}
        elif name=='math': funcs={n:getattr(math,n) for n in dir(math) if not n.startswith('_')}
        elif name=='random': funcs={n:getattr(random,n) for n in ('random','randint','choice','choices','uniform','shuffle','sample','seed')}
        elif name=='time': funcs={'time':time.time,'wait':time.sleep,'sleep':time.sleep,'start':time.perf_counter,'end':lambda start:time.perf_counter()-start,'date':lambda:datetime.date.today().isoformat(),'datetime':lambda:datetime.datetime.now().isoformat()}
        else: raise LuminoError(f'module not implemented: {name}')
        m=Module(name,funcs); return m
    def display(self,v): return 'TRUE' if v is True else 'FALSE' if v is False else 'VOID' if v is None else str(v)
    def invoke(self,name,args): return self.call(self.root.get(name),args)
    def class_access(self,name,member):
        c=self.root.get(name)
        if not isinstance(c,ClassDef): raise LuminoError('not a class')
        return c.scope.get(member)
    def call(self,f,args):
        if isinstance(f,Function):
            if len(args)>len(f.params): raise LuminoError('too many arguments')
            s=Scope(f.scope)
            for i,(n,t,d) in enumerate(f.params):
                if i>=len(args) and d is None: raise LuminoError(f'missing argument {n}')
                s.declare(n,t[0],args[i] if i<len(args) else self.ev(d,s))
            v=None
            try: self.run(f.body,s)
            except Jump as j:
                if j.kind!='return' or j.target not in ('',f.name): raise
                v=j.value
            return check(v,f.ret)
        if callable(f): return f(*args)
        raise LuminoError('not callable')
    def attr(self,v,n):
        if isinstance(v,Module):
            if n=='init': return lambda:setattr(v,'ready',True)
            if not v.ready: raise LuminoError(f'module {v.name} not initialized')
            if n in v.funcs: return v.funcs[n]
        if n in ('int','str','string','float','bool'): return TYPES[n](v)
        if n=='type': return lambda:next((k for k,t in TYPES.items() if type(v)==t),'any')
        if n=='len': return lambda:len(v)
        if isinstance(v,list):
            if n=='insert': return lambda *a:v.append(a[0]) if len(a)==1 else v.insert(*a)
            if n=='del': return lambda i=-1:v.pop(i)
            if n=='clear': return v.clear
        if isinstance(v,dict):
            if n=='add': return lambda k,x:v.__setitem__(k,x)
            if n=='del': return v.pop
            if n=='clear': return v.clear
        if isinstance(v,str) and n in ('upper','lower','split','replace','strip'): return getattr(v,n)
        raise LuminoError(f'unknown member {n}')
    def ev(self,a,s):
        k,*x=a
        if k=='lit': return x[0]
        if k=='format': return ''.join(self.display(self.ev(v,s)) for v in x[0])
        if k=='name': return s.get(x[0])
        if k=='list': return [self.ev(v,s) for v in x[0]]
        if k=='dict': return {self.ev(k,s):self.ev(v,s) for k,v in x[0]}
        if k=='un': return {'NOT':operator.not_,'!':operator.not_,'+':operator.pos,'-':operator.neg,'~':operator.invert}[x[0]](self.ev(x[1],s))
        if k=='bin':
            op,l,r=x; v=self.ev(l,s)
            if op=='AND': return bool(v) and bool(self.ev(r,s))
            if op=='OR': return bool(v) or bool(self.ev(r,s))
            return OPS[op](v,self.ev(r,s))
        if k=='attr': return self.attr(self.ev(x[0],s),x[1])
        if k=='index': return self.ev(x[0],s)[self.ev(x[1],s)]
        if k=='slice': return self.ev(x[0],s)[slice(*(self.ev(v,s) if v is not None else None for v in x[1:]))]
        if k=='module':
            m=s.get(x[0]); e=x[1]
            if not isinstance(m,Module) or not m.ready: raise LuminoError('module not initialized')
            if e[0]=='name': return self.attr(m,e[1])
            if e[0]=='call' and e[1][0]=='name':
                n=e[1][1]; args=[self.ev(v,s) for v in e[2]]
                if n=='function': n,args=args
                return self.call(self.attr(m,n),args)
            raise LuminoError('invalid module expression')
        if k=='call':
            f,args=x
            if f[0]=='attr' and f[2] in ('cscan','cscann'):
                m=self.ev(f[1],s)
                if not isinstance(m,Module) or m.name!='lumlan' or not m.ready: raise LuminoError('lumlan not initialized')
                for a in args:
                    if a[0]!='name': raise LuminoError('cscan requires variable')
                    n=a[1]; t=s.owner(n).types.get(n,'any'); raw=input()
                    if t=='bool':
                        if raw.upper() not in ('TRUE','FALSE'): raise LuminoError('expected TRUE or FALSE')
                        v=raw.upper()=='TRUE'
                    elif t in ('int','float'): v=TYPES[t](raw)
                    else: v=raw
                    s.put(n,v)
                return None
            if f[0]=='attr' and f[2]=='del' and f[1][0]=='name' and not args:
                n=f[1][1]; owner=s.owner(n)
                if not isinstance(owner.data[n],(list,dict)):
                    del owner.data[n]; owner.types.pop(n,None); return None
            if f==('name','class') and len(args)==2:
                c=self.root.get(self.ev(args[0],s)); e=args[1]
                if not isinstance(c,ClassDef): raise LuminoError('not a class')
                if e[0]=='name': return c.scope.get(e[1])
                if e[0]=='call' and e[1]==('name','function'):
                    n,values=[self.ev(v,s) for v in e[2]]; return self.call(c.scope.get(n),values)
            return self.call(self.ev(f,s),[self.ev(v,s) for v in args])
        raise LuminoError(f'unsupported expression {k}')
    def assign(self,a,v,s):
        if a[0]=='name': s.put(a[1],v)
        elif a[0]=='index': self.ev(a[1],s)[self.ev(a[2],s)]=v
        else: raise LuminoError('invalid assignment target')
    def run(self,body,s=None):
        if s is None: s=self.root
        for line,st in body:
            self.line=line
            try: self.step(st,s)
            except (Jump,LuminoError): raise
            except Exception as e: raise LuminoError(f'line {self.line}: {type(e).__name__}: {e}') from e
    def loopbody(self,b,s):
        try: self.run(b,s)
        except Jump as j:
            if j.kind in ('break','continue') and j.target in ('','while','for'): return j.kind
            raise
    def step(self,st,s):
        k,*x=st
        if k=='import': s.declare(x[1],'any',self.load(x[0]))
        elif k=='decl':
            n,t,v=x; typ=next((z for z in t if z not in ('tmp','global')),'any'); scope=self.root if 'global' in t else s
            if v is None and all(z in ('tmp','global') for z in t) and n in scope.data: return
            scope.declare(n,typ,UNSET if v is None else self.ev(v,s))
        elif k=='expr': self.ev(x[0],s)
        elif k=='assign':
            a,op,b=x; v=self.ev(b,s); self.assign(a,v if op=='=' else OPS[op[0]](self.ev(a,s),v),s)
        elif k=='pass': pass
        elif k=='jump': raise Jump(x[0],x[1],self.ev(x[2],s) if x[2] is not None else None)
        elif k=='if':
            for c,b in x[0]:
                if c is None or self.ev(c,s): self.run(b,Scope(s)); break
        elif k=='while':
            c,b=x
            while self.ev(c,s):
                if self.loopbody(b,Scope(s))=='break': break
        elif k=='for':
            init,c,step,b=x; local=Scope(s); self.step(init,local)
            while self.ev(c,local):
                if self.loopbody(b,Scope(local))=='break': break
                self.step(step,local)
        elif k=='each':
            n,t,v,b=x
            for value in self.ev(v,s):
                local=Scope(s); local.declare(n,t[0],value)
                if self.loopbody(b,local)=='break': break
        elif k=='def':
            module,kind,n,p,r,b=x; m=s.get(module)
            if not isinstance(m,Module) or m.name!='lumlan' or not m.ready: raise LuminoError('lumlan not initialized')
            if kind=='defin': s.declare(n,'any',Function(n,p,r,b,s))
            else:
                local=Scope(s); self.run(b,local); s.declare(n,'any',ClassDef(local))
        elif k=='try':
            b,handlers,final=x
            try: self.run(b,Scope(s))
            except LuminoError as e:
                for typ,h in handlers:
                    if typ is None or typ in ('LuminoError','Exception',type(e.__cause__).__name__): self.run(h,Scope(s)); break
                else: raise
            finally: self.run(final,Scope(s))
        else: raise LuminoError(f'unsupported statement {k}')

def main():
    p=argparse.ArgumentParser(description='Lumino 2.0 interpreter'); p.add_argument('file',nargs='?'); p.add_argument('--check',action='store_true'); a=p.parse_args()
    path=Path(a.file or input('Lumino filepath: ').strip().strip('"'))
    if path.suffix.lower()!='.lmno': print('LuminoError: expected .lmno file',file=sys.stderr); return 1
    rt=Runtime()
    try:
        tree=Parser(path.read_text(encoding='utf-8-sig')).seq()
        if not a.check: rt.run(tree)
        else: print('Syntax OK')
        return 0
    except Jump as e: print(f'{path}:{rt.line}: invalid {e.kind} target {e.target!r}',file=sys.stderr)
    except (LuminoError,OSError,UnicodeError,ValueError) as e: print(f'{path}: {e}',file=sys.stderr)
    except KeyboardInterrupt: print('\nInterrupted',file=sys.stderr)
    return 1

if __name__=='__main__': sys.exit(main())
