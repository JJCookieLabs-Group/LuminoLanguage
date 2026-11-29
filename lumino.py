"""Lumino 2.1 experimental interpreter. Python 3.13+, standard library only."""
import argparse
import copy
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
class IncompleteInput(LuminoError): pass
class Jump(Exception):
    def __init__(self, kind, target='', value=None):
        self.kind, self.target, self.value = kind, target, value

UNSET = object()
TOKEN = re.compile(r'(?P<space>\s+)|(?P<comment>\^[\s\S]*?\^)|(?P<module>//[A-Za-z_]\w*//)|(?P<ref>#[A-Za-z_]\w*#)|(?P<string>"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\')|(?P<number>\d+(?:\.\d+)?(?:[eE][+-]?\d+)?)|(?P<id>[A-Za-z_]\w*)|(?P<op>==|!=|<=|>=|\*\*|/%|\+\+|--|\+=|-=|\*=|/=|%=|[+*/%<>=!.,:;(){}\[\]-])')

def lex(source):
    out=[]; pos=0
    while pos<len(source):
        m=TOKEN.match(source,pos)
        line=source.count('\n',0,pos)+1; col=pos-source.rfind('\n',0,pos)
        if not m:
            if source[pos]=='^': raise IncompleteInput(f'{line}:{col}: unterminated comment')
            raise LuminoError(f'{line}:{col}: unexpected character {source[pos]!r}')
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
        try:
            value=parser.expr()
            if parser.peek()!='<EOF>': parser.error('unexpected token in string interpolation')
        except IncompleteInput as e:
            raise LuminoError(f'invalid interpolation: {e}') from e
        parts.append(value)
        i=j+1; start=i
    if not parts: return ('lit',ast.literal_eval(token))
    if start<len(raw): parts.append(('lit',ast.literal_eval(quote+raw[start:]+quote)))
    return ('format',parts)

class Parser:
    def __init__(self,source): self.tokens=lex(source); self.i=0
    def peek(self,n=0): return self.tokens[min(self.i+n,len(self.tokens)-1)][0]
    def error(self,msg):
        t,l,c,_=self.tokens[min(self.i,len(self.tokens)-1)]
        error=IncompleteInput if t=='<EOF>' else LuminoError
        raise error(f'{l}:{c}: {msg}')
    def take(self):
        if self.peek()=='<EOF>': self.error('unexpected end of input')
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
        self.accept(':'); self.need('('); a=[self.ident()]
        while self.peek()!=')':
            self.accept(','); a.append(self.ident())
        self.need(')')
        if 'list' in a: self.error('unknown type list; use lst')
        mods={'const','tmp','global'}
        if len(set(a))!=len(a) or len([x for x in a if x not in mods])>1 or {'global','tmp'}<=set(a): self.error('invalid type modifiers')
        return a
    def declaration(self):
        self.accept('var'); n=self.ident(); t=self.types() if self.peek() in (':','(') else ['infer']; v=self.expr() if self.accept('=') else None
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
            self.take(); self.need(':'); target=self.target()
            if target not in ('while','for'): self.error('loop target must be while or for')
            return ('jump',p,target,None)
        if p=='pass': self.take(); return ('pass',)
        if p=='return':
            _,line,_,_=self.take()
            bare=self.peek() in ('}',';','<EOF>') or self.tokens[self.i][1]>line
            return ('jump','return','',None if bare else self.expr())
        if p in ('raise','assert','exit'):
            self.take(); self.need('('); args=self.args(')'); return ('special',p,args)
        if p in ('repeat','do'): self.error(f'{p} is not a Lumino instruction')
        if p=='enum':
            self.take(); n=self.ident(); self.need(':'); self.need('{'); names=[self.ident()]
            while self.accept(','): names.append(self.ident())
            self.need('}'); return ('enum',n,names)
        if p=='switch':
            self.take(); self.need('('); value=self.expr(); self.need(')'); self.need(':'); self.need('{'); cases=[]
            while self.accept('case'):
                self.need('('); v=self.expr(); self.need(')'); cases.append((v,self.block()))
            default=self.block() if self.accept('default') else []
            self.need('}'); return ('switch',value,cases,default)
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
        if self.peek(1)=='.' and self.peek(2) in ('defin','defclass','class'):
            module=self.ident(); self.need('.'); kind=self.ident(); self.need('('); short=self.peek()!='name'
            if not short:
                self.need('name'); self.need(':'); self.need('('); typ=self.take()[0]; self.need(')'); self.accept('=')
            name=self.take()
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
                self.need(']'); self.need(',')
                if self.accept('return'):
                    ret=self.types()[0] if self.peek()==':' else 'VOID'
                elif short: ret=self.ident()
                else: self.error('expected return:(type) or return')
                if ret=='void': self.error('use VOID for a function without a return value')
                if ret=='list': self.error('unknown type list; use lst')
                if ret=='VOID': ret='void'
            parent=None
            if kind!='defin' and self.accept(','):
                self.need('extends'); self.need('='); parent=self.expr()
            self.need(')'); return ('def',module,kind,name,params,ret,self.block(),parent)
        return self.assignment()
    def assignment(self):
        a=self.expr(); p=self.peek()
        if p in ('++','--'): self.take(); return ('assign',a,'+=' if p=='++' else '-=',('lit',1))
        if p in ('=','+=','-=','*=','/=','%='): self.take(); return ('assign',a,p,self.expr())
        if p==',' and self.multi_assignment_ahead():
            targets=[a]
            while self.accept(','): targets.append(self.expr())
            self.need('='); values=[self.expr()]
            while self.accept(','): values.append(self.expr())
            return ('multi',targets,values)
        return ('expr',a)
    def multi_assignment_ahead(self):
        depth=0
        for tok in self.tokens[self.i:]:
            p=tok[0]
            if p in ('(', '[','{'): depth+=1
            elif p in (')',']','}'):
                if depth==0: return False
                depth-=1
            elif depth==0 and p=='=': return True
            elif depth==0 and p in (';','<EOF>'): return False
        return False
    PREC={'OR':1,'AND':2,'==':4,'!=':4,'<':4,'>':4,'<=':4,'>=':4,'in':4,'NOT in':4,'BOR':5,'XOR':6,'BAND':7,'LSHIFT':8,'RSHIFT':8,'+':9,'-':9,'*':10,'/':10,'/%':10,'%':10,'**':12}
    def expr(self,minp=0):
        p,l,c,k=self.take()
        if p in ('NOT','!','+','-','BNOT'): a=('un',p,self.expr(3 if p in ('NOT','!') else 11))
        elif p=='lambda':
            self.need('('); names=[]
            if self.peek()!=')':
                names.append(self.ident())
                while self.accept(','): names.append(self.ident())
            self.need(')'); self.need(':'); a=('lambda',names,self.expr())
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
            if p=='(':
                if a==('name','range'): self.error('range() is not supported; use for (i:(int)=0,i<n,i++)')
                self.take(); a=('call',a,self.args(')')); continue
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

TYPES={'char':str,'byte':int,'tuple':tuple,'set':set,'bytes':bytes,'complex':complex,'int':int,'float':float,'string':str,'str':str,'bool':bool,'lst':list,'dct':dict,'void':type(None),'any':object}
OPS={'+' :operator.add,'-':operator.sub,'*':operator.mul,'/':operator.truediv,'/%':operator.floordiv,'%':operator.mod,'**':operator.pow,'==':operator.eq,'!=':operator.ne,'<':operator.lt,'>':operator.gt,'<=':operator.le,'>=':operator.ge,'BAND':operator.and_,'BOR':operator.or_,'XOR':operator.xor,'LSHIFT':operator.lshift,'RSHIFT':operator.rshift,'in':lambda a,b:a in b,'NOT in':lambda a,b:a not in b}
class Scope:
    def __init__(self,parent=None): self.parent=parent; self.data={}; self.types={}; self.const=set(); self.temporary=set(); self.module_root=parent.module_root if parent else self
    def owner(self,n):
        if n in self.data: return self
        if self.parent: return self.parent.owner(n)
        raise LuminoError(f'undefined name {n}')
    def get(self,n):
        v=self.owner(n).data[n]
        if v is UNSET: raise LuminoError(f'uninitialized variable {n}')
        return v
    def put(self,n,v):
        s=self.owner(n)
        if n in s.const and s.data[n] is not UNSET: raise LuminoError(f'Cannot modify constant {n!r}')
        s.data[n]=check(v,s.types.get(n,'any'))
    def clear_temporary(self):
        for n in self.temporary:
            self.data.pop(n,None); self.types.pop(n,None); self.const.discard(n)
        self.temporary.clear()
    def declare(self,n,t,v,constant=False):
        if n in self.data: raise LuminoError(f'already declared: {n}')
        value=check(v,t); self.types[n]=t; self.data[n]=value
        if constant: self.const.add(n)

def check(v,t):
    if t not in TYPES:
        if isinstance(v,Instance) and v.cls.is_a(t): return v
        if v is UNSET: return v
        raise LuminoError(f'unknown type or incompatible object {t}')
    if v is UNSET or t=='any': return v
    if t=='float' and type(v)==int: return float(v)
    if t=='byte' and (type(v)!=int or not 0<=v<=255): raise LuminoError('byte must be 0..255')
    if t=='char' and (type(v)!=str or len(v)!=1): raise LuminoError('char must be one character')
    if type(v) is not TYPES[t]: raise LuminoError(f'expected {t}, got {type(v).__name__}')
    return v

class Module:
    def __init__(self,name,funcs): self.name=name; self.funcs=funcs; self.ready=False
class Function:
    def __init__(self,name,params,ret,body,scope): self.name=name; self.params=params; self.ret=ret; self.body=body; self.scope=scope
class ClassDef:
    def __init__(self,name,body,scope,parent=None): self.name=name; self.body=body; self.scope=scope; self.parent=parent; self.legacy=None
    def is_a(self,name): return self.name==name or (self.parent is not None and self.parent.is_a(name))
class Instance:
    def __init__(self,cls,scope): self.cls=cls; self.scope=scope
    def __repr__(self): return f'<{self.cls.name} instance>'
class EnumValue:
    def __init__(self,name,index): self.name=name; self.index=index
    def __repr__(self): return self.name
class EnumDef:
    def __init__(self,name,values): self.name=name; self.values={v:EnumValue(f"{name}.{v}",i) for i,v in enumerate(values)}
class ProgramExit(Exception):
    def __init__(self,code=0): self.code=code

class Runtime:
    def __init__(self,source_dir=None):
        self.root=Scope(); self.modules={}; self.line=1; self.native_loading=False; self.loading=set(); self.source_dir=Path(source_dir or Path.cwd())
        self.builtins={'function':self.invoke,'class':self.class_access,'tuple':lambda x=():tuple(x),'set':lambda x=():set(x),'bytes':lambda x=():bytes(x),'complex':complex,'byte':lambda x:check(x,'byte'),'char':lambda x:check(x,'char')}
        self.root.data.update(self.builtins)
    def load(self,name):
        if name.startswith('_native_'):
            if not self.native_loading: raise LuminoError('private native module')
            return self.native(name[8:])
        if name in self.modules: return self.modules[name]
        if name in self.loading: raise LuminoError(f'circular import: {name}')
        folder=Path(getattr(sys, '_MEIPASS', Path(__file__).resolve().parent)) / 'modules'
        builtin=name in ('lumlan','math','random','time')
        candidates=[folder/(name+'.lmno')] if builtin else [self.source_dir/(name+'.lmno'),self.source_dir/'modules'/(name+'.lmno'),folder/(name+'.lmno')]
        path=next((x for x in candidates if x.is_file()),None)
        if path is None: raise LuminoError(f'module not found: {name}')
        base=Scope(); base.data.update(self.builtins); scope=Scope(base); scope.module_root=scope; previous=self.native_loading; self.native_loading=builtin; self.loading.add(name)
        try: self.run(Parser(path.read_text(encoding='utf-8-sig')).seq(),scope)
        finally: self.native_loading=previous; self.loading.remove(name)
        m=Module(name,scope.data); self.modules[name]=m; return m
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
    def instantiate(self,cls,args,construct=True):
        local=Scope(cls.scope); obj=Instance(cls,local); local.data['self']=obj
        chain=[]; c=cls
        while c is not None: chain.append(c); c=c.parent
        for c in reversed(chain):
            layer=Scope(c.scope); layer.data=local.data; layer.types=local.types; layer.const=local.const; layer.temporary=local.temporary
            for line,st in c.body:
                if st[0]=='def' and st[3] in local.data:
                    del local.data[st[3]]; local.types.pop(st[3],None)
                self.run([(line,st)],layer)
        local.clear_temporary()
        if construct and 'init' in local.data: self.call(local.get('init'),args)
        elif args: raise LuminoError('class has no constructor')
        return obj
    def call(self,f,args):
        if isinstance(f,ClassDef): return self.instantiate(f,args)
        if isinstance(f,Function):
            if len(args)>len(f.params): raise LuminoError('too many arguments')
            s=Scope(f.scope)
            for i,(n,t,d) in enumerate(f.params):
                if i>=len(args) and d is None: raise LuminoError(f'missing argument {n}')
                s.declare(n,next((z for z in t if z not in ('const','tmp','global')),'any'),args[i] if i<len(args) else self.ev(d,s),'const' in t)
            v=None
            try: self.run(f.body,s)
            except Jump as j:
                if j.kind!='return': raise LuminoError(f'{j.kind} target {j.target!r} is not inside this function')
                v=j.value
            finally: s.clear_temporary()
            return check(v,f.ret)
        if callable(f): return f(*args)
        raise LuminoError('not callable')
    def attr(self,v,n):
        if isinstance(v,EnumDef):
            if n not in v.values: raise LuminoError(f'unknown enum member {n}')
            return v.values[n]
        if isinstance(v,EnumValue) and n=='index': return v.index
        if isinstance(v,Instance):
            if n=='type': return lambda:v.cls.name
            if n not in v.scope.data: raise LuminoError(f'unknown attribute {n}')
            return v.scope.get(n)
        if isinstance(v,Module):
            if n=='init': return lambda:setattr(v,'ready',True)
            if not v.ready: raise LuminoError(f'module {v.name} not initialized')
            if n in v.funcs and not n.startswith('_'): return v.funcs[n]
            raise LuminoError(f'unknown module member {n}')
        if n in ('int','str','string','float','bool'): return TYPES[n](v)
        if n=='type': return lambda:v.cls.name if isinstance(v,Instance) else type_name(v)
        if n=='copy': return lambda:copy.copy(v)
        if n=='deepCopy': return lambda:copy.deepcopy(v)
        if n=='contains': return lambda item:item in v
        if n=='find' and isinstance(v,(list,tuple)): return lambda item:v.index(item) if item in v else -1
        if n=='count' and isinstance(v,(str,list,tuple,bytes)): return v.count
        if n=='len': return lambda:len(v)
        if isinstance(v,list):
            if n=='insert': return lambda *a:v.append(a[0]) if len(a)==1 else v.insert(*a)
            if n=='del': return lambda i=-1:v.pop(i)
            if n=='clear': return v.clear
            if n in ('sort','reverse','append','pop'): return getattr(v,n)
        if isinstance(v,dict):
            if n=='add': return lambda k,x:v.__setitem__(k,x)
            if n=='del': return v.pop
            if n=='clear': return v.clear
        if isinstance(v,dict) and n in ('keys','values','items'): return lambda:list(getattr(v,n)())
        if isinstance(v,set) and n in ('add','discard','clear','union','intersection','difference'): return getattr(v,n)
        if isinstance(v,str) and n=='trim': return v.strip
        if isinstance(v,str) and n in ('upper','lower','split','replace','strip','find','join','startswith','endswith'): return getattr(v,n)
        raise LuminoError(f'unknown member {n}')
    def ev(self,a,s):
        k,*x=a
        if k=='lit': return x[0]
        if k=='lambda':
            names,body=x; return Function('<lambda>',[(n,['any'],None) for n in names],'any',[(self.line,('jump','return','',body))],s)
        if k=='format': return ''.join(self.display(self.ev(v,s)) for v in x[0])
        if k=='name': return s.get(x[0])
        if k=='list': return [self.ev(v,s) for v in x[0]]
        if k=='dict': return {self.ev(k,s):self.ev(v,s) for k,v in x[0]}
        if k=='un': return {'NOT':operator.not_,'!':operator.not_,'+':operator.pos,'-':operator.neg,'BNOT':operator.invert}[x[0]](self.ev(x[1],s))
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
            if f[0]=='name' and f[1]=='function' and len(args)==2:
                n,values=[self.ev(v,s) for v in args]; return self.call(s.get(n),values)
            if f[0]=='attr' and f[2]=='del' and f[1][0]=='name' and not args:
                n=f[1][1]; owner=s.owner(n)
                if not isinstance(owner.data[n],(list,dict)):
                    if n in owner.const: raise LuminoError(f'Cannot delete constant {n!r}')
                    del owner.data[n]; owner.types.pop(n,None); owner.temporary.discard(n); return None
            if f==('name','class') and len(args)==2:
                c=s.get(self.ev(args[0],s)); e=args[1]
                if not isinstance(c,ClassDef): raise LuminoError('not a class')
                if c.legacy is None: c.legacy=self.instantiate(c,[],False)
                if e[0]=='name': return c.legacy.scope.get(e[1])
                if e[0]=='call' and e[1]==('name','function'):
                    n,values=[self.ev(v,s) for v in e[2]]; return self.call(c.legacy.scope.get(n),values)
            callee=self.ev(f,s)
            if isinstance(callee,Function) and callee.name!='<lambda>' and f[0]!='attr':
                raise LuminoError('call named functions with function("name", [arguments])')
            return self.call(callee,[self.ev(v,s) for v in args])
        raise LuminoError(f'unsupported expression {k}')
    def assign(self,a,v,s):
        if a[0]=='name': s.put(a[1],v)
        elif a[0]=='index': self.ev(a[1],s)[self.ev(a[2],s)]=v
        elif a[0]=='attr':
            obj=self.ev(a[1],s)
            if not isinstance(obj,Instance) or a[2] not in obj.scope.data: raise LuminoError('unknown object attribute')
            obj.scope.put(a[2],v)
        else: raise LuminoError('invalid assignment target')
    def run(self,body,s=None):
        if s is None: s=self.root
        for line,st in body:
            self.line=line
            try: self.step(st,s)
            except (Jump,LuminoError,ProgramExit): raise
            except Exception as e: raise LuminoError(f'line {self.line}: {type(e).__name__}: {e}') from e
    def blockrun(self,b,parent):
        s=Scope(parent)
        try: self.run(b,s)
        finally: s.clear_temporary()
    def loopbody(self,b,s,kind):
        try: self.run(b,s)
        except Jump as j:
            if j.kind in ('break','continue') and j.target==kind: return j.kind
            raise
        finally: s.clear_temporary()
    def step(self,st,s):
        k,*x=st
        if k=='import':
            mod=self.load(x[0])
            if s.data.get(x[1]) is not mod: s.declare(x[1],'any',mod)
        elif k=='decl':
            n,t,v=x; typ=next((z for z in t if z not in ('tmp','global','const')),'any'); scope=s.module_root if 'global' in t else s
            if v is None and all(z in ('tmp','global') for z in t) and n in scope.data: return
            value=UNSET if v is None else self.ev(v,s)
            if typ not in TYPES and typ!='infer' and not (isinstance(value,Instance) and value.cls.is_a(typ)):
                try: known=s.get(typ)
                except LuminoError: raise LuminoError(f'unknown type {typ}')
                if not isinstance(known,ClassDef): raise LuminoError(f'unknown type {typ}')
            if typ=='infer':
                if v is None: raise LuminoError('inferred variable requires a value')
                typ=type_name(value)
            if 'const' in t and v is None: raise LuminoError('constant requires initialization')
            scope.declare(n,typ,value,'const' in t)
            if 'tmp' in t: scope.temporary.add(n)
        elif k=='expr': self.ev(x[0],s)
        elif k=='assign':
            a,op,b=x; v=self.ev(b,s); self.assign(a,v if op=='=' else OPS[op[0]](self.ev(a,s),v),s)
        elif k=='multi':
            targets,values=x; vals=[self.ev(a,s) for a in values]
            if len(vals)!=len(targets): raise LuminoError('assignment count mismatch')
            for a,v in zip(targets,vals): self.assign(a,v,s)
        elif k=='special':
            op,exprs=x; vals=[self.ev(a,s) for a in exprs]
            if op=='raise':
                if len(vals)!=1: raise LuminoError('raise requires one argument')
                raise LuminoError(str(vals[0]))
            if op=='assert':
                if not 1<=len(vals)<=2: raise LuminoError('assert requires a condition and optional message')
                if not vals[0]: raise LuminoError(str(vals[1]) if len(vals)==2 else 'assertion failed')
            if op=='exit':
                if len(vals)>1 or (vals and type(vals[0])!=int): raise LuminoError('exit requires optional integer code')
                raise ProgramExit(vals[0] if vals else 0)
        elif k=='enum':
            n,names=x
            if len(names)!=len(set(names)): raise LuminoError('duplicate enum member')
            s.declare(n,'any',EnumDef(n,names),True)
        elif k=='switch':
            value,cases,default=x; value=self.ev(value,s)
            for v,b in cases:
                if value==self.ev(v,s): self.blockrun(b,s); break
            else: self.blockrun(default,s)
        elif k=='pass': pass
        elif k=='jump': raise Jump(x[0],x[1],self.ev(x[2],s) if x[2] is not None else None)
        elif k=='if':
            for c,b in x[0]:
                if c is None or self.ev(c,s): self.blockrun(b,s); break
        elif k=='while':
            c,b=x
            while self.ev(c,s):
                if self.loopbody(b,Scope(s),'while')=='break': break
        elif k=='for':
            init,c,step,b=x; local=Scope(s); self.step(init,local)
            while self.ev(c,local):
                if self.loopbody(b,Scope(local),'for')=='break': break
                self.step(step,local)
        elif k=='each':
            n,t,v,b=x
            for value in self.ev(v,s):
                local=Scope(s); local.declare(n,t[0],value)
                if self.loopbody(b,local,'for')=='break': break
        elif k=='def':
            module,kind,n,p,r,b,parent=x; m=s.get(module)
            if not isinstance(m,Module) or m.name!='lumlan' or not m.ready: raise LuminoError('lumlan not initialized')
            if kind=='defin': s.declare(n,'any',Function(n,p,r,b,s))
            else:
                parent=self.ev(parent,s) if parent is not None else None
                if parent is not None and not isinstance(parent,ClassDef): raise LuminoError('extends requires a class')
                s.declare(n,'any',ClassDef(n,b,s,parent))
        elif k=='try':
            b,handlers,final=x
            try: self.blockrun(b,s)
            except LuminoError as e:
                for typ,h in handlers:
                    if typ is None or typ in ('LuminoError','Exception',type(e.__cause__).__name__): self.blockrun(h,s); break
                else: raise
            finally: self.blockrun(final,s)
        else: raise LuminoError(f'unsupported statement {k}')

def type_name(v):
    if isinstance(v,Instance): return v.cls.name
    return {int:'int',float:'float',str:'string',bool:'bool',list:'lst',dict:'dct',tuple:'tuple',set:'set',bytes:'bytes',complex:'complex',type(None):'void'}.get(type(v),'any')

VERSION = "2.1-dev"


def report_error(error, runtime, filename="<stdin>"):
    if isinstance(error, Jump):
        message = f"invalid {error.kind} target {error.target!r}"
    else:
        message = str(error)
    print(f"{filename}: LuminoError: {message}", file=sys.stderr)


def interactive(runtime=None):
    """Persistent Lumino shell; incomplete blocks use a continuation prompt."""
    if runtime is None:
        runtime = Runtime()
    print(f"Lumino {VERSION} — Interactive console")
    print("Type exit() or quit() to exit. Ctrl+C cancels input.")
    pending = []
    while True:
        try:
            line = input("... " if pending else ">>> ")
            if not pending and line.strip() in ("exit()", "quit()"):
                return 0
            if not pending and not line.strip():
                continue
            pending.append(line)
            try:
                tree = Parser("\n".join(pending)).seq()
            except IncompleteInput as error:
                if line.strip():
                    continue
                report_error(error, runtime)
                pending.clear()
                continue
            pending.clear()
            for number, statement in tree:
                runtime.line = number
                if statement[0] == "expr":
                    value = runtime.ev(statement[1], runtime.root)
                    if value is not None:
                        print(runtime.display(value))
                else:
                    runtime.run([(number, statement)])
        except ProgramExit as e:
            return e.code
        except KeyboardInterrupt:
            pending.clear()
            print("\nKeyboardInterrupt")
        except EOFError:
            print()
            return 0
        except (LuminoError, Jump, SyntaxError, ValueError, OSError) as error:
            pending.clear()
            report_error(error, runtime)
        except Exception as error:
            pending.clear()
            report_error(f"{type(error).__name__}: {error}", runtime)


def main():
    p = argparse.ArgumentParser(description="Lumino 2.1 interpreter and interactive console", epilog="Commands: run FILE, check FILE, new DIRECTORY, docs")
    p.add_argument("file", nargs="?", help="Lumino source file (.lmno); omit to open the console")
    p.add_argument("--check", action="store_true", help="Check syntax without executing")
    p.add_argument("--version", "-V", action="version", version=f"Lumino {VERSION}")
    args=sys.argv[1:]
    if args and args[0] in ('run','check'):
        command=args.pop(0)
        if not args: p.error(f'{command} requires a .lmno file')
        if command=='check': args.append('--check')
    if args and args[0]=='new':
        if len(args)!=2: p.error('new requires a project directory')
        target=Path(args[1])
        try:
            target.mkdir(parents=True,exist_ok=False)
            (target/'main.lmno').write_text('addm //lumlan//\nlumlan.init()\nlumlan.cprint("Hello World!\\n")\n',encoding='utf-8')
            (target/'modules').mkdir()
        except OSError as e:
            print(f'LuminoError: {e}',file=sys.stderr); return 1
        print(f'Created {target}'); return 0
    if args==['docs']:
        path=Path(getattr(sys,'_MEIPASS',Path(__file__).resolve().parent))/'LANGUAGE.md'
        try: print(path.read_text(encoding='utf-8'))
        except OSError as e: print(f'LuminoError: {e}',file=sys.stderr); return 1
        return 0
    a = p.parse_args(args)
    if a.file is None:
        if a.check:
            p.error("--check requires a .lmno file")
        return interactive()
    path = Path(a.file)
    if path.suffix.lower() != ".lmno":
        print("LuminoError: expected .lmno file", file=sys.stderr)
        return 1
    rt = Runtime(path.resolve().parent)
    try:
        tree = Parser(path.read_text(encoding="utf-8-sig")).seq()
        if a.check:
            print("Syntax OK")
        else:
            rt.run(tree)
        return 0
    except ProgramExit as e:
        return e.code
    except (Jump, LuminoError, OSError, UnicodeError, ValueError, SyntaxError) as error:
        report_error(error, rt, str(path))
    except KeyboardInterrupt:
        print("\nInterrupted", file=sys.stderr)
        return 130
    return 1


if __name__ == "__main__":
    sys.exit(main())
