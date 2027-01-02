"""Automatic disk selection, compact RAM fallback and eager semantic parity."""
from pathlib import Path
import json,os,shutil,subprocess,sys,tempfile
engine=Path(sys.argv[1]).resolve();repo=Path(__file__).resolve().parents[2]
with tempfile.TemporaryDirectory(prefix='lm-default-compact-') as td:
    root=Path(td);temp=root/'映射 cache';temp.mkdir()
    unavailable=root/'unavailable';unavailable.write_text('keep')
    env=dict(os.environ,LUMINO_LEGACY='0',LUMINO_DISK_TEMP_DIR=str(temp))
    p=root/'large.lmno'
    def run(file,*args,extra=None,profile=False):
        q=subprocess.run(([str(engine),"profile","--json",str(file),*args] if profile else [str(engine),str(file),*args]),cwd=root,capture_output=True,encoding='utf-8',errors='replace',env=dict(env,**(extra or {})),timeout=60)
        assert not list(temp.iterdir()),('leaked temp',list(temp.iterdir()))
        assert unavailable.read_text()=='keep'
        return q.returncode,q.stdout,q.stderr
    def storage(source,mode,kind,answer,*args,extra=None):
        result=run(source,*args,extra=extra,profile=True)
        assert result[0]==0 and result[1].strip()==answer,result
        stats=json.loads(result[2].splitlines()[-1])
        assert stats['mode']==mode and stats['bytecode_storage']==kind and stats['bytecode_bytes']>0,stats
        return stats
    code=b'from #Console# use {println(42)}\n'
    for size,mode,kind in [(64*1024-1,'normal','expanded-memory'),(64*1024,'normal','compact-memory'),(128*1024-1,'normal','compact-memory'),(128*1024,'disk','mapped-disk'),(128*1024+1,'disk','mapped-disk')]:
        p.write_bytes(b'^'+b'x'*(size-len(code)-3)+b'^\n'+code)
        assert p.stat().st_size==size
        storage(p,mode,kind,'42')
    badtemp={'LUMINO_DISK_TEMP_DIR':str(unavailable)}
    storage(p,'normal','compact-memory','42',extra=badtemp)
    assert run(p,'--disk-cache',extra=badtemp)[0]!=0
    assert run(p,'--progressive-run',profile=True)[0]==0
    p.write_text('var x:(int)=0\n'+'x+=1\n'*50000+'from #Console# use {println(x)}\n')
    for vm,local in [('0','0'),('1','1'),('1','0')]:
        config={'LUMINO_VM':vm,'LUMINO_LVM_LOCAL':local}
        stats=storage(p,'disk','mapped-disk','50000',extra=config)
        assert stats['streamed_statements']==50002,stats
        assert run(p,extra=config)==run(p,'--disk-cache',extra=config)==run(p,extra=dict(config,**badtemp))
    for suffix in ('var missing:(int)=\n','@\n'):
        p.write_text('from #Console# use {println("BAD")}\n'+'pass\n'*30000+suffix)
        result=run(p);assert result[0]!=0 and not result[1],result
        assert result==run(p,extra=badtemp)
    for suffix in ('exit(7)','raise("disk error")','var a:(int)=1/0'):
        p.write_bytes(b'^'+b'x'*140000+b'^\n'+b'from #Console# use {println("ONCE")}\n'+suffix.encode()+b'\n')
        result=run(p);assert result[0]!=0 and result[1].strip()=='ONCE',result
        assert result==run(p,'--disk-cache')==run(p,extra=badtemp)
    p.write_text(''.join(f'function f{i}(x:(int);return:(int)):{{return x+{i}}}\n' for i in range(5000))+'from #Console# use {println(f4999(1))}\n')
    storage(p,'disk','mapped-disk','5000')
    storage(p,'normal','compact-memory','5000',extra=badtemp)
    # Automatic cache has a literal project-local folder when no override is set.
    work=root/'project';work.mkdir();cache=work/'#lumcache#';source=work/'script.lmno'
    no_override=dict(env);no_override.pop('LUMINO_DISK_TEMP_DIR',None)
    def local_run(*opts):
        q=subprocess.run([str(engine),'profile','--json',str(source),*opts],cwd=work,env=no_override,capture_output=True,encoding='utf-8',errors='replace',timeout=60)
        stats=json.loads(q.stderr.splitlines()[-1]);return q,stats
    source.write_bytes(code);q,stats=local_run();assert q.returncode==0 and stats['mode']=='normal' and not cache.exists(),(q,stats)
    source.write_bytes(b'^'+b'x'*140000+b'^\n'+code)
    q,stats=local_run();assert q.returncode==0 and stats['mode']=='disk' and cache.is_dir() and not list(cache.iterdir()),(q,stats)
    marker=cache/'keep.txt';marker.write_text('keep')
    for _ in range(3):
        q,stats=local_run();entries=sorted(os.listdir(cache))
        # MSYS2 pathlib can preserve mixed separators in iterdir() paths;
        # compare physical filenames, not WindowsPath spelling. Still require
        # precisely the original file, its original content and mapped mode.
        assert q.returncode==0 and q.stdout.strip()=='42' and stats['mode']=='disk' and entries==['keep.txt'] and marker.read_text()=='keep',(q,stats,entries)
    marker.unlink();cache.rmdir();cache.write_text('not a directory')
    q,stats=local_run();assert q.returncode==0 and q.stdout.strip()=='42' and stats['mode']=='normal' and stats['bytecode_storage']=='compact-memory' and cache.read_text()=='not a directory'
    q,stats=local_run('--low-memory');assert q.returncode==0 and stats['mode']=='normal' and cache.read_text()=='not a directory'
    print('PASS default #lumcache# location, cleanup, existing file protection, low-memory fallback')
    print('PASS size boundaries, automatic disk, unavailable-disk fallback, eager errors and single execution')
    directory=root/'fixtures';shutil.copytree(repo/'tests/native',directory)
    names=('core','tuples','relaxed_function_args','explicit_control_defaults','declaration_shortcuts','collection_shortcuts','clvs_collections','fixed_tuples','compact_lce','conversions','smanip','smanip_encode','vm','lvs','lvs_unified','lvm2','full_lvm','lvm_arithmetic','lvm_optimizations','lvm_specialized_calls','lvm_tight','adt_dict','qma','beta2_arithmetic','rc1_optimizations','rc2_optimizations','rc4_optimizations','generic_phase1_values','generic_phase2_frames','generic_phase3_calls','generic_phase4_counted','generic_phase4_generic','generic_phase5_flow','generic_phase5_return','generic_phase6_accumulate','generic_phase6_count_set','generic_phase6_frame','generic_phase6_frame_search','generic_phase6_pipeline','generic_phase6_remainder','generic_phase6_search','generic_phase7_class','generic_phase7_class_args','generic_phase7_rank','multitasks')
    count=0
    for name in names:
        src=directory/(name+'.lmno');original=src.read_bytes();padded=directory/(name+'-large.lmno');padded.write_bytes(b'^'+b'x'*140000+b'^\n'+original)
        for vm,local in [('0','0'),('1','1'),('1','0')]:
            mode={'LUMINO_VM':vm,'LUMINO_LVM_LOCAL':local,'LUMINO_LEGACY':'0' if name.startswith('generic_phase') or name=='multitasks' else '1'}
            a=run(src,extra=mode);b=run(padded,extra=mode);assert a==b and a[0]==0,(name,vm,local,a,b)
            count+=1
    print('DEFAULT_AUTO_DISK_DIFFERENTIAL_OK',count)
