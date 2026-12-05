#!/usr/bin/env python3
import argparse,json,math
from pathlib import Path
REQUIRED_STATS = ['total_civilization_score','population_survival_rate','resources_successfully_delivered',
 'resource_shortages','resource_waste','completed_missions','failed_missions','total_distance_traveled',
 'total_fuel_consumed','total_transportation_cost','total_risk','graph_nodes_explored',
 'candidate_solutions_evaluated','states_explored','search_space_reduction_percentage',
 'dynamic_events_handled','average_replanning_time_ms','total_execution_time_ms','peak_memory_consumption_bytes']
FULL_OUTPUT = ['civilization_plan','spacecraft_assignments','resource_allocation_plan','mission_schedule',
 'route_selections','infrastructure_decisions','predicted_future_shortages','dynamic_replanning_decisions',
 'civilization_score','performance_statistics']
def load(path):
    def invalid(value):raise ValueError('Nonstandard JSON number: '+value)
    return json.loads(Path(path).read_text(encoding='utf-8'),parse_constant=invalid)
def validate(data):
    if not isinstance(data, dict) or data.get('schema') != 'chronos-nexus-result-v1':
        raise ValueError('Unexpected result schema')
    status = data.get('status')
    if status not in {'completed', 'budget_exhausted', 'memory_exhausted'}:
        raise ValueError('Unexpected result status')
    full_state = data.get('input_complete') is True and 'civilization_score' in data
    if status == 'completed' and (not full_state or data.get('horizon_reached') is not True):
        raise ValueError('Completed run must contain the initialized state at the requested horizon')
    if not full_state:
        return ['Incomplete run: no fully initialized simulation result']
    stats=data['performance_statistics']
    for key in REQUIRED_STATS:
        if key not in stats or type(stats[key]) not in (int, float) or not math.isfinite(stats[key]):
            raise ValueError('Missing or invalid statistic: '+key)
    if not 0 <= stats['population_survival_rate'] <= 1:raise ValueError('Invalid survival rate')
    if not 0 <= stats['search_space_reduction_percentage'] <= 100:raise ValueError('Invalid pruning percentage')
    if not data.get('summary_only'):
        for key in FULL_OUTPUT:
            if key not in data:raise ValueError('Missing full output: '+key)
        for ship in data['civilization_plan']['spacecraft']:
            if ship['fuel'] < 0:raise ValueError('Negative spacecraft fuel')
        for location in data['civilization_plan']['locations']:
            if location['population'] < 0 or any(v<0 for v in location['resources'].values()):
                raise ValueError('Negative population or resource inventory')
    return []
def main():
    parser=argparse.ArgumentParser();parser.add_argument('result',type=Path);args=parser.parse_args()
    warnings=validate(load(args.result));print('Valid result schema and state invariants')
    for warning in warnings:print(warning)
if __name__=='__main__':main()
