"""Deferred module registration and isolated selective imports."""
from pathlib import Path
import sys
import importlib

STANDARD = frozenset(('lumlan', 'math', 'random', 'time', 'filemgr'))


class Module:
    def __init__(self, name, path=None, native=False):
        self.name = name
        self.path = path
        self.native = native
        self.funcs = {}
        self.ready = False


class ModuleLoader:
    def load(self, name):
        if name.startswith('_native_'):
            if not self.native_loading or name[8:] not in STANDARD:
                raise self.error_type('private native module')
            return Module(name[8:], native=True)
        if name in self.modules:
            return self.modules[name]
        folder = Path(getattr(sys, '_MEIPASS', Path(__file__).resolve().parent)) / 'modules'
        candidates = [folder / (name + '.lmno')]
        if name not in STANDARD:
            candidates = [self.source_dir / (name + '.lmno'), self.source_dir / 'modules' / (name + '.lmno')] + candidates
        path = next((p for p in candidates if p.is_file()), None)
        if path is None:
            raise self.error_type(f'module not found: {name}')
        module = Module(name, path)
        self.modules[name] = module
        return module

    def module_scope(self):
        base = self.scope_type()
        base.data.update(self.builtins)
        scope = self.scope_type(base)
        scope.module_root = scope
        return scope

    def initialize(self, module):
        if module.ready:
            return None
        if module.native:
            module.funcs = self.native(module.name)
            module.ready = True
            return None
        key = (module.name, None)
        if key in self.loading:
            raise self.error_type(f'circular import: {module.name}')
        self.loading.add(key)
        previous = self.native_loading
        self.native_loading = module.name in STANDARD
        try:
            scope = self.module_scope()
            self.run(self.parser_type(module.path.read_text(encoding='utf-8-sig')).seq(), scope)
            module.funcs = scope.data
            module.ready = True
        finally:
            self.native_loading = previous
            self.loading.remove(key)

    def select_member(self, module, name, args=None):
        if not isinstance(name, str) or name.startswith('_'):
            raise self.error_type('invalid or private module member')
        if module.ready:
            value = self.attr(module, name)
            return value if args is None else self.call(value, args)
        if module.native:
            value = self.native_member(module.name, name)
            return value if args is None else self.call(value, args)
        key = (module.name, name)
        if key in self.loading or (module.name, None) in self.loading:
            raise self.error_type(f'circular import: {module.name}.{name}')
        self.loading.add(key)
        scope = self.module_scope()
        previous = self.native_loading
        try:
            pending = {}
            init_aliases = set()
            for line, st in self.parser_type(module.path.read_text(encoding='utf-8-sig')).seq():
                kind = st[0]
                if kind == 'decl' or kind == 'enum':
                    symbol = st[1]
                elif kind == 'def':
                    symbol = st[3]
                elif kind == 'import':
                    symbol = st[2]
                elif kind == 'expr' and st[1][0] == 'call' and not st[1][2]:
                    callee = st[1][1]
                    if callee[0] == 'attr' and callee[1][0] == 'name' and callee[2] == 'init':
                        init_aliases.add(callee[1][1])
                        continue
                    raise self.error_type(f'{module.name}: top-level executable code requires .init()')
                elif kind == 'pass':
                    continue
                else:
                    raise self.error_type(f'{module.name}: top-level executable code requires .init()')
                if symbol in pending:
                    raise self.error_type(f'duplicate module member {symbol}')
                pending[symbol] = (line, st)
            active = set()

            def resolve(symbol):
                if symbol not in pending:
                    return
                if symbol in active:
                    raise self.error_type(f'circular dependency: {module.name}.{symbol}')
                active.add(symbol)
                prior = self.native_loading
                self.native_loading = module.name in STANDARD
                try:
                    self.run([pending[symbol]], scope)
                    # Native wrapper declarations already use selective access.
                    if symbol in init_aliases and not scope.data[symbol].native:
                        self.initialize(scope.data[symbol])
                    pending.pop(symbol)
                finally:
                    self.native_loading = prior
                    active.remove(symbol)

            scope.resolver = resolve
            if name not in pending:
                raise self.error_type(f'unknown module member {name}')
            value = scope.get(name)
            return value if args is None else self.call(value, args)
        finally:
            self.native_loading = previous
            self.loading.remove(key)
            # No temporary scope is cached; closures may retain dependencies.

    def native_member(self, module, name):
        if module in ('math', 'random'):
            allowed = self.native_names(module)
            if name in allowed:
                return getattr(importlib.import_module(module), name)
        else:
            funcs = self.native(module)
            if name in funcs:
                return funcs[name]
        raise self.error_type(f'unknown module member {name}')

    def native_names(self, module):
        if module == 'math':
            return (n for n in dir(importlib.import_module('math')) if not n.startswith('_'))
        if module == 'random':
            return ('random', 'randint', 'choice', 'choices', 'uniform', 'shuffle', 'sample', 'seed')
        return self.native(module).keys()
