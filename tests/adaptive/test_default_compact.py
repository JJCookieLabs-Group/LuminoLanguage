"""Large source uses eager compact RAM storage, never the disk or instant mode."""
from pathlib import Path
import json,os,shutil,subprocess,sys,tempfile
engine=Path(sys.argv[1]).resolve();repo=Path(__file__).resolve().parents[2]
with tempfile.TemporaryDirectory(prefix='lm-default-compact-') as td:
    root=Path(td);env=dict(os.environ,LUMINO_LEGACY='0',LUMINO_DISK_TEMP_DIR=str(root/'must-not-create'))
    p=root/'large.lmno';p.write_text('var x:(int)=0\n'+'x+=1\n'*50000+'from #Console# use {println(x)}\n')
    def run(file,*args,extra=None,profile=False):
        q=subprocess.run(([str(engine),"profile","--json",str(file),*args] if profile else [str(engine),str(file),*args]),cwd=root,capture_output=True,encoding='utf-8',errors='replace',env=dict(env,**(extra or {})),timeout=60)
        assert not (root/'must-not-create').exists()
        return q.returncode,q.stdout,q.stderr
    result=run(p,profile=True);assert result[0]==0 and result[1].strip()=='50000',result
    stats=json.loads(result[2].splitlines()[-1]);assert stats['mode']=='normal' and stats['bytecode_storage']=='compact-memory' and stats['bytecode_bytes']>0,stats
    assert run(p)[1].strip()=='50000'
    p.write_text('from #Console# use {println("BAD")}\n'+'pass\n'*20000+'var missing:(int)=\n');assert run(p)[0]!=0 and not run(p)[1]
    p.write_text('from #Console# use {println("BAD")}\n'+'pass\n'*20000+'@\n');assert run(p)[0]!=0 and not run(p)[1]
    p.write_text(''.join(f'function f{i}(x:(int);return:(int)):{{return x+{i}}}\n' for i in range(5000))+'from #Console# use {println(f4999(1))}\n')
    result=run(p,profile=True);assert result[0]==0 and result[1].strip()=='5000',result
    stats=json.loads(result[2].splitlines()[-1]);assert stats['mode']=='normal' and stats['bytecode_storage']=='expanded-memory',stats
    print('PASS compact in-memory bytecode, zero files, eager syntax validation, definition-heavy fallback')
    directory=root/'fixtures';shutil.copytree(repo/'tests/native',directory)
    names=('core','tuples','relaxed_function_args','explicit_control_defaults','declaration_shortcuts','collection_shortcuts','clvs_collections','fixed_tuples','compact_lce','conversions','smanip','smanip_encode','vm','lvs','lvs_unified','lvm2','full_lvm','lvm_arithmetic','lvm_optimizations','lvm_specialized_calls','lvm_tight','adt_dict','qma','beta2_arithmetic','rc1_optimizations','rc2_optimizations','rc4_optimizations','generic_phase1_values','generic_phase2_frames','generic_phase3_calls','generic_phase4_counted','generic_phase4_generic','generic_phase5_flow','generic_phase5_return','generic_phase6_accumulate','generic_phase6_count_set','generic_phase6_frame','generic_phase6_frame_search','generic_phase6_pipeline','generic_phase6_remainder','generic_phase6_search','generic_phase7_class','generic_phase7_class_args','generic_phase7_rank','multitasks')
    count=0
    for name in names:
        src=directory/(name+'.lmno');original=src.read_bytes();padded=directory/(name+'-large.lmno');padded.write_bytes(b'^'+b'x'*70000+b'^\n'+original)
        for vm,local in [('0','0'),('1','1'),('1','0')]:
            mode={'LUMINO_VM':vm,'LUMINO_LVM_LOCAL':local,'LUMINO_LEGACY':'0' if name.startswith('generic_phase') or name=='multitasks' else '1'}
            a=run(src,extra=mode);b=run(padded,extra=mode);assert a==b and a[0]==0,(name,vm,local,a,b)
            count+=1
    print('DEFAULT_COMPACT_DIFFERENTIAL_OK',count)
