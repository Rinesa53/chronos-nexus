#!/usr/bin/env python3
import json,subprocess,sys,tempfile
from itertools import count
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from validate_result import validate,load
from benchmark import hybrid_dataset
binary=Path(sys.argv[1]).resolve();root=Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory() as directory:
    directory=Path(directory)
    run_id = count(1)
    def run(input_file,flags=(),code=0):
        result = directory / f'result-{next(run_id)}.json'
        process=subprocess.run([str(binary),'--input',str(input_file),'--output',str(result),
            '--time-ms','5000','--memory-mb','256',*flags],capture_output=True,text=True,timeout=15)
        assert process.returncode==code,(process.returncode,process.stderr)
        return load(result)
    full=run(root/'datasets/demo.cnx',['--robust'])
    assert full['horizon_reached'];validate(full)
    assert len(full['civilization_plan']['fleets'])==1
    assert full['performance_statistics']['dynamic_events_handled']>=10
    routing = directory / 'routing.cnx'
    routing.write_text(
        'CHRONOS_NEXUS 1\nSIMULATION 3 1 0\nRESOURCE "food" 1 1\n'
        'PLANET 1 "Origin" 0 0 0 100 1 1 1\nSTOCK 1 "food" 30 0 0 100\n'
        'PLANET 2 "Short" 0 0 0 0 1 1 1\nPLANET 3 "Safe" 0 0 0 0 1 1 1\n'
        'PLANET 4 "Target" 0 0 0 0 1 1 1\nSTOCK 4 "food" 0 0 0 100\n'
        'ROUTE 1 2 1 1 2 0.3 100 0.7 1 0 0 0\nROUTE 2 4 1 1 2 0.3 100 0.7 1 0 0 0\n'
        'ROUTE 1 3 2 0.5 1 0.01 100 1 1 0 0 0\nROUTE 3 4 2 0.5 1 0.01 100 1 1 0 0 0\n'
        'SHIP 1 "A" 1 10 10 10 1 1 0 1 1 "cargo"\n'
        'SHIP 2 "B" 1 10 10 10 1 1 0 1 1 "cargo"\n'
        'MISSION 1 1 4 "food" 5 3 1 1 1 "cargo"\n'
        'EVENT 1 0 "Urgent shipment" 1 NEW_MISSION 2 1 4 "food" 5 3 1 1 1 "cargo" ROUTING 0 1 8 3 0.9\n'
        'END\n', encoding='utf-8')
    weighted = run(routing, ['--no-auto-supply'])
    assert {entry['mission_id']: entry['path'] for entry in weighted['route_selections']} == {
        1: [1, 2, 4], 2: [1, 3, 4]}
    assert weighted['performance_statistics']['completed_missions'] == 2
    policies = {entry['mission_id']: entry.get('routing_policy') for entry in weighted['resource_allocation_plan']}
    assert policies[1] is None and policies[2] == {
        'distance': 0, 'fuel': 1, 'time': 8, 'risk': 3, 'minimum_reliability': 0.9}
    repair = directory / 'repair.cnx'
    repair.write_text(
        routing.read_text(encoding='utf-8')
        .replace('10 10 10 1 1 0 1 1 "cargo"', '10 10 10 1 1 1 1 1 "cargo"')
        .replace('END\n', 'EVENT 2 0.5 "Longer corridor" 1 ROUTE_UPDATE 1 2 5 1 2 0.3 100 0.7 1 0 0 0\nEND\n'),
        encoding='utf-8')
    repaired = run(repair, ['--no-auto-supply'])
    update = next(event for event in repaired['dynamic_replanning_decisions'] if event['event_id'] == 2)
    assert update['label'] == 'Longer corridor' and update['repair_completed']
    assert update['candidate_missions'] == 1
    assert update['mission_decisions'] == [{'mission_id': 1, 'action': 'reassigned'}]
    assert repaired['route_selections'][-1]['path'] == [1, 3, 4]
    assert repaired['performance_statistics']['completed_missions'] == 2
    invalid_weight = directory / 'invalid-weight.cnx'
    invalid_weight.write_text(routing.read_text(encoding='utf-8').replace('ROUTING 0 1', 'ROUTING 0 -1'),
                              encoding='utf-8')
    assert run(invalid_weight, code=2)['status'] == 'error'
    hybrid = directory / 'hybrid.cnx'
    hybrid_dataset(hybrid)
    for passes, delivered in ((1, 1), (2, 2), (3, 2)):
        trial = run(hybrid, ['--strategy', 'hybrid', '--hybrid-passes', str(passes), '--no-auto-supply'])
        validate(trial)
        assert trial['configuration']['hybrid_passes_limit'] == passes
        assert trial['performance_statistics']['hybrid_passes_evaluated'] >= passes
        assert trial['performance_statistics']['completed_missions'] == delivered
    assert run(hybrid, ['--hybrid-passes', '0'], code=2)['status'] == 'error'
    invalid_completed = {'schema': full['schema'], 'status': 'completed', 'input_complete': True}
    try:
        validate(invalid_completed)
    except ValueError:
        pass
    else:
        raise AssertionError('Completed results must contain the final state')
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
