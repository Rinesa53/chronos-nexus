#!/usr/bin/env python3
import json,subprocess,sys,tempfile
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from validate_result import validate,load
binary=Path(sys.argv[1]).resolve();root=Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory() as directory:
    directory=Path(directory)
    def run(input_file,flags=(),code=0):
        result=directory/'result.json'
        process=subprocess.run([str(binary),'--input',str(input_file),'--output',str(result),
            '--time-ms','5000','--memory-mb','256',*flags],capture_output=True,text=True,timeout=15)
        assert process.returncode==code,(process.returncode,process.stderr)
        return load(result)
    full=run(root/'datasets/demo.cnx',['--robust'])
    assert full['horizon_reached'];validate(full)
    assert len(full['civilization_plan']['fleets'])==1
    assert full['performance_statistics']['dynamic_events_handled']>=10
    seeded=[]
    for _ in range(2):
        data=run(root/'datasets/demo.cnx',['--stochastic','--seed','123','--robust'])
        validate(data)
        seeded.append((data['execution_history'],data['performance_statistics']['completed_missions']))
    assert seeded[0]==seeded[1]
    timed=run(root/'datasets/demo.cnx',['--time-ms','0'])
    assert timed['status']=='budget_exhausted'
    invalid=directory/'invalid.cnx';invalid.write_text('CHRONOS_NEXUS 99\n')
    bad=run(invalid,code=2);assert bad['status']=='error'
    large=directory/'memory.cnx'
    with large.open('w') as out:
        out.write('CHRONOS_NEXUS 1\nSIMULATION 1 1 0\nRESOURCE "food" 1 1\n')
        for i in range(50000):
            out.write(f'PLANET {i} "P{i}" 0 0 0 100 1 1 1\nSTOCK {i} "food" 100 1 1 200\n')
        out.write('END\n')
    memory=run(large,['--memory-mb','32'])
    assert memory['status'] in {'memory_exhausted','budget_exhausted'},memory['status']
print('CLI integration passed: full outputs, fleet model, seed repeatability, time limit, invalid input, OS memory limit')
